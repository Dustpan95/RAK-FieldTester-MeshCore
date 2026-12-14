"""Exercise the read-only preflight page using synthetic Web Serial streams."""
import shutil
from pathlib import Path
from playwright.sync_api import sync_playwright

with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=shutil.which('chromium'))
    page = browser.new_page()
    page.evaluate("""() => {
        window.writes = [];
        window.closedPorts = 0;
        Object.defineProperty(navigator, "serial", {value: {
          requestPort: async () => ({
            async open({baudRate}) {
              if(baudRate!==115200) throw Error('baud rate');
              this.readable = new ReadableStream({start(c) {
                for (const chunk of window.chunks) c.enqueue(new TextEncoder().encode(chunk));
                c.close();
              }});
              this.writable = new WritableStream({write(b){writes.push(new TextDecoder().decode(b));}});
            },
            async close(){
              if(this.readable.locked || this.writable.locked) throw Error('lock leaked');
              window.closedPorts++;
            }
          })
        }});
    }""")
    page.set_content(Path('preview/Check-Bootloader.html').read_text())
    for index, (chunks, expected) in enumerate([
        (['AT+BOOTVER=?\r\nAT+BOOTV','ER=RUI_BOOT_0.7_nRF52840\r\nOK\r\n'], 'Matches'),
        (['RUI_BOOT_0.6_nRF52840\n'], 'Different'),
        (['unrelated data\nERROR\r\n'], 'No recognized version'),
        (['AT+BOOTVER=RUI_BOOT_0.7_nRF52840'], 'No recognized version'),
    ], 1):
        page.evaluate('v => window.chunks = v', chunks)
        page.click('#read')
        page.wait_for_function('i => window.closedPorts===i', arg=index, timeout=3000)
        output = page.inner_text('#result')
        assert expected in output and 'unrelated' not in output, output
        assert page.evaluate('writes') == ['AT+BOOTVER=?\r\n'] * index
    browser.close()
print('Bootloader query, partial lines, mismatch, privacy and port closure passed')
