# v0.1 engineering snapshot

**No installation approval.** The application-only build was linked in Linux for RUI3 4.1.0 with US915 support. The development run reported 417,660 bytes of flash and 128,652 bytes of static RAM. This does not measure stack high-water or heap availability on a device. Use scripts/verify.sh after each build to record actual hashes. The simulator and read-only bootloader checker are the only browser downloads.

| Evidence | Scope |
| --- | --- |
| Compiled | nRF52840 application, RUI3 LoRaWAN, SX1262 adaptation, official MeshCore, display, FT6336U reads, GNSS, persistence and watchdog |
| Native tested | Header/length matrix, EUI order, filters, all sub-bands, timer rollover, scan statistics, payload privacy, MeshCore packet encode/decode and hash, two-client discovery, identity storage, GPS opt-in, group and direct messages and ACK over an in-memory link |
| Browser tested | Six modes, keyboard and queue, monitor filtering, tuning, lock, synthetic OTAA and CSV, local preferences |
| Simulated serial DFU | The RUI Linux host tool transmitted both the project and factory ZIP contents to separate virtual serial ports. Each init packet and application matched its archive byte for byte. |
| Owner-reported hardware check | A Plus running the manufacturer's firmware returned `RUI_BOOT_0.7_nRF52840` over USB. No custom code has been tested on the device. |

Open work includes VC recovery if the application fails to start, electrical and touch validation, on-air MeshCore interoperability, GNSS time and entropy checks, compliant RF testing, ChirpStack integration, power measurements and watchdog fault injection. The simulator skips hardware reboot delays and simulates joins and sends. It does not exercise RF, crypto exchange or GNSS silicon.

No Bluetooth companion protocol, deep sleep, secure credential erase, adaptive frequency hopping, factory gateway analytics or independent hardware recovery test. Credentials must already be provisioned. CSV and chats are session-only. Battery levels are approximate. Do not use field results for safety-critical decisions.

## Verification record

[GitHub Actions run 49415014617](https://github.com/Dustpan95/RAK-FieldTester-MeshCore/actions/runs/49415014617) passed on c0b64b2. The clean runner reported 417,316 bytes of program storage, 128,620 bytes of globals and a 418,132-byte DFU application. At that revision the development machine reported a 417,244-byte DFU application. Both passed the package checks. The builds include absolute paths and build-time information, so use each build's own SHA-256 list. The difference in application size has not been isolated. No binary reproducibility claim or flash release is made.

The subsequent USB recovery build adds the guarded DFU screen and a watchdog recovery path. Its 418,476-byte application was checked byte-for-byte against the cloud ELF. The serial checker passed simulated stream tests and the owner reported a match over USB. WisToolBox connectivity remains unresolved.

The published simulator is the browser-tested cloud copy. To verify it from the repository root run `(cd preview && sha256sum -c SHA256SUMS)`.
