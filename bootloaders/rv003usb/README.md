# rv003usb bootloaders

[日本語](README.ja.md)

Images of [rv003usb](https://github.com/cnlohr/rv003usb)'s HID bootloader (1209:b003), for boards with rv003usb's wiring
(D+ PD3, D- PD4, D-'s 1.5 kohm pull-up from PD5). They speak the UIAPduino one's protocol (HID report 0xaa). How they
compare, which to use and how to put one in: [USB bootloaders](../README.md).

| Image | Chip (BOOT area) | The example SoftUsbBootloader's `IMAGE` | Where it comes from |
|---|---|---|---|
| `rv003usb-v003-7f78d7b5.bin` | CH32V003 (0x1FFFF000, 1920 B) | `image_rv003usb_v003` | `bootloader/` built with no setting changed (1900 / 1920 B, MD5 51880c68303404761377c8df4e86e561) |
| `rv003usb-v006-7f78d7b5.bin` | CH32V006 (0x1FFF0000, 3328 B) | `image_rv003usb_v006` | `bootloader_v006/` built with no setting changed (2956 / 3324 B, MD5 7723ac57bb331c92619a5bb1e1318031); its LED on PC0 |
| `rv003usb-v006-led-pc4-7f78d7b5.bin` | CH32V006 (0x1FFF0000, 3328 B) | `image_rv003usb_v006_led_pc4` | the above with `src/rv003usb-v006-led-pc4.patch`, its LED on PC4 (2968 / 3324 B, MD5 19c1d0fd00e4c125c2dced47d0e7c214): the WeAct CH32V006F8U6 CoreBoard's LED1, and PC0 is not driven while the bootloader runs on a board that uses it |

## When they stay

- **V003**: about 5 s after any reset (power-on too); once a host starts writing, until it is done.
- **V006**: at a reset with PD7 held low (with PD7 a GPIO), and when the application asks (RCC_RSTSCKR holding the
  software reset's flag alone; CH32RVSoftUsbDevice does that on CMD `B` and DFU_DETACH). Once a host talks to it, until written;
  with no host, the sketch after about 5 s. Its LED is on while it stays. Any other reset starts the sketch at once.

## From the command line

Wire a debug probe (WCH-LinkE, an OEP probe) to SWIO (PD1):

```sh
ch32rv read --range 0x1FFF0000+3328 -o boot-orig.bin                  # keep the one in place first (V003: 0x1FFFF000+1920)
ch32rv flash rv003usb-v006-led-pc4-7f78d7b5.bin --format bin --at 0x1FFF0000
```

## Building

rv003usb 7f78d7b5 (ch32fun a8242046), GCC 14.3 (xPack riscv-none-elf). V003: `make bootloader.bin` in `bootloader/`;
V006: `make bootloader.bin` in `bootloader_v006/` (the PC4 one with `src/rv003usb-v006-led-pc4.patch` on it first).

## License

rv003usb is MIT licensed (`LICENSE.rv003usb`).
