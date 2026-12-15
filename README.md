# RAK10701 Plus · Field 01

Experimental C++ firmware for a US915 RAK10701 Plus field tester. It combines a standalone MeshCore client, passive LoRaWAN monitoring, a frequency sweep, a signal meter and an OTAA survey tool with touchscreen settings.

**Field 0.4 · Experimental source build.** The RUI3 application compiles and passes offline package checks. The owner reported that 5d77fed booted on a Plus VC and displayed the MeshCore send warning. Later clock, touchscreen, Bluetooth and radio changes await hardware testing. The companion protocol is experimental. Pairing with the official iPhone app is unverified. Read the [hardware evidence](docs/hardware.md) and [Windows recovery notes](docs/recovery.md) before considering device changes.

[Download the read-only bootloader checker](https://raw.githubusercontent.com/Dustpan95/RAK-FieldTester-MeshCore/main/preview/Check-Bootloader.html) · [Download the touchscreen simulator](https://raw.githubusercontent.com/Dustpan95/RAK-FieldTester-MeshCore/main/preview/Simulator.html) · [Download Field Desk](https://raw.githubusercontent.com/Dustpan95/RAK-FieldTester-MeshCore/main/preview/Field-Desk.html) · [Checksums](preview/SHA256SUMS) · [Release notes](docs/release.md)

For the bootloader checker, save the file as HTML and open it in desktop Chrome or Edge. Connect the stock Plus, close other serial programs and choose its COM port. Only the version query is sent. Results stay in the browser. See [recovery notes](docs/recovery.md) for what a match means.

For the simulator, save the HTML file and open it in a modern browser with WebAssembly enabled. No server or external resources are required. Tap a tile, use Home to switch tools and try the speed control during a sweep. The simulator runs the same C++ screens, touch handler, channel plan, frame parser and signal calculations with synthetic inputs. It cannot measure RF or join a network.

## Using the instrument

See the [Field 0.4 guide](docs/field-guide.md) for browser updates, device discovery, authorized session decoding and MeshCore setup.

| Screen | Operation |
| --- | --- |
| MeshCore | Choose a group or peer with **To**. Save up to eight peers. Set a name, open hashtag and advert range under **Profile**. Wait for GPS time or use **Set UTC**. Write messages, send adverts and browse history. Location sharing defaults off. **Phone** opens the optional companion, network and peer range screens. |
| LoRaWAN Monitor | Use **Devices** for live labels, timing alerts and activity CSV, **Inspect** for frame details, **Tune RX** to lock a received tuple, or **Tune** for manual channel and data rate. Supports opt-in LoRaWAN 1.0.x uplink decoding for one authorized session in RAM. A single radio misses traffic while hopping. |
| Freq Scanner | Set range, dwell and step. Tap **Peak** or a spectrum region to lock. The waterfall shows energy. White marks indicate peak hold. Tap **Stats** for per-frequency occupancy. |
| Signal Meter | Change center frequency and bandwidth, hold the trace or tap the graph to reset. SNR requires a matching packet. |
| Field Testing | Provision RUI OTAA first. Match the US915 bank, join, then start. Valid GPS coordinates are transmitted. Inspect records via **Log** and export CSV at 115200 before changing stacks or powering off. |
| Settings | Adjust light, timeout, sub-band and mesh preset. Check **Status** for hardware and GPS. Enter USB DFU from **About**. Reset clears preferences only. |

## MeshCore companion preview

Choose **MeshCore → Phone → Start** and select **MeshCore-Field** or your renamed node in the official app. Bluetooth is opt-in. The tester keeps its touchscreen controls while connected. The simulator offers **Simulate connected phone** to preview identity controls with synthetic data.

Field implements the 59 command IDs from MeshCore v1.19.0 companion protocol 14. The native test sends a successful request for each ID. Physical iPhone discovery, pairing, on-air performance and app workflows remain unverified. Read the [companion guide](docs/field-guide.md#try-an-iphone-companion) for limits and key handling. This US915 build has 12 live contacts, two channels and a 12-message phone queue.

## Office testing

The monitor can show a join attempt or uplink even outside gateway coverage. Choose **Devices → Activity & alerts** to name a device and set its expected interval. Use **Field-Desk.html** offline to import CSV files, read USB exports, compare with an optional ChirpStack v4 JSON export, or plot survey fixes and save GeoJSON. The dashboard sends no commands. Configure the monitor on the tester. The MeshCore app can change the separate MeshCore radio settings. Try the built-in sample to explore without hardware.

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

The tests build `.build/Simulator.html`, run native sanitizer tests, exercise two official MeshCore clients over a simulated link and click through the WebAssembly UI in Chromium. The build outputs a local, **unreleased** `.build/obj/Field.ino.zip`. Verification checks the official Plus factory archive, both Nordic application packages and the linked start address, then writes `.build/SHA256SUMS`. It also sends both packages through the RUI Linux host tool to simulated receivers on private pseudo-terminals. No USB device is required or selected. Verification also creates a local `.build/Install-Field.html` with the signed application and exercises Web Serial against a simulated bootloader. The CI upload contains only previews. Never install the generated full HEX. Compare the SHA-256 of `link-check.bin` in the verification log across builds of the same revision. This file is the exact application payload checked against the ZIP. RAK's packager can generate different signatures and ZIP metadata for identical payloads. Use each archive's own checksum for transfer integrity.

The build uses the Git commit time in UTC for RUI's version fields. A checkout without Git metadata falls back to the modification time of `firmware/Field.ino`. To reproduce a specific build from a source archive, export `SOURCE_DATE_EPOCH` with the originating commit's Unix timestamp before running `scripts/build.sh`. Keep a separate `FIELD_TOOLS` directory per concurrent build because RUI stores the build stamp in the SDK's version source.

[Architecture and payload format](docs/architecture.md) · [Third-party notices](docs/licenses.md)

Original code is MIT licensed. Dependencies retain their own licenses. Use only with RAKwireless hardware and follow applicable radio rules. A frequency preset does not establish regulatory compliance.
