# Field 0.4 engineering build

See the [operating guide](field-guide.md) for each screen, privacy boundaries and the offline Chrome and Edge installer. The update targets existing Field installations on Plus VC. No public firmware binary is posted. The new application and browser transfer have not been tested on physical hardware.

- Version 0.4 adds the v14 companion command set, configurable radio and channel slots, persistent phone contacts, scopes, signatures, telemetry, route tracing, repeater and room client operations. The native test checks a successful response for each of the 59 upstream command IDs. This measures command coverage, not complete iOS parity or every argument combination.
- The six touchscreen tools remain available. Phone access stays opt-in. Sensitive identity changes require one-time physical approval. Review the operating guide before changing identity or channels. The simulator includes a demo link for the new screens.
- Mock BLE tests exercise authorization, link isolation, MTU and queue boundaries. Two in-memory MeshCore nodes exercise the binary phone adapter. The official iPhone app, physical radio, TFT band rendering and real BLE stack have yet to be tested together.
- Verified using independent synthetic LoRaWAN 1.0.x vectors with 240 payload sizes, including modified MIC rejection and explicit counter upper bits.
- Paired the official MeshCore implementation in memory for named advertisements, zero-hop discovery, group and direct exchange, acknowledgement and saved peer restoration.
- Exercised touchscreen workflows in Chromium. Tested generated Web Serial transfers against a synthetic Nordic receiver with resume, disconnect, corruption, cancellation, wrong port and rejection cases. The installer embeds the verified init packet and application only.
- Still needed on hardware are physical DFU port identification and timing, screen checks, receiver sensitivity, GNSS synchronization, on-air packet comparison, and measured memory and power use.

## Historical v0.1 engineering snapshot

**No installation approval.** The application-only build was linked in Linux for RUI3 4.1.0 with US915 support. The development run reported 418,200 bytes of program storage and 132,824 bytes of static RAM after path normalization. This does not measure stack high-water or heap availability on a device. Use scripts/verify.sh after each build to record actual hashes. The simulator and read-only bootloader checker are the only browser downloads.

| Evidence | Scope |
| --- | --- |
| Compiled | nRF52840 application, RUI3 LoRaWAN, SX1262 adaptation, official MeshCore, display, FT6336U reads, GNSS, persistence and watchdog |
| Native tested | USB startup pause, watchdog and version locks, mocked flash errors and page conflicts, ChirpStack v4 decoder against the firmware encoder, header/length matrix, EUI order, filters, all sub-bands, timer rollover, scan statistics, payload privacy, MeshCore packet encode/decode and hash, two-client discovery, identity storage, GPS opt-in, group and direct messages and ACK over an in-memory link |
| Browser tested | Six modes, keyboard and queue, monitor filtering, tuning, lock, synthetic OTAA and CSV, local preferences |
| Simulated serial DFU | The RUI Linux host tool transmitted both the project and factory ZIP contents to separate virtual serial ports. Each init packet and application matched its archive byte for byte. |
| Owner-reported hardware check | A Plus running the manufacturer's firmware returned `RUI_BOOT_0.7_nRF52840` over USB. The owner then installed 5d77fed and reached the MeshCore send warning on the touchscreen. The clock fix has yet to run on the tester. |

## MeshCore send warning in 5d77fed

With automatic reports enabled and implicit reads disabled, SparkFun 2.2.27 returns false from `getPVT()`. This prevented the application from reading GPS time and position. The new build enables implicit reads and distinguishes missing time, a radio fault and a pending direct acknowledgement. The old warning alone cannot identify the cause on a specific unit.

After entering MeshCore, give the receiver a clear view of the sky or tap **Set UTC**. Enter the current UTC year, month, day, hour and minute (12 digits in 24-hour format). Check the UTC date as it may differ from the local date. Tap **Set** at the start of the minute. Gold indicates a manual clock, green indicates a clock synchronized by GPS. A reboot clears the clock. Keep **GPS private** selected to omit location. Retry **Advert** or reopen **Write** and tap **Send**. An unsuccessful send keeps the draft and never retries automatically. **Queued** indicates local acceptance only.

Native tests cover a simulated receiver, invalid dates, time without position and stale coordinates. Browser tests cover the keypad, retained draft and transition to simulated GPS time. On-air reception and physical GNSS operation remain unverified.

Open work includes VC recovery if the application fails to start, electrical and touch validation, on-air MeshCore interoperability, GNSS time and entropy checks, compliant RF testing, live ChirpStack integration, power measurements and watchdog fault injection. The simulator skips hardware reboot delays and simulates joins and sends. It does not exercise RF, crypto exchange or GNSS silicon.

No deep sleep, secure credential erase, adaptive frequency hopping, factory gateway analytics or independent hardware recovery test. Credentials must already be provisioned. CSV and chats are session-only. Battery levels are approximate. Do not use field results for safety-critical decisions.

## Verification record

The [previous clean build](https://github.com/Dustpan95/RAK-FieldTester-MeshCore/actions/runs/49419516254) passed on 6d08171. The subsequent development build with startup and storage checks produced a 419,320-byte application. The DFU archive matched the linked ELF, passed signature checks and transferred to a simulated serial receiver. Its ZIP SHA-256 was `3d67d46819f912dc75e92a7b19b3e13980165278143dd0d19520387ffaaa9d9e`. Build paths, timestamps and signatures can vary between environments. Use the checksum list generated for each build.

[Clean CI for ef9ee4d](https://github.com/Dustpan95/RAK-FieldTester-MeshCore/actions/runs/49420599942) passed native, browser, ChirpStack codec, firmware, ELF, package and simulated serial checks. The clean runner reported 419,392 program bytes, 132,824 bytes of globals and a 420,208-byte application. The original development and CI images differed in size by 888 bytes. Remapping only the SDK directory from the cloud path to the runner path with the original RUI timestamp reproduced that exact difference. Seventeen file references grew by 52 bytes each, with the remaining four bytes consistent with alignment.

## Reproducing an application

GCC now maps local paths to `field` and `deps` and the RUI build timestamp comes from the commit time in UTC or an explicit `SOURCE_DATE_EPOCH`. A test using 1797291430 as the epoch and separate source and dependency directories produced identical 419,016-byte applications with SHA-256 `126df7b814dd95d79643971862f3b0c131a38f69a0ca8d476965b0bdaf4dda5e`. A different commit time can change this digest even if only the documentation changed.

For each build, compare the SHA-256 of `link-check.bin` in the verification output. This is the linked application checked byte-for-byte against the signed ZIP. Nordic's packager can sign identical bytes differently. Verify the signature and use the ZIP checksum for the particular archive being transferred. The build does not claim byte-identical ZIPs. Matching a hash does not prove hardware recovery.

The serial checker passed simulated stream tests and the owner reported a match over USB. WisToolBox connectivity remains unresolved.

The published simulator is the browser-tested cloud copy. To verify it from the repository root run `(cd preview && sha256sum -c SHA256SUMS)`.
