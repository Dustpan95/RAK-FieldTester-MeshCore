from pathlib import Path
import json
import shutil
from playwright.sync_api import sync_playwright

with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=shutil.which("chromium"))
    page = browser.new_page()
    errors = []
    page.on("pageerror", lambda error: errors.append(error))
    page.set_content(Path("preview/Field-Desk.html").read_text())
    page.set_default_timeout(3500)
    page.click("#demo")
    assert page.locator("#map circle").count() == 20
    assert page.locator("#rows tr").count() == 3
    with page.expect_download() as download:
        page.click("#geo")
    features = json.loads(download.value.path().read_text())["features"]
    assert len(features) == 20 and features[0]["geometry"]["coordinates"] == [-93, 41]
    page.click("#clear")
    page.evaluate("""() => {
        const chunks = [activityHeader.slice(0,8), activityHeader.slice(8) +
            '\\r\\n01020304,Lab,data,9000,903900,10,-87,3,2,10\\r\\n',
            '01020304,<script>,data,9000,903900,10,-87,3,2,10\\n']
        Object.defineProperty(navigator,'serial',{value:{requestPort:async()=>({
            open:async()=>{},close:async()=>{window.closedUSB=true},
            readable:new ReadableStream({start(controller){
                for(const s of chunks)controller.enqueue(new TextEncoder().encode(s))
                controller.close()
            }})
        })}})
    }""")
    page.click("#usb")
    page.wait_for_function("window.closedUSB")
    assert page.locator("#rows tr").count() == 1
    assert "Lab" in page.inner_text("#rows")
    page.set_input_files("#json", {"name": "up.json", "mimeType": "application/json",
        "buffer": b'{"devAddr":"01020304","fCnt":65538,"fPort":10}'})
    page.get_by_text("Candidate", exact=True).wait_for()
    page.set_input_files("#csv", {"name": "survey.csv", "mimeType": "text/csv",
        "buffer": b'uptime_ms,seq,fix,latitude_e7,longitude_e7,downlink,rssi_dbm,snr_db,ack\n1,1,0,0,0,0,0,0,0\n'})
    page.get_by_text("Waiting for valid fixes.").wait_for()
    assert page.is_disabled("#geo") and not errors, errors
    browser.close()
print("Field Desk serial chunks, CSV validation, offline map, no-fix and server comparison passed")
