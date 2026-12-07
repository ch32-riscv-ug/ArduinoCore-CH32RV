# rv003usb bootloaders

[日本語](README.ja.md)

Images of [rv003usb](https://github.com/cnlohr/rv003usb)'s HID bootloader (1209:b003), for boards wired as rv003usb's
default: D+ on PD3, D- on PD4, D-'s 1.5 kohm pull-up driven from PD5. The writing protocol is the UIAPduino's (the
scratchpad in HID report 0xaa): `ch32rv boot hid flash` and the IDE's `ch32rv-hid://` ports write through them.

| Image | Chip | Board | Stays |
|---|---|---|---|
| `rv003usb-v003-7f78d7b5.bin` | CH32V003 (BOOT area 0x1FFFF000, 1920 B) | WeAct CH32V003F4U6 CoreBoard | about 5 s after any reset (power-on too); once a host starts writing, until it is done |
| `rv003usb-v006-weact-7f78d7b5.bin` | CH32V006 (BOOT area 0x1FFF0000, 3328 B) | WeAct CH32V006F8U6 CoreBoard | at a reset with PD7 (KEY) held, and when the application asks; otherwise the application at once |

- **V003**: rv003usb's `bootloader/` built with its settings unchanged (1900 of 1920 B, MD5
  51880c68303404761377c8df4e86e561). Every power-on starts the sketch about 5 s late.
- **V006 (WeAct)**: rv003usb's `bootloader_v006/` with the bootloader's LED on PC4 (the WeAct board's LED1)
  (`src/rv003usb-v006-weact.patch`; 2968 of 3324 B, MD5 19c1d0fd00e4c125c2dced47d0e7c214). The LED is on while it
  stays; with no host writing about 5 s after it entered, it starts the application.
- **When the application asks**: the application clears the reset flags (RCC_RSTSCKR.RMVF) and resets into the BOOT
  area (FLASH_STATR.BOOT_MODE). The V006 image stays when RSTSCKR holds the software reset's flag alone.
  CH32RVSoftUsbDevice (`SerialSoftUSB`) does this when the host sends its CMD frame `B`, so the IDE uploads to a running
  sketch without a reset.

## Option bytes

Starting in the BOOT area (`start-mode=boot`) is needed. The V006 board also needs PD7 a GPIO (`reset-pin=off`: KEY is
off NRST, and the bootloader and sketches read it as a button). Tools > Burn Bootloader sets them, then writes the
image.

## Writing it

Connect a debug probe (a WCH-LinkE, an OEP probe) to SWIO (PD1), GND and 3.3 V. In the IDE: choose the board, Tools >
Programmer > WCH-Link, Tools > Burn Bootloader. On the command line:

```sh
ch32rv read --range 0x1FFF0000+3328 -o boot-orig.bin                  # keep the BOOT area first (V003: 0x1FFFF000+1920)
ch32rv target option set start-mode=boot reset-pin=off --yes          # the V003 board: start-mode=boot only
ch32rv flash rv003usb-v006-weact-7f78d7b5.bin --format bin --at 0x1FFF0000
```

## Current limits

- The bundled ch32rv's `boot hid flash` does not write the flash through this V006 bootloader (it reports the image
  written while the flash stays erased). Until it does, write the V006 board's sketches with a debug probe (Tools >
  Programmer > WCH-Link, Upload Using Programmer). Entering the bootloader, enumerating, and CMD `B` from the
  application work.
- A V003 image that stays as the V006 one does (PD7 held, or the application's request) fits 1920 B only without the
  power-on wait (it stays until written once entered), and on the V003 board at hand it went back to the application
  right after entering: it is not here.

## Building

rv003usb 7f78d7b5 (ch32fun a8242046), GCC 14.3 (xPack riscv-none-elf). V003: `make bootloader.bin` in `bootloader/`;
V006: `src/rv003usb-v006-weact.patch` on `bootloader_v006/`, then `make bootloader.bin`. rv003usb is MIT licensed
(`LICENSE.rv003usb`).
