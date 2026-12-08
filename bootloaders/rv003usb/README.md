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

The image each board burns (Tools > Burn Bootloader):

| Board | Image |
|---|---|
| WeAct CH32V003F4U6 CoreBoard | `rv003usb-v003-7f78d7b5.bin` |
| WeAct CH32V006F8U6 CoreBoard | `rv003usb-v006-led-pc4-7f78d7b5.bin` (the board's LED1 is on PC4) |

- **When the application asks**: the application clears the reset flags (RCC_RSTSCKR.RMVF) and resets into the BOOT
  area (FLASH_STATR.BOOT_MODE). The V006 image stays when RSTSCKR holds the software reset's flag alone.
  CH32RVSoftUsbDevice (`SerialSoftUSB`) does this when the host sends its CMD frame `B`, so the IDE uploads to a running
  sketch without a reset.

## Option bytes

Starting in the BOOT area (`start-mode=boot`) is needed. The V006 images also need PD7 a GPIO (`reset-pin=off`: PD7 is
off NRST, and the bootloader and sketches read it; the WeAct board's KEY button). Tools > Burn Bootloader sets them, then writes the
image.

## Writing it

A board that already has a USB bootloader (one of these, or the UIAPduino's) swaps it from the board alone with the
[SoftUsbBootloader](../../libraries/CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.md) example. The first time,
or with a broken BOOT area, connect a debug probe (a WCH-LinkE, an OEP probe) to SWIO (PD1), GND and 3.3 V. In the IDE: choose the board, Tools >
Programmer > WCH-Link, Tools > Burn Bootloader. On the command line:

```sh
ch32rv read --range 0x1FFF0000+3328 -o boot-orig.bin                  # keep the BOOT area first (V003: 0x1FFFF000+1920)
ch32rv target option set start-mode=boot reset-pin=off --yes          # the V003 board: start-mode=boot only
ch32rv flash rv003usb-v006-led-pc4-7f78d7b5.bin --format bin --at 0x1FFF0000
```

## Building

rv003usb 7f78d7b5 (ch32fun a8242046), GCC 14.3 (xPack riscv-none-elf). V003: `make bootloader.bin` in `bootloader/`;
V006: `make bootloader.bin` in `bootloader_v006/` (the PC4 one with `src/rv003usb-v006-led-pc4.patch` on it first). rv003usb is MIT licensed
(`LICENSE.rv003usb`).
