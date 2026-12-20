# What each series supports

[日本語](support-status.ja.md)

Every series can be built as `Generic <SERIES>` and written with the bundled `ch32rv`. "Implemented (untested)" means
ch32rv writes it with the same family's procedure, but it has not been checked on hardware for that series. For support by
route and by probe, see [Upload routes](../guide/upload-routes.md).

| Series | Build | Upload |
|---|---|---|
| CH32V002 | Implemented | Implemented |
| CH32V003 | Implemented | Implemented |
| CH32V004 | Implemented | Implemented |
| CH32V005 | Implemented | Implemented |
| CH32V006 | Implemented | Implemented |
| CH32V007 | Implemented | Implemented |
| CH32M007 | Implemented | Implemented |
| CH32V103 | Implemented | Implemented |
| CH32V203 | Implemented | Implemented |
| CH32V208 | Implemented | Implemented |
| CH32V303 | Implemented | Implemented |
| CH32V305 | Implemented | Implemented |
| CH32V307 | Implemented | Implemented |
| CH32V317 | Implemented | Implemented |
| CH32X033 | Implemented | Implemented |
| CH32X035 | Implemented | Implemented |
| CH32L103 | Implemented | Implemented |
| CH32M103 | Implemented | Implemented (untested) |
| CH32V205 | Implemented | Implemented |
| CH32V407 | Implemented | Implemented (checked with OEP) |
| CH32V467 | Implemented | Implemented (untested) |
| CH32X305 | Implemented | Implemented (untested) |
| CH32X315 | Implemented | Implemented |
| CH32M030 | Implemented | Implemented (checked with OEP) |
| CH32H415 | Implemented | Implemented (untested) |
| CH32H416 | Implemented | Implemented (untested) |
| CH32H417 | Implemented | Implemented (LinkE, DFU) |

## Product-board specifics

On CH32X315 the write target is the 192 KiB of zero-wait flash. The physical capacity including the extra nonzero-wait area
is not used for upload.maximum_size. The upload implementation is separate from how far Arduino's peripheral APIs and each
connection route have been checked on hardware.

On CH32V303 / V307 / V317 RC, VC, WC and SC, the board menu's **Flash / RAM Split** chooses how the 320 KiB of internal SRAM
is divided between the flash copy (the part that runs without wait states) and RAM. There are five splits; the default is
the factory 256 KiB + 64 KiB.

- 288 KiB + 32 KiB
- 256 KiB + 64 KiB
- 224 KiB + 96 KiB
- 192 KiB + 128 KiB
- 128 KiB + 192 KiB (newer lots only)

- The linker script and upload.maximum_size / maximum_data_size follow the menu's split.
- The chip's split is set by bits [7:5] of the USER option byte. At startup the core (ch32rv_option_user.c) compares it with
  the menu's split. If they differ, it rewrites only USER, leaving the other option bytes as they are, and resets. The
  rewrite happens only the first time after the split changes; after that it only compares.
- A chip with read protection is not rewritten. Nor is it rewritten when the option bytes already hold the menu's value but
  the chip runs with a different split (a lot that does not support 128 KiB + 192 KiB). In both cases it stops there.
- CBT6 / RBT6 (V303) do not have this split. The menu is shown, but the linker script and the limits stay the ones for
  that part.

CH32V203RB and CH32V208 have the same menu over their 192 KiB: 128 KiB + 64 KiB (factory), 144 KiB + 48 KiB or
160 KiB + 32 KiB of flash and RAM, set by the same USER bits at startup. On the V203 board it applies to RB only; the other
V203 parts keep their own linker script and limits.
- 224 KiB + 96 KiB is not enough for TLS (NetworkClientSecure). Use 192 KiB + 128 KiB.

CH32H415 / H416 / H417 use only the V3F core (V5F does not start). The image is placed in flash and, at reset, copied whole
into the shared SRAM (512 KiB from 0x20100000) and run there. Code, data and stack together must fit in these 512 KiB, so
upload.maximum_size and maximum_data_size are both 512 KiB. The clock is HSI×16 at 400 MHz (V5F stays stopped), and V3F and
HCLK (F_CPU) run at 100 MHz.

**Watch the supply of the high-speed pins (VIO18).** PA13–PA15, PB0–PB1, PB10–PB14, PC0–PC3, PC6–PC12, PD0–PD7, PD9–PD15,
PE0–PE1, PE7–PE15, PF0–PF5 and PF11–PF14 run from VIO18, made by the chip's internal LDO.

- The voltage at startup is set by the strap on the XO pin; on the evaluation board it is 1.2 V (1.36 V measured). So a
  High on these pins is not 3.3 V.
- The absolute maximum input rating is VIO18 + 0.3 V. None of them is 5 V tolerant. Connecting a 3.3 V signal while it is
  at 1.2 V exceeds the rating.
- To change it, use the board menu's **VIO18 Supply** (default Hardware default) or `CH32RV.setVio18Millivolts()`
  (1200 / 1800 / 2500 / 3300). The menu's value is set before `setup()`, but until then it stays at the strap voltage.
- Do not raise it on a board that has 1.8 V parts on VIO18.
- To measure 0–3.3 V on the HSADC inputs (PC0–PC3), set VIO18 to 3.3 V (in the datasheet, the supply of the pins used by
  the HSADC = VREFP).

| Board | What it supports |
|---|---|
| UIAPduino Pro Micro CH32V003 V1.4 | HID bootloader upload. UART / GPIO / ADC / I2C / SPI use the Generic CH32V003 implementation |
| WeAct CH32V003F4U6 CoreBoard | HID bootloader upload (rv003usb). Everything else uses the Generic CH32V003 implementation |
| WeAct CH32V006F8U6 CoreBoard | HID bootloader upload (rv003usb, the image with the LED on PC4). Everything else uses the Generic CH32V006 implementation |
| WeAct Logic Analyzer V2 | CH32H417WEU6. Keeps WeAct's IAP (24 KB at 0x08000000) and links into the slot chosen with App Start (default slot 2, 0x0809E000). Pin names D0–D15, `PIN_BUTTON` (KEY, PE1), `PIN_RGB_LED` (WS2812, PC2), `PIN_LEVEL_DAC` (PA5). Written through WeAct's IAP (through the IAP's port or the running sketch's port; a 1200 bps auto-reset enters the IAP (1a86:fe17)). Everything else uses the Generic CH32H417 implementation |

For support per peripheral, see the [peripheral support table (by family)](peripheral-support.md).

CH32V407 / V467 RET6, VET6 and WEU6 can also be split two ways with the same menu. It is set by bit 6 of the USER option
byte (RAM_CODE_MOD, RM p.587); the default is the factory 512 KB + 200 KB.

- 512 KB + 200 KB (factory)
- 576 KB + 136 KB

The rewrite works the same way as on V30x. KEU6 (480 KB) does not have this split.
