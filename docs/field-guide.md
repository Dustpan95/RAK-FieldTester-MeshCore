# Field 0.3 user guide

This build targets the US915 RAK10701 Plus VC already running Field on RUI3 4.1.0. It is experimental. A previous version booted on one tester. This update still needs physical testing.

## Update in Chrome or Edge

1. Extract the outer update kit. Keep the inner application ZIP intact for command-line recovery. Save survey records first. A reboot clears unsaved history.
2. Use a charged tester with its antenna connected and a direct USB data cable. Close WisToolBox, terminals and other tabs using the tester. Disconnect other Nordic devices.
3. Open **Install-Field.html** in desktop Chrome or Edge. The installer carries the application and its signed init packet inside the page. Inspect the package details and check the confirmation box before entering update mode.
4. On the tester select **Settings → About → USB firmware update → Restart in DFU**. Immediately click **Choose DFU port & install** on the PC. Select the one Nordic USB DFU port belonging to the tester. Selection authorizes the transfer. No command line, file picker, extension or website is needed.
5. Leave the cable connected and the tab open until the transfer finishes and the tester restarts. Allow for the eight-second USB startup window. On the tester look for **Settings → FIELD v0.3**.

Only the USB identifiers 1915:521F are allowed. They indicate a Nordic bootloader family and cannot prove the physical model. A missing port can mean DFU timed out, another app owns it, the driver is unavailable or the identifiers differ. If the home screen returns, repeat step 4. If the page shows an interrupted transfer, check whether the new application booted before attempting the same build again. A mismatched partial application stops the browser transfer. See the supplied manual fallback and [recovery notes](recovery.md). A broken USB entry path may require hardware service. No independent VC recovery has been proven.

The installer checks the two embedded SHA-256 values before enabling the button. These detect corruption. Keep the HTML from a trusted source because a modified page could also change its checks. The signer is the publicly distributed RUI SDK. A successful transfer only establishes bootloader acceptance. Verify the actual screen and peripherals.

## Receive nearby LoRaWAN devices

Use **Settings → US915 SB2** for the second sub-band. Start **LoRaWAN Monitor**. It listens without joining, sending acknowledgements or accepting join requests. A real network server and gateway are still needed for OTAA activation. A node can emit join requests with no successful join. An already activated node can send uplinks on its normal schedule.

- For discovery, use **Tune → Hop**. Tap the millisecond button to cycle dwell time. A full cycle covers 33 settings in about a minute at the default 1.8 s dwell. Short dwell can cut off slow frames. This single SX1262 cannot hear more than one channel and data rate at a time.
- For a known test node, match the channel and data rate under **Tune** and tap **Lock**. For example, US915 SB2 channel 8 at DR0 is 903.9 MHz, SF10, 125 kHz. DR1 through DR3 use SF9 through SF7. Wide DR4 uses channel 65 at 904.6 MHz and 500 kHz. Use **Inspect → Tune RX** to follow a captured tuple. A hopping node may move elsewhere on the next uplink.
- The header shows the current receiver. Each record shows the setting at capture, uptime, RSSI and SNR. **History** cycles through the last 32 matching frames. **Devices** tracks recent IDs even while the history filter is on. **Filter** keeps the matching records and future frames. **Clear** resumes collecting all IDs. Counters include unfiltered traffic. An address may be reused. A join request and a data frame cannot be reliably linked from their visible headers alone.
- **Inspect** shows join identifiers or the transmitted frame counter low word, port and payload bytes. **Page** advances 48 bytes. A port of −1 means no FPort. Ordinary application bytes are encrypted. No session keys are required to see the headers.

### Office commissioning without a gateway

1. Power up your node and listen on its configured sub-band. If its channel and data rate are known, lock them. A join request identifies a DevEUI. A data uplink shows a session DevAddr. Treat them as separate records. Confirm any association from your device configuration or server.
2. Under **Devices**, use **Prev** and **Next** to select an ID. Tap **Activity & alerts → Label**, type a short name and save. Tap **Watch off** to cycle the expected reporting period from 10 seconds to one hour and back to off. Set this only for predictable traffic.
3. **Overdue** starts at 1.5 intervals and **Silent** at three. **Late** counts both. These alerts describe local reception. Interference, hopping and missing coverage can all produce gaps. Returning to Monitor restarts the alert timer. The counter is the low 16 bits. Gaps estimate skipped counter values. Repeats may be retries. Large backwards jumps may indicate a reset.
4. Use **Older** and **Newer** for the last six observations. **CSV** exports those records for the selected ID over USB. Labels, watches and history are in RAM. Up to 24 IDs fit. When full, new IDs replace the least recently seen unlabelled, unwatched entry outside the current selection. If all are protected, new IDs are skipped. Clear labels by saving an empty label.
5. Open **Field-Desk.html** on your computer and use **Listen over USB** in Chrome or Edge at the normal application port before tapping CSV. Or import saved CSV files. Use **Save activity CSV** before clearing or closing. Repeated exports append duplicate rows. Clear before changing sessions or switching from samples. Keep files private.
6. To compare against your own ChirpStack records later, load JSON uplink events from the same session. One object, an array or one object per line works. Candidates share devAddr, the low 16 bits of fCnt and fPort. Check the time and session manually. A missing match cannot prove gateway failure. No live connection, keys or device reconfiguration is involved.

### Read your own application data

For one authorized **LoRaWAN 1.0.x** session at a time, select a data uplink, tap **Inspect → Keys** and enter hex directly on the tester. Use only your device's current session values. Never send keys in chat or enter them in the browser. The simulator disables key entry.

1. Enter the 32 hex digits of NwkSKey in normal display order.
2. Enter the 32 hex digits of AppSKey.
3. Enter four hex digits for the top 16 bits of the full uplink counter. Use **0000** for counters below 65,536. For example, full counter 65,539 needs **0001** when the captured low word is 3.
4. Tap **Read**. A matching network MIC enables application decryption on ports 1–223. Check the hex or printable text against your sensor format. The MIC validates the network key and counter. It cannot validate AppSKey, prove freshness or identify the sensor format. Binary values require the device's codec. The Field-format hint on port 10 is a heuristic.
5. **Forget** clears the active session. Home, screen sleep and reboot also clear the monitor session. Session keys are never written to flash or exported. After a rejoin or counter rollover, re-enter the correct session data. No LoRaWAN 1.1 MIC processing, root key derivation, MAC command decryption or join server is included.

## MeshCore

- **Profile** changes the node name and the second public hashtag channel. Use letters, digits, hyphen or underscore. The hashtag is normalized to lowercase. The first group remains Public. Anyone with the hashtag can derive its key. Both settings are saved locally.
- **To** browses both groups and up to 12 discovered peers. Compare the displayed public key prefix independently. Select **Save peer** to retain a public key, name and type across reboots, up to eight. **Unsave** removes it from future starts. Live contacts stay until reboot. Locations, shared secrets and learned routes are excluded from the saved contact fields. **Reset path** returns a direct destination to flood discovery.
- Use **Profile** to switch advertisements between flood and zero hop. The latter requests local delivery without repeater propagation. Tap **Advert** or **Local** on the main screen to send. **GPS private** is the default. Sharing only applies to adverts with a valid position.
- Wait for a green GPS-synced UTC clock or tap **Set UTC** and enter YYYYMMDDHHMM. The gold manual clock lasts until GPS synchronization or a reboot. Open MeshCore before setting the time, since changing radio stacks can reboot the device.
- **Write** opens the keyboard. Use the case control and number layout for mixed text. Finish or delete a draft before changing recipient. **History** shows up to 32 session entries with destination, time and received signal readings when available. Timestamps on incoming messages depend on the sender. **Latest** returns to the newest message. A queue entry means local acceptance. Only direct messages use acknowledgements. A single direct acknowledgement can be pending at once.
- Match the peer's 910.525 MHz preset. The default is SF7 at 62.5 kHz. The optional 125 kHz setting requires matching peers. Standalone operation needs no phone. Forwarding and remote administration are disabled.

### Try an iPhone companion

This is an experimental subset of the MeshCore companion protocol. iOS discovery, pairing and app compatibility still need a real-device check. You can use the touchscreen throughout. One radio can run MeshCore or LoRaWAN Monitor at a time.

1. Open **MeshCore → Phone → Start**. On the iPhone open the official MeshCore app, choose its Bluetooth connection option and look for **MeshCore-** followed by your node name. The name is public during discovery.
2. Pair only with your own phone. On first pairing enter the six digits displayed on the tester in the iOS prompt. Never share the code. A previously bonded phone may reconnect without a new prompt during discovery. Stop if an unexpected connection appears. The initial connection window lasts two minutes.
3. Look for **Encrypted link**, then check that the app shows the same node and channels. If it stays at **Waiting for MTU**, the link has not negotiated the required packet size. Stop, then retry from the app. The simulator has no Bluetooth.
4. Check **Settings → Status** for the UTC source after disconnecting. The app can supply time if it sends a clock update. GPS takes priority. **Set UTC** remains available indoors. Time sync never enables location sharing.
5. Test a short message with a known peer. The phone shares your mesh identity and can read contacts, both open channels and up to 12 queued incoming messages. Oldest messages can be lost on overflow. One direct ACK can be pending across both interfaces. Phone messages preserve the touchscreen draft. Unsupported operations include key export, changing radio settings, writing contacts, channel management and firmware updates over Bluetooth.
6. **Back** returns to standalone controls while keeping the link active. **Phone → Stop** disconnects. Going Home also closes the link once the radio is idle. Screen sleep alone leaves it active. Stop before editing the profile. Changing the hashtag clears the phone inbox so old messages cannot appear under a different channel.

### Network and range

**Phone → Network** works with Bluetooth off. Peers and repeaters are learned contacts, including saved entries. They may no longer be reachable. Last RX shows radio signal. Hops refer to the last received flood message. Direct totals and round-trip time cover this session.

Use **To** to select a chat peer. Open **Phone → Range** and tap **Send** for one real direct message reading “Range check” with a sequence number. Wait for ACK or timeout before repeating. **Reset** clears that test count. The distance estimate needs a current local GPS fix and a peer-advertised position, which may be stale. Delivery can use repeaters. This is an end-to-end check, not a direct RF distance measurement.

## Other instruments

- **Freq Scanner** shows energy. Tap **Peak** to lock the strongest sampled frequency. Tap one of ten spectrum regions to lock its center bin. Tap **Stats** under the waterfall for the lowest and highest percentage of samples above −100 dBm. Check sample counts and let several sweeps complete before comparing. Tap either result to lock it. **Sweep** resumes scanning. **Reset** clears statistics. Setup changes range, step and dwell. Energy alone does not identify a packet.
- **Signal Meter** uses the selected frequency and bandwidth. **Hold** freezes the trace. **Live** resumes sampling. Tap the graph to reset. A packet SNR reading ages out after five seconds in live mode.
- **Field Testing** uses the tester's separate RUI OTAA provisioning. Verify the sub-band and permission to transmit before joining. Start sends location when available. Pause before exporting CSV over USB. **Log** browses up to 128 completed uplinks, GPS coordinates in E7, acknowledgements and any associated downlink. Missing acknowledgements alone cannot establish uplink loss. Compare sequence numbers in ChirpStack. Field Desk plots valid survey fixes north-up, colors them by ACK and downlink, and exports GeoJSON. Missing fixes stay in CSV.
- **Settings → Status** shows touch and receiver detection, fix information, clock source and the radio preset. **About** contains bootloader status and update controls. Preference reset leaves Mesh identity, profile, saved contacts and network credentials intact.
