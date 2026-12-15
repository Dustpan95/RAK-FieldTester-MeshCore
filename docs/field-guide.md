# Field 0.4 user guide

This build targets the US915 RAK10701 Plus VC already running Field on RUI3 4.1.0. It is experimental. A previous version booted on one tester. This update still needs physical testing.

## Update in Chrome or Edge

1. Extract the outer update kit. Keep the inner application ZIP intact for command-line recovery. Save survey records first. A reboot clears unsaved history.
2. Use a charged tester with its antenna connected and a direct USB data cable. Close WisToolBox, terminals and other tabs using the tester. Disconnect other Nordic devices.
3. Open **Install-Field.html** in desktop Chrome or Edge. The installer carries the application and its signed init packet inside the page. Inspect the package details and check the confirmation box before entering update mode.
4. On the tester select **Settings → About → USB firmware update → Restart in DFU**. Immediately click **Choose DFU port & install** on the PC. Select the one Nordic USB DFU port belonging to the tester. Selection authorizes the transfer. No command line, file picker, extension or website is needed.
5. Leave the cable connected and the tab open until the transfer finishes and the tester restarts. Allow for the eight-second USB startup window. On the tester look for **Settings → FIELD v0.4**.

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

- **Profile** changes the node name and the second public hashtag channel. Use letters, digits, hyphen or underscore. The hashtag is normalized to lowercase. The first slot defaults to Public. The phone can replace either slot. Anyone with the hashtag can derive its key. Both settings are saved locally.
- **To** browses both groups and up to 12 discovered peers. Compare the displayed public key prefix independently. Select **Save peer** to retain a public key, name and type across reboots, up to eight. **Unsave** removes it from future starts. Live contacts stay until reboot. Locations, shared secrets and learned routes are excluded from the saved contact fields. **Reset path** returns a direct destination to flood discovery.
- Use **Profile** to switch advertisements between flood and zero hop. The latter requests local delivery without repeater propagation. Tap **Advert** or **Local** on the main screen to send. **GPS private** is the default. The phone can change this setting. Sharing can include your position in advertisements and permitted telemetry.
- Wait for a green GPS-synced UTC clock or tap **Set UTC** and enter YYYYMMDDHHMM. The gold manual clock lasts until GPS synchronization or a reboot. Open MeshCore before setting the time, since changing radio stacks can reboot the device.
- **Write** opens the keyboard. Use the case control and number layout for mixed text. Finish or delete a draft before changing recipient. **History** shows up to 32 session entries with destination, time and received signal readings when available. Timestamps on incoming messages depend on the sender. **Latest** returns to the newest message. A queue entry means local acceptance. Only direct messages use acknowledgements. A single direct acknowledgement can be pending at once.
- Match the peer's 910.525 MHz preset. The default is SF7 at 62.5 kHz. The optional 125 kHz setting requires matching peers. Standalone operation needs no phone. Client repeat defaults off. Incoming mesh commands cannot run the local tester console.

### Try an iPhone companion

Field 0.4 implements the 59 command IDs in the pinned MeshCore v1.19.0 companion protocol (revision 14). Real iOS discovery, first pairing, reconnection and app behavior remain unverified. The simulator’s **Simulate connected phone** button previews touchscreen menus. It has no Bluetooth radio.

1. Open **MeshCore → Phone → Start**. In the official MeshCore app choose Bluetooth and select **MeshCore-Field** or your renamed node. Your name is visible during discovery. You have two minutes to establish the initial link.
2. Enter the displayed six-digit PIN in the iOS pairing prompt. Pair only your own phone. The default uses a fresh passkey. If you set a fixed PIN in the app, it applies to subsequent pairings. Zero restores a random PIN. A bonded phone may reconnect during a later discovery window without another prompt.
3. Look for **Encrypted link**. Check the node identity, two channels, radio and time in the app. **Waiting for MTU** means the required Bluetooth packet size has yet to be negotiated. Stop and retry from the app. Use **Set UTC** indoors if the app does not supply time. GPS has priority.
4. Exchange a short message with a known peer. **Back** returns to touchscreen chat and leaves the phone connected. Both interfaces share the radio and node identity. A direct ACK may be pending for only one text at a time. The phone inbox keeps 12 recent incoming messages. Screen sleep leaves the connection active.
5. Use **Phone → Stop** before switching phones or editing the touchscreen profile. Home disconnects once sends finish. The single SX1262 can listen to MeshCore or the LoRaWAN monitor at a given time. A radio stack change can reboot the tester.

#### Contacts, channels and radio

- Add, edit, remove, favorite, share, import and export contacts from the app. Up to 12 live peers fit. The eight touchscreen pin slots remain available within that total. App edits persist, including supplied peer locations and routes. Automatic discoveries stay in RAM unless explicitly saved. Sharing or exporting another contact requires its signed advertisement in the current session. Manual entries alone cannot produce one. Removing a contact is blocked while a draft or direct send is pending.
- Both channel slots accept an app name and a 16-byte key. Back up channel keys privately first. After an edit, the tester shows the app channel name and drops queued phone messages for that slot. It refuses changes that would redirect a draft. To revert, stop Bluetooth, clear the draft, then choose **To → affected channel → Restore** and confirm. This replaces that key with the original Public or hashtag channel.
- A saved phone radio profile takes precedence over the touchscreen presets. Use a permitted US915 configuration that matches your peers. The build accepts 902–928 MHz, supported SX1262 bandwidths, SF5–12, coding rates 4/5–4/8 and requested power −9 to 22 dBm. Client repeat is restricted to the upstream US frequency of 918.000 MHz and defaults off. Observe local operating limits. To return to Field settings tap **Settings → App radio**. That clears the frequency and power override and turns repeat off. Other instruments retain their own channel plans.
- For rooms and repeaters use your authorized login, status and command controls in the app. Field forwards the phone’s requests and returns replies. Login success, telemetry availability and administrative permissions depend on the remote node. No device password is saved by Field.
- Telemetry can include battery voltage, MCU temperature and opt-in position. Temperature is internal to the chip. The GPS switch in companion settings selects use of the local fix for MeshCore. A phone-provided position can be used when no local fix is selected or available. It expires on disconnect. **GPS private** prevents position publication. Review location and telemetry permissions after connecting. App settings may enable sharing. Sharing starts off after entering MeshCore. GPS time sync and survey operation are independent.
- This firmware supports the companion's core CLI operations for name, radio, power, timing, PIN, path hashes, multi-ACK, GPS and version queries. Hardware-specific CLI extensions, Wi-Fi and Bluetooth firmware updates are unavailable. Name length is limited to 15 bytes. Radio logs and push events are best-effort. Keep actual user data and device secrets private.

#### Identity and recovery

Only connect a trusted phone. It can see channel keys, read queued messages, send and sign as your node, change settings and request a reboot. Flash records are unencrypted. MeshCore reset and settings reset do not revoke Bluetooth bonds.

For **private key export**, **import** or **MeshCore reset**, first open **MeshCore → Phone → Identity access** on an encrypted connection. Select the specific action and confirm **Allow once / 60 seconds**. Then request that action in the app. **Cancel approval**, sleep, timeout or disconnect cancels the grant. Never post a private key or screenshot of it. Anyone with that key can impersonate the node.

Import replaces the identity and reboots. Reset generates a different MeshCore identity, restores the MeshCore profile and clears companion settings and saved peers. Both discard unsaved histories. Back up your identity and channels first. These actions do not erase LoRaWAN provisioning. Power loss during a multi-page operation can leave a partial update. Reinstalling old firmware cannot recover a replaced identity.

#### First iPhone test

Use a known peer and a channel you are allowed to use. Keep the antenna attached. Leave identity and channel keys unchanged during this test.

1. With Bluetooth off, check the touchscreen name, radio preset, saved peers and time. Confirm the tester can exchange a message with the peer before pairing.
2. Pair as above. Compare the app's node name, time and channel names with the tester. If prompted to configure the radio, confirm your local settings before accepting.
3. Send a short direct message from the app. Wait for the peer's acknowledgement. Ask for a reply, then check that it appears in both the app and the tester's history.
4. With the phone connected, send from the touchscreen. Have the peer confirm receipt. Test a group message separately. Group sends have no individual delivery acknowledgement.
5. Use **Phone → Stop**, then **Start** and reconnect. Confirm the identity stays the same. Stop again and send from the touchscreen with the phone disconnected.
6. After all sends finish, return Home. Check the scanner, meter, LoRaWAN monitor and settings. Save any data before switching radio stacks. Open Field Testing without joining or starting a survey unless you intend to transmit.

If a step fails, record the step, iOS and MeshCore app versions, and the exact status text on the tester. Omit pairing codes, keys, device identifiers, coordinates and message contents.

### Network and range

**Phone → Network** works with Bluetooth off. Peers and repeaters are learned contacts, including saved entries. They may no longer be reachable. Last RX shows radio signal. Hops refer to the last received flood message. Direct totals and round-trip time cover this session.

Use **To** to select a chat peer. Open **Phone → Range** and tap **Send** for one real direct message reading “Range check” with a sequence number. Wait for ACK or timeout before repeating. **Reset** clears that test count. The distance estimate needs a current local GPS fix and a peer-advertised position, which may be stale. Delivery can use repeaters. This is an end-to-end check, not a direct RF distance measurement.

## Other instruments

- **Freq Scanner** shows energy. Tap **Peak** to lock the strongest sampled frequency. Tap one of ten spectrum regions to lock its center bin. Tap **Stats** under the waterfall for the lowest and highest percentage of samples above −100 dBm. Check sample counts and let several sweeps complete before comparing. Tap either result to lock it. **Sweep** resumes scanning. **Reset** clears statistics. Setup changes range, step and dwell. Energy alone does not identify a packet.
- **Signal Meter** uses the selected frequency and bandwidth. **Hold** freezes the trace. **Live** resumes sampling. Tap the graph to reset. A packet SNR reading ages out after five seconds in live mode.
- **Field Testing** uses the tester's separate RUI OTAA provisioning. Verify the sub-band and permission to transmit before joining. Start sends location when available. Pause before exporting CSV over USB. **Log** browses up to 128 completed uplinks, GPS coordinates in E7, acknowledgements and any associated downlink. Missing acknowledgements alone cannot establish uplink loss. Compare sequence numbers in ChirpStack. Field Desk plots valid survey fixes north-up, colors them by ACK and downlink, and exports GeoJSON. Missing fixes stay in CSV.
- **Settings → Status** shows touch and receiver detection, fix information, clock source and the radio preset. **About** contains bootloader status and update controls. Preference reset leaves Mesh identity, profile, saved contacts and network credentials intact.
