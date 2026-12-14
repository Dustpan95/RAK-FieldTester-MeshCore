# Windows, recovery and release gate

**Stop before installing custom firmware.** Only the manufacturer upgrade procedure is documented for this product. Returning to factory software after a failed third-party app is untested. Keep the working factory application in place.

## Read-only preflight

1. Charge the tester. Use a USB-C data cable. Confirm the COM port in Device Manager each time.
2. With the stock application running, close any serial terminals, download [Check-Bootloader.html](../preview/Check-Bootloader.html) and open it in desktop Chrome or Edge. Select only the tester's COM port. The page sends one read-only query and closes the port. It needs no software installation, service or internet connection. A version match only identifies the reference version. If unavailable, use the serial console at 115200. Record `AT+VER=?` and `AT+BOOTVER=?`. The latter reads the bootloader string in the [RUI3 command handler](https://github.com/RAKWireless/RAK-nRF52-RUI/blob/v4.1.0_263/cores/nRF5/component/service/mode/cli/atcmd_general.c). Do not send AT+BOOT. Keep device IDs and keys private.
3. Preserve your provisioning information securely. Verify the original [Plus V1.0.1 ZIP](https://downloads.rakwireless.com/LoRa/RAK10701-Plus/Firmware/RAK10701-PlusV1.0.1.ino.zip) using PowerShell in the download folder.

```powershell
Get-FileHash -Algorithm SHA256 .\RAK10701-PlusV1.0.1.ino.zip
```

Expected SHA-256 is `06521335715d77856d21237e25483cbddeb1e796c79c3501430158498a6c4190`. The official archive internally names its app RAK10701-P.ino.bin. Use only the verified Plus archive. RAK explicitly warns against reverting to P/L.

## What was checked

The RUI3 linker places the application at 0x27000 through 0xAEFFF, with RAM at 0x2000A190 up to 0x20040000. Factory defaults start at 0xAF000, user flash at 0xB0000, system configuration at 0xD0000. The linker references BOOT_VERSION at 0xFD800 and the BSP uses settings at 0xFF000. The RAK4630 reference HEX bundled in the RUI3 4.1.0 BSP records a bootloader start of 0xF4000 in UICR at 0x10001014 and the string `RUI_BOOT_0.7_nRF52840` at 0xFD800. These are BSP values, not a dump of the installed bootloader. The public key in the SDK could not be confirmed as a contiguous byte sequence in that HEX. Its presence or enforcement on a particular unit is unknown.

Both factory and project packages are application-only Nordic DFU, HW 52, application version 1, S140 7.2.0 ID 0x0100. The verification script checks the application digest and ECDSA init signature against the BSP public key. The BSP distributes its signing material publicly. This check establishes format and key compatibility, not exclusive vendor provenance or device acceptance.

The design requires no Arduino bootloader conversion, UF2 or SWD for a normal functioning USB DFU path. A failed app could disable USB entry. Confirm with RAK how to invoke DFU independently on VC and whether the same application version may be reinstalled. Without an independent bootloader entry path, service or SWD may be required. No VC SWD pad map or factory full-flash backup has been verified.

The [Plus certification photos](hardware.md#plus-specific-hardware-evidence) show labeled SWD contacts on the RAK4631 carrier of a test sample. The [RAK4631-R datasheet](https://docs.rakwireless.com/product-categories/wisblock/rak4631-r/datasheet/) confirms SWD support. RAK's [module conversion guide](https://docs.rakwireless.com/product-categories/wisblock/rak4631-r/dfu/firmware-conversion/) describes J-Link and RAKDAP1 for changing module firmware. It does not provide a full Plus factory image or a method to recover per-device provisioning. A generic module conversion could leave the display and field tester application unusable. These sources alone do not justify opening the tester or erasing flash.

## If the version query works but WisToolBox cannot connect

The owner reported `RUI_BOOT_0.7_nRF52840` from the Plus over USB. That matches the reference above and confirms a working serial command path with the current application. RAK [notes limited Plus support in WisToolBox 1.4.5](https://docs.rakwireless.com/product-categories/wisgate/rak10701-plus/firmware-update/). The cause of the connection failure on this device is unknown. Do not switch to an L/P image or replace the bootloader to work around it.

The RUI3 4.1.0 uploader uses Nordic's legacy pc-nrfutil serial DFU protocol. The [RAK package index](https://github.com/RAKWireless/RAKwireless-Arduino-BSP-Index/blob/main/package_rakwireless_com_rui_index.json) lists the [Windows tool archive](https://downloads.rakwireless.com/RUI/RUI3/Tools/pc-nrfutil-win32.tar.gz) under pc-nrfutil v6.1.7. The downloaded archive matched the index MD5 and had SHA-256 `94c274ff5049b085818dd49553763e6a85fe04a053861d9bbb6afa70d8ef253b`. The Linux executable in this tool package reports version 6.1.3. The Windows executable has not been run here.

For an **offline inspection only**, extract that archive with Windows tar and examine the official Plus ZIP in the same directory. These commands use no COM port.

```powershell
Get-FileHash -Algorithm SHA256 .\pc-nrfutil-win32.tar.gz
# Stop if the archive hash differs from the value above.
tar.exe -xzf .\pc-nrfutil-win32.tar.gz
.\win32\nrfutil.exe pkg display .\RAK10701-PlusV1.0.1.ino.zip
```

Expect one application of 531,200 bytes, HW 52, SD 0x100, and zero bootloader and SoftDevice bytes. The ZIP cannot replace a damaged bootloader.

In the cloud, `tests/dfu_serial.py` runs the BSP's Linux pc-nrfutil against newly allocated pseudo-terminals. It checks object sizes, offsets, CRC exchange and the exact received init packet and application for each archive. Each simulated receiver starts ready for DFU. This skips actual bootloader entry, signature acceptance, version policy, flash writes and reboot. A successful serial query or simulated transfer cannot establish those behaviors.

Before a hardware trial, obtain the following details from [RAK support](https://forum.rakwireless.com/) or validate them on a recoverable VC test unit. No device identifiers or keys are needed.

> For a RAK10701 Plus revision VC running Plus V1.0.1 with RUI_BOOT_0.7_nRF52840, what is the supported way to enter USB DFU if the application fails before USB starts? Can the official Plus V1.0.1 application ZIP be reinstalled over a RUI3 application with the same DFU version (1) using pc-nrfutil? If no independent entry is available, is SWD or factory service required, and what is the approved VC recovery procedure?

## Factory upgrade or recovery while WisToolBox still recognizes the Plus

1. Close serial terminals. Open WisToolBox Desktop on Windows, select START, locate the Plus, then CONNECT.
2. Confirm Field Tester Plus and the COM port. Open FIRMWARE. Select the vendor-approved Plus version. If unavailable, stop and ask RAK for the correct Plus package and reinstall authorization.
3. Select UPGRADE DEVICE, confirm the port, then UPGRADE. Maintain power until Successfully Updated. Check Settings and the serial firmware version after reboot. Verify provisioning before transmitting.
4. If the device cannot connect, try a known data cable and charged battery. Stop if enumeration fails. Ask RAK for VC recovery. Do not erase the chip, use generic WisBlock images or attempt a bootloader replacement.

Source: [RAK Plus upgrade instructions](https://docs.rakwireless.com/product-categories/wisgate/rak10701-plus/firmware-update/). RAK describes Custom upload for L/P conversion. It does not guarantee arbitrary custom packages on a Plus. [Module USB instructions](https://docs.rakwireless.com/product-categories/wisblock/rak4631-r/dfu/firmware-update-usb/) assume an accessible WisBlock reset button. A Windows custom-image procedure is pending validation on a recoverable unit.


## Recovery options built into the project

These paths require the custom application to reach the relevant startup stage. These are application features and cannot restore a device if RUI itself never starts.

### Project startup console

The following commands are for the custom application on a recoverable bench unit. They do not exist on the factory Plus. With USB power detected at startup the application gives RUI eight seconds to process USB commands before enabling its external peripherals. The display may stay dark during this interval. Battery-only startup skips the delay.

| USB command at 115200 with CRLF | Behavior |
| --- | --- |
| `ATC+FIELD=?` | Returns the current startup state. |
| `ATC+FIELD=HOLD` | During WAIT, keeps the application in HELD until RUN or restart. No configuration is written. |
| `ATC+FIELD=RUN` | Ends WAIT or HELD and starts peripherals on the next loop. |

WATCHDOG and BOOT_MISMATCH stay in the console and reject RUN. STARTING and ACTIVE reject HOLD. These commands do not perform DFU. The console can only be used if USB enumerates and the RUI event loop is functioning. The time available to a user may be shorter than eight seconds because Windows needs to detect the port. The pause is tested in native code only.

### Other recovery paths

* If the app runs, Settings → About displays the bootloader string and checks for a touch controller response and GNSS. USB firmware update asks for a second confirmation and checks USB power again before calling RUI's update entry point. Entering DFU reboots the tester. It does not transfer any files. USB power alone cannot prove a working data connection.
* If a watchdog reset is still reported by the SoftDevice on entry to setup, the application skips external peripheral initialization and leaves the RUI USB AT console available. A periodic recovery notice identifies this mode. ATZ requests a restart. This cannot handle faults before the application starts or guarantee the reset flag survives the bootloader.
* RAK's [forum report on USB recovery from Plus software](https://forum.rakwireless.com/t/14731) concerns an H device. A [separate P-model report](https://forum.rakwireless.com/t/13398) describes recovery after interrupted BLE updates. Neither verifies the VC procedure. The published Plus package contains the same RUI version, board variant and USB command strings as the build, which scripts/verify.sh checks alongside the application digest, signature and ELF.
