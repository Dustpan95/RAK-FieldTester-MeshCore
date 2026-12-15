# RAK10701 Plus · Field 01

Experimental C++ firmware for a US915 RAK10701 Plus field tester. It combines a standalone MeshCore client, passive LoRaWAN monitoring, a frequency sweep, a signal meter and an OTAA survey tool with touchscreen settings.

**Engineering build only. No flash release.** The RUI3 application compiles and passes offline package checks. The owner reported that 5d77fed booted on a Plus VC and displayed the MeshCore send warning. The subsequent timing fix awaits hardware testing. Read the [hardware evidence](docs/hardware.md) and [Windows recovery notes](docs/recovery.md) before considering device changes.

[Download the read-only bootloader checker](https://raw.githubusercontent.com/Dustpan95/RAK-FieldTester-MeshCore/main/preview/Check-Bootloader.html) · [Download the touchscreen simulator](https://raw.githubusercontent.com/Dustpan95/RAK-FieldTester-MeshCore/main/preview/Simulator.html) · [Checksums](preview/SHA256SUMS) · [Release notes](docs/release.md)

For the bootloader checker, save the file as HTML and open it in desktop Chrome or Edge. Connect the stock Plus, close other serial programs and choose its COM port. Only the version query is sent. Results stay in the browser. See [recovery notes](docs/recovery.md) for what a match means.

For the simulator, save the HTML file and open it in a modern browser with WebAssembly enabled. No server or external resources are required. Tap a tile, use Home to switch tools and try the speed control during a sweep. The simulator runs the same C++ screens, touch handler, channel plan, frame parser and signal calculations with synthetic inputs. It cannot measure RF or join a network.

## Using the instrument

| Screen | Operation |
| --- | --- |
| MeshCore | Cycle Public, #field and discovered contacts with **To / next**. Wait for UTC or tap **Set UTC** and enter the current UTC date and time (YYYYMMDDHHMM). Tap Write, type, then Send. Advert sends a node announcement. GPS sharing is off on entry. Both groups are public. A queue entry does not confirm delivery. |
| LoRaWAN Monitor | Cycles one channel and data rate at a time. Lock the current tuple, browse History and tap Filter to match a displayed DevEUI or DevAddr. A join request can be seen before activation. No keys, MIC verification, payload decryption or device identity inference. |
| Freq Scanner | Setup cycles through start, end, step and dwell. Use + and − then Back. White marks show peak hold, yellow shows energy over the last sweep median by more than 10 dB. Lock holds the current frequency. |
| Signal Meter | Tune by 1 MHz or 100 kHz, cycle bandwidth and read instantaneous RSSI, running extrema and mean. Retuning resets the trace. SNR appears only after a matching LoRa packet. |
| Field Testing | Provision your own OTAA settings via RUI3 first. Select the corresponding US915 bank, tap Join, wait for success, then Start. This sends location with a valid fix. Pause before CSV export. Capture USB serial at 115200 and retain only CSV rows. Export before switching radio stacks or powering off. |
| Settings | Cycle brightness, screen timeout (0 disables), US915 sub-band and 910.525 MHz bandwidth. About shows bootloader and peripheral status. Entering USB update mode requires USB power and confirmation. Tap Reset twice to reset preferences. This retains the Mesh identity and RUI network credentials. Sleep blanks the display. Tap to wake. |

## ChirpStack survey integration

For an authorized device in ChirpStack v4, open the device profile, choose the JavaScript codec, and paste [chirpstack.js](integrations/chirpstack.js). Match the US915 sub-band to the gateway. A survey sends an 11-byte uplink on port 10. The codec returns a 16-bit sequence number and a fix flag. It includes latitude and longitude in degrees only with a valid fix. The sequence wraps after 65535 and restarts after reboot. This is a project-specific profile. Keep the original RAK profile separate.

## Cloud build

Use x86-64 Linux with Bash, curl, tar, g++, Node.js 20+, Python 3.12, cryptography and Playwright with Chromium. See [CI](.github/workflows/build.yml) for the browser installation. Run from the repository root.

```sh
scripts/setup.sh
scripts/test.sh
scripts/build.sh
scripts/verify.sh
```

Setup downloads checksum-pinned Arduino CLI, WASI SDK and upstream sources, installs the RAK nRF52 RUI3 4.1.0 core and SparkFun GNSS 2.2.27, and applies the [documented RUI3 startup, channel mask and flash checks](docs/architecture.md#toolchain-choices) in the isolated BSP. Default tool location is `.tools/`. Set `FIELD_TOOLS` to an absolute directory to reuse a cloud cache. The Arduino CLI needs the configured HTTPS proxy where applicable.

The tests build `.build/Simulator.html`, run native sanitizer tests, exercise two official MeshCore clients over a simulated link and click through the WebAssembly UI in Chromium. The build outputs a local, **unreleased** `.build/obj/Field.ino.zip`. Verification checks the official Plus factory archive, both Nordic application packages and the linked start address, then writes `.build/SHA256SUMS`. It also sends both packages through the RUI Linux host tool to simulated receivers on private pseudo-terminals. No USB device is required or selected. Never install the generated full HEX. Compare the SHA-256 of `link-check.bin` in the verification log across builds of the same revision. This file is the exact application payload checked against the ZIP. RAK's packager can generate different signatures and ZIP metadata for identical payloads. Use each archive's own checksum for transfer integrity.

The build uses the Git commit time in UTC for RUI's version fields. A checkout without Git metadata falls back to the modification time of `firmware/Field.ino`. To reproduce a specific build from a source archive, export `SOURCE_DATE_EPOCH` with the originating commit's Unix timestamp before running `scripts/build.sh`. Keep a separate `FIELD_TOOLS` directory per concurrent build because RUI stores the build stamp in the SDK's version source.

[Architecture and payload format](docs/architecture.md) · [Third-party notices](docs/licenses.md)

Original code is MIT licensed. Dependencies retain their own licenses. Use only with RAKwireless hardware and follow applicable radio rules. A frequency preset does not establish regulatory compliance.
