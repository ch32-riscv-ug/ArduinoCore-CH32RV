# WeActCH32V006F8U6Bootloader

[日本語](README.ja.md)

Puts the USB bootloader into the WeAct CH32V006F8U6 CoreBoard's BOOT area, or swaps it, from the chip itself. It writes rv003usb's V006 one with its LED on PC4, the board's LED1 (`bootloaders/rv003usb/rv003usb-v006-led-pc4-7f78d7b5.bin`).
It stays on the request of a sketch running the software USB, and at a reset with PD7 held low (KEY, on a board whose PD7 a sketch built with Tools > Reset Pin: GPIO made a GPIO).

## Hardware and connections

The WeAct CH32V006F8U6 CoreBoard and a USB cable. Select the board WeAct CH32V006F8U6 CoreBoard. Upload it over USB to a board with a USB bootloader in. The first time, or with a broken BOOT area, wire a debug probe (WCH-LinkE, an OEP probe) to SWIO (PD1), GND and 3.3 V, pick the probe's port (`wchlink://…`, `oep://…`) and upload this sketch ([USB bootloaders](../../../../../../bootloaders/README.md)).

## Steps and expected results

1. Upload it. At start it does nothing if the BOOT area already holds this image. Otherwise it keeps the current one at
   the end of flash (outside the uploaded image; only when nothing is kept yet), writes this image and reads it back,
   in about a second.
2. The LED: a few short blinks, then off - swapped; fast blinking - not written or failed, the reason on `SerialSoftUSB`
   (the IDE's `ch32rv-hid://` port), with the CRC-32 of this image and of the BOOT area before and after, every 2 s.
3. Then upload your own sketch.

To write another image, change `#define IMAGE` in the sketch. For this board: `image_rv003usb_v006` (its LED on PC0, as rv003usb builds it). `IMAGE_BACKUP` puts
back the one kept first.

## Notes

- Power lost while it writes leaves the BOOT area broken and no USB upload: upload this sketch again with a debug probe.
- Once the BOOT area holds the chosen image, it sets START_MODE to `start-mode=boot`, as shipped (rewriting the option bytes and resetting once when it differs); the rest of the option bytes it leaves alone. How the images differ, and the option bytes: [USB bootloaders](../../../../../../bootloaders/README.md).
- It works as the library's example [SoftUsbBootloader](../../../../../CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.md);
  `images.h` is made by `tools/generate/softusb_bootloader_images.py` (do not edit it).

## Related

- [The sketch](WeActCH32V006F8U6Bootloader.ino)
- [Basic examples: setup and list](../../../README.md)
