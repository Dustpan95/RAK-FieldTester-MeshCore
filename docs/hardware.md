# Hardware evidence and outstanding checks

Target reported by the owner: RAK10701 Plus VC, factory V1.0.1, RUI_4.1.0_RAK4631. With Plus firmware installed, the owner reported `RUI_BOOT_0.7_nRF52840` from the read-only USB query. It matches the RUI3 4.1.0 reference string. The query establishes the version reported by this unit. It does not read the bootloader binary or verify flash contents. No electrical measurements or radio tests have been performed.

RAK's [Plus firmware guide](https://docs.rakwireless.com/product-categories/wisgate/rak10701-plus/firmware-update/) explicitly states that L, P and Plus share hardware. It also warns the upgrade is one way. This supports using [RAK's P/L source at 1a67e3a](https://github.com/RAKWireless/RAK10701-Field-Tester/tree/1a67e3a5cc1696dff895e0b0821feea41f5bf8ea/RAK10701-P-L.v1.1.2/RAK10701-P-L.v1.1.2) as wiring evidence. It is not a revision VC schematic. The [Plus datasheet](https://docs.rakwireless.com/product-categories/wisgate/rak10701-plus/datasheet/) confirms the touchscreen, GPS, 3.7 V 3200 mAh Li-ion battery and USB-C charging.

The following map combines that firmware with the [4.1.0 RAK4631 variant](https://github.com/RAKWireless/RAK-nRF52-RUI/tree/v4.1.0_263/variants/WisCore_RAK4631_Board) in variant.h and board-config.h.

| Function | RUI pin / connection | Evidence |
| --- | --- | --- |
| Peripheral power | WB_IO2 P1.02 high | vendor sketch setup |
| ST7789 TFT | 240 × 320, rotation 3 for landscape, CS P0.26, CLK P0.03, MOSI P0.30, DC WB_IO4 P0.04 | Inc/tft.h, Src/tft.cpp |
| Backlight | WB_IO3 P0.21 PWM | Src/pwm.cpp |
| Shared reset and side button | WB_IO5 P0.09, return to pull-up after display initialization | Inc/tft.h, Inc/tp.h, Inc/button.h |
| FT6336U | I²C 0x38, INT WB_IO6 P0.10. Screen x = 319 − raw y, screen y = raw x | Src/tp.cpp and FT6336U library |
| Touch and u-blox GNSS | SDA P0.13, SCL P0.14, GNSS default 0x42 UBX NAV-PVT | Src/gps.cpp, SparkFun defaults |
| Battery | WB_A0 P0.05, 10-bit ADC. 562, 584, 604, 635 counts mark 25, 50, 75, 100 percent | Src/bat.cpp level thresholds. Approximate, no fuel gauge calibration |
| SX1262 | internal NSS P1.10, CLK P1.11, MOSI P1.12, MISO P1.13, DIO1 P1.15, BUSY P1.14, reset P1.06, DIO2 P1.07, antenna switch P1.05 | board-config.h. Controlled by RUI |

Confirm the VC board revision, actual controller IDs, touch corners, battery against a meter, GNSS and side button behavior on a bench before field use. No charger register writes or guessed power latch sequence. Sleep currently turns off backlight only. Do not treat the side button as a confirmed bootloader reset switch.

## Plus-specific hardware evidence

RAK links a [Plus certification report](https://downloads.rakwireless.com/LoRa/RAK10701-Plus/Certification/RAK10701-Plus_FCC_Report.pdf) from the [Plus datasheet](https://docs.rakwireless.com/product-categories/wisgate/rak10701-plus/datasheet/). The UL report number is 4792105819-2-EMC-1. The copy examined had SHA-256 `8176808b60b8c1a9bff088ac82f2c7936b1441bdd57f87184abb36de0cec2c04`.

| Report page | What is visible on the test sample |
| --- | --- |
| 30 | A RAK4630 radio module on a carrier and a display interface marked RAK14015 Ver A TFT |
| 31 | Base marked RAK19007V2_VB and a switch adjacent to USB-C |
| 36 | RAK4631 V2.0 carrier with contacts labeled 3V3, SWDIO, SWCLK, GND and RST |

The board markings describe separate parts in one tested assembly. They do not identify which of those parts the owner's VC designation refers to. The photos cannot establish USB bootloader entry, touchscreen controller revision, voltage levels or access on a closed tester. RAK's published Plus V1.0.1 application contains u-blox I²C diagnostic strings and a TFT/touch test. This supports the GNSS interface choice but does not verify the exact receiver or touch chip on a given unit.
