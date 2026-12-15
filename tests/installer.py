"""Run the exact generated HTML against a synthetic Nordic USB bootloader."""
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread
import hashlib
import shutil
import zipfile

from playwright.sync_api import sync_playwright

server = ThreadingHTTPServer(("127.0.0.1", 0), partial(SimpleHTTPRequestHandler, directory=".build"))
Thread(target=server.serve_forever, daemon=True).start()
url = f"http://127.0.0.1:{server.server_port}/Install-Field.html"
with zipfile.ZipFile(".build/obj/Field.ino.zip") as z:
    payload = z.read("Field.ino.bin")
    init = z.read(next(n for n in z.namelist() if n.endswith(".dat")))
with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=shutil.which("chromium"))
    page = browser.new_page(viewport={"width": 900, "height": 960})
    page.add_init_script(path="tests/serial_mock.js")
    errors = []
    page.on("pageerror", lambda e: errors.append(e))
    for mode in ["cancel", "wrong", "reject", "crc", "lost", "mismatch", "resume", "ok"]:
        page.goto(url)
        page.wait_for_function("!document.querySelector('#confirm').disabled")
        assert page.is_disabled("#install") and page.evaluate("mock.requested===0")
        page.evaluate("mode=>mock.mode=mode", mode)
        if mode == "resume":
            page.evaluate("b=>mock.bytes[2]=b", list(payload[:4511]))
        if mode == "mismatch":
            page.evaluate("mock.bytes[2]=[5,99,1]")
        if mode == "ok":
            page.screenshot(path=".build/Installer.png", full_page=True)
        page.check("#confirm")
        page.click("#install")
        page.wait_for_function("!document.querySelector('#confirm').disabled", timeout=18000)
        msg = page.inner_text("#status")
        assert not errors, errors
        assert page.is_disabled("#install") and page.evaluate("mock.closed===mock.opens")
        if mode in ("ok", "resume"):
            assert "Transfer accepted" in msg and page.inner_text("#pct") == "100%", msg
            for kind, data in [(1, init), (2, payload)]:
                assert page.evaluate("k=>digest(Uint8Array.from(mock.bytes[k]))", kind) == hashlib.sha256(data).hexdigest()
        else:
            assert "accepted" not in msg and page.evaluate("mock.exec<=1"), msg
            if mode in ("wrong", "cancel"):
                assert page.evaluate("!mock.opens && !mock.writes")
            if mode == "crc":
                assert "Data check failed" in msg
            if mode == "mismatch":
                assert "Partial firmware differs" in msg
    html = Path(".build/Install-Field.html").read_text()
    page.route(url, lambda r: r.fulfill(content_type="text/html", body=html.replace(
        hashlib.sha256(init).hexdigest(), "0"*64)))
    page.goto(url)
    page.wait_for_function("document.querySelector('#status').textContent.includes('damaged')")
    assert page.is_disabled("#confirm") and page.is_disabled("#install")
    browser.close()
server.shutdown()
print("Web Serial DFU passed full and resumed transfers, wrong port, cancel, reject, CRC, disconnect, mismatch and tamper checks")
