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
    page.reload()
    page.evaluate('app.frame(100,1)')
    tap(70,60);tap(150,86);expect('My public key')
    tap(150,115);expect('NODE NAME');tap(17,90);tap(269,215);expect('Profile updated')
    tap(150,160);expect('OPEN HASHTAG');tap(50,90);tap(269,215);expect('#w')
    tap(160,215);expect('Zero hop');tap(40,47);expect('Local')
    tap(45,87);tap(156,215);tap(156,215);expect('Hilltop')
    tap(249,165);expect('Unsave');tap(262,215);expect('Hilltop')
    tap(266,46);expect('Bluetooth off');tap(54,215);expect('Discoverable')
    tap(140,151);expect('Demo link');tap(140,164);expect('Identity access')
    tap(50,215);expect('Export private key?');tap(151,210);expect('One action armed')
    tap(150,160);expect('Identity access')
    tap(54,215);expect('Bluetooth off');tap(155,215);expect('repeaters')
    tap(264,215);expect('Peer range check');tap(264,215);expect('ACK 1/1')
    tap(40,45)
    tap(50,214);expect('Latest');tap(260,214);tap(40,45)
    tap(230,60);page.evaluate('app.frame(1900,1)');expect('FCnt16')
    page.screenshot(path='.build/Monitor.png')
    tap(263,171);expect('RECENT IDs');expect('DevAddr')
    tap(155,165);expect('Watch off');tap(238,165);expect('Every 10s')
    tap(80,165);expect('DEVICE LABEL');tap(17,90);tap(269,215)
    with page.expect_download() as result: tap(265,215)
    assert ',Q,data,' in result.value.path().read_text()
    tap(40,45);expect('RECENT IDs')
    tap(155,215);expect('DevEUI');tap(155,215);tap(261,215);expect('Clear')
    tap(261,215);expect('ALL')
    tap(155,169);expect('Encrypted');tap(268,211);expect('Demo / never enter')
    tap(155,211);expect('LOCK')
    tap(54,172);expect('DR0');tap(240,112);expect('CH 9')
    tap(75,160);expect('DR1');tap(240,160);expect('500 ms');tap(54,215);expect('HOP')
    tap(40,45);tap(70,125);page.evaluate('app.frame(6000,1)')
    tap(210,176);expect('Channel occupancy');tap(146,142);expect('Sweep');tap(155,215)
    tap(260,45);expect('Sweep');tap(155,215);expect('Lock')
    tap(125,129);expect('Sweep');tap(40,45)
    tap(230,125);page.evaluate('app.frame(1000,1)');tap(265,45);expect('Live')
    tap(155,143);expect('Hold');tap(40,45)
    tap(70,202);tap(255,211);tap(255,211);page.evaluate('app.frame(121000,1)')
    tap(266,46);expect('Record 1 / 3');expect('No ACK')
    tap(60,214);expect('Record 2 / 3');expect('Downlink')
    tap(40,45);tap(40,45);tap(230,201);tap(269,46);expect('UTC source')
    print('Profile, saved peer, routing, uplink inspect, tune, peak, hold, log and status passed')
    print('Missing time, manual UTC, retained draft, GPS sync and indoor advert passed')
    assert not errors,errors
    print('Six screens, keyboard, packet filter, scan lock, bandwidth, survey CSV and settings passed')
    browser.close()
