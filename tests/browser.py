"""Exercise the self-contained WASM simulator in installed Chromium."""
from pathlib import Path
from http.server import ThreadingHTTPServer, SimpleHTTPRequestHandler
from threading import Thread
from functools import partial
import shutil
server=ThreadingHTTPServer(("127.0.0.1",0),partial(SimpleHTTPRequestHandler,directory=".build"))
Thread(target=server.serve_forever,daemon=True).start()
from playwright.sync_api import sync_playwright

with sync_playwright() as pw:
    browser=pw.chromium.launch(executable_path=shutil.which('chromium'))
    page=browser.new_page(viewport={'width':960,'height':840})
    errors=[]
    page.on('pageerror',lambda e:errors.append(e))
    page.add_init_script('''window.labels=[];const p=CanvasRenderingContext2D.prototype, draw=p.fillText;
    p.fillText=function(t,...args){labels.push(t);draw.call(this,t,...args)}''')
    page.goto(f'http://127.0.0.1:{server.server_port}/Simulator.html')
    page.wait_for_timeout(250)
    assert not errors,errors
    page.screenshot(path='.build/Home.png')
    def tap(x,y):
        b=page.locator('canvas').bounding_box()
        page.evaluate('labels=[]')
        page.mouse.click(b['x']+x*b['width']/320,b['y']+y*b['height']/240)
    def expect(s):
        assert page.evaluate('s=>labels.some(t=>t.includes(s))',s), (s,page.evaluate('labels.slice(-20)'))
    for x,y,title in [(70,60,'MeshCore'),(230,60,'LoRaWAN Monitor'),(70,125,'Freq Scanner'),(230,125,'Signal Meter'),(70,201,'Field Testing'),(230,201,'Settings')]:
        tap(x,y);expect(title)
        if title=='MeshCore':
            tap(260,213);tap(175,88);tap(235,86);tap(262,215);expect('Queued > YI')
        if title=='LoRaWAN Monitor':
            page.evaluate('app.frame(1100,1)');expect('JoinEUI');tap(260,210);expect('Clear')
        if title=='Freq Scanner':
            page.evaluate('app.frame(6100,1)');page.screenshot(path='.build/Scan.png')
            tap(155,210);expect('Sweep');tap(50,210);expect('Start');tap(40,47)
        if title=='Signal Meter':
            page.evaluate('app.frame(500,1)');expect('AVG');tap(150,210);expect('250 kHz')
        if title=='Field Testing':
            tap(260,215);tap(260,215);page.evaluate('app.frame(121000,1)');expect('3 RECORDS')
            with page.expect_download() as result: tap(155,215)
            assert len(result.value.path().read_text().splitlines())==4
        if title=='Settings':
            tap(55,95);expect('Light 9')
            tap(155,215);expect('Browser simulation')
            tap(155,215);expect('Enter USB DFU?')
            tap(40,47);expect('Light 9')
            tap(155,215);tap(155,215);tap(155,215);expect('Simulation only / no DFU')
            tap(40,47);expect('Light 9')
        tap(40,45);expect('FIELD / 01')
    page.reload();tap(230,201);expect('Light 9')
    # Drive frames explicitly to start indoors without an initial GPS sample.
    page.add_init_script("window.setInterval=()=>0")
    page.reload()
    page.evaluate("app.frame(100,0)")
    tap(70,60);expect('Set UTC')
    tap(260,213);tap(175,88);tap(262,215);expect('Wait for GPS or tap Set UTC')
    tap(250,171);expect('YYYY-MM-DD')
    def number(d):
        i=int(d)-1
        if i<0: tap(154,216)
        else: tap(54+104*(i%3),88+42*(i//3))
    for digit in '202602281260': number(digit)
    tap(260,215);expect('Use UTC')
    tap(50,215);tap(50,215);number('3');number('4')
    tap(260,215);expect('12:34 UTC')
    tap(260,213);expect('Y');tap(262,215);expect('Queued > Y')
    page.evaluate('app.frame(100,1)');expect('12:00 UTC')
    tap(250,171);expect('Clock synced by GPS')
    page.evaluate('app.frame(100,0)');tap(155,215);expect('Queued > Advertisement')
    print('Missing time, manual UTC, retained draft, GPS sync and indoor advert passed')
    assert not errors,errors
    print('Six screens, keyboard, packet filter, scan lock, bandwidth, survey CSV and settings passed')
    browser.close()
