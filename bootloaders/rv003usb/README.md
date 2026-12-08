# rv003usb bootloaders

[日本語](README.ja.md)

Images of [rv003usb](https://github.com/cnlohr/rv003usb)'s HID bootloader (1209:b003), for boards wired as rv003usb's
default: D+ on PD3, D- on PD4, D-'s 1.5 kohm pull-up driven from PD5. The writing protocol is the UIAPduino's (the
scratchpad in HID report 0xaa): `ch32rv boot hid flash` and the IDE's `ch32rv-hid://` ports write through them.

| Image | Chip (BOOT area) | What it is | Stays |
|---|---|---|---|
| `rv003usb-v003-7f78d7b5.bin` | CH32V003 (0x1FFFF000, 1920 B) | rv003usb's `bootloader/` as it is | about 5 s after any reset (power-on too); once a host starts writing, until it is done |
| `rv003usb-v006-7f78d7b5.bin` | CH32V006 (0x1FFF0000, 3328 B) | rv003usb's `bootloader_v006/` as it is (the bootloader's LED on PC0) | at a reset with PD7 held low, and when the application asks; otherwise the application at once |
| `rv003usb-v006-led-pc4-7f78d7b5.bin` | CH32V006 (0x1FFF0000, 3328 B) | the one above with the bootloader's LED on PC4 | as above |

- **V003**: built with its settings unchanged (1900 of 1920 B, MD5 51880c68303404761377c8df4e86e561). Every power-on
  starts the sketch about 5 s late.
- **V006**: built with its settings unchanged (2956 of 3324 B, MD5 7723ac57bb331c92619a5bb1e1318031). The bootloader's
  LED is on while it stays; with no host writing about 5 s after it entered, it starts the application. The PC4 one is
  `src/rv003usb-v006-led-pc4.patch` on it (2968 of 3324 B, MD5 19c1d0fd00e4c125c2dced47d0e7c214): on a board with
  something on PC0, PC0 is not driven while the bootloader runs.

Boards and images:

| Board | Image |
|---|---|
| WeAct CH32V003F4U6 CoreBoard | `rv003usb-v003-7f78d7b5.bin` |
| WeAct CH32V006F8U6 CoreBoard | `rv003usb-v006-led-pc4-7f78d7b5.bin` (the board's LED1 is on PC4) |
| Another board with rv003usb's wiring | the chip's `rv003usb-v003-7f78d7b5.bin` / `rv003usb-v006-7f78d7b5.bin` |

- **When the application asks**: the application clears the reset flags (RCC_RSTSCKR.RMVF) and resets into the BOOT
  area (FLASH_STATR.BOOT_MODE). The V006 image stays when RSTSCKR holds the software reset's flag alone.
  CH32RVSoftUsbDevice does this when the host sends DFU_DETACH to its DFU runtime interface (`CH32RV`), so the IDE
  uploads to a sketch running the software USB with no button.

## Option bytes

- **START_MODE**: starting in the BOOT area (`start-mode=boot`), as shipped. With `start-mode=user` the bootloader
  runs only when the application asks, never at a reset or a power-on.
- **V006's PD7 (RST_MODE)**: NRST as shipped. Then no button on PD7 enters the bootloader; only the application's
  request does. For the button too, upload a sketch built with Tools > Reset Pin set to GPIO (`reset-pin=off`).

## Writing it

The example [SoftUsbBootloader](../../libraries/CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.md) rewrites the
BOOT area from the chip itself. Upload it over USB on a board that has a USB bootloader already (an image above or a
UIAPduino one), or with a debug probe (WCH-LinkE, an OEP probe on SWIO (PD1), GND and 3.3 V) the first time or with
a broken BOOT area. From the command line:

```sh
ch32rv read --range 0x1FFF0000+3328 -o boot-orig.bin                  # keep the BOOT area first (V003: 0x1FFFF000+1920)
ch32rv flash rv003usb-v006-led-pc4-7f78d7b5.bin --format bin --at 0x1FFF0000
```

## Building

rv003usb 7f78d7b5 (ch32fun a8242046), GCC 14.3 (xPack riscv-none-elf). V003: `make bootloader.bin` in `bootloader/`;
V006: `make bootloader.bin` in `bootloader_v006/` (the PC4 one with `src/rv003usb-v006-led-pc4.patch` on it first). rv003usb is MIT licensed
(`LICENSE.rv003usb`).
