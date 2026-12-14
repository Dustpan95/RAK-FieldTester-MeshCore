# v0.1 engineering snapshot

**No installation approval.** The application-only build was linked in Linux for RUI3 4.1.0 with US915 support. The development run reported 416,428 bytes of flash and 128,620 bytes of static RAM. This does not measure stack high-water or heap availability on a device. Use scripts/verify.sh after each build to record actual hashes. Only the tested browser simulator is included as a prebuilt download.

| Evidence | Scope |
| --- | --- |
| Compiled | nRF52840 application, RUI3 LoRaWAN, SX1262 adaptation, official MeshCore, display, FT6336U reads, GNSS, persistence and watchdog |
| Native tested | Header/length matrix, EUI order, filters, all sub-bands, timer rollover, scan statistics, payload privacy, MeshCore packet encode/decode and hash |
| Browser tested | Six modes, keyboard and queue, monitor filtering, tuning, lock, synthetic OTAA and CSV, local preferences |
| Physically verified | None. No equipment was touched. |

Open work includes VC bootloader and independent recovery confirmation, electrical and touch validation, on-air MeshCore interoperability, GNSS time and entropy checks, compliant RF testing, ChirpStack integration, power measurements and watchdog fault injection. The simulator skips hardware reboot delays and simulates joins and sends. It does not exercise RF, crypto exchange or GNSS silicon.

No Bluetooth companion protocol, deep sleep, secure credential erase, adaptive frequency hopping, factory gateway analytics or on-device USB updater UI. Credentials must already be provisioned. CSV and chats are session-only. Battery levels are approximate. Do not use field results for safety-critical decisions.
