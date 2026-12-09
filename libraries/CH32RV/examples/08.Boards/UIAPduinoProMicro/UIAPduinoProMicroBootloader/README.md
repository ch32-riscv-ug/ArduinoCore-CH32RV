# UIAPduinoProMicroBootloader

[日本語](README.ja.md)

Puts the USB bootloader into the UIAPduino Pro Micro CH32V003 V1.4's BOOT area, or swaps it, from the chip itself. It writes softreboot (`bootloaders/uiapduino/uiapduino-softreboot.bin`).
The factory bootloader stays only after a RESET-pin reset, so every upload needs RESET. With softreboot in its place, the IDE uploads to a sketch running the software USB with no RESET.

## Hardware and connections

The UIAPduino Pro Micro CH32V003 V1.4 and a USB cable. Select the board UIAPduino Pro Micro CH32V003 V1.4. It ships with a bootloader: upload as usual (plug the USB in with RESET held). Uploading through a debug probe (its port) works too, also with a broken BOOT area.

## Steps and expected results

1. Upload it. At start it does nothing if the BOOT area already holds this image. Otherwise it keeps the current one at
   the end of flash (outside the uploaded image; only when nothing is kept yet), writes this image and reads it back,
   in about a second.
2. The LED: a few short blinks, then off - swapped; fast blinking - not written or failed, the reason on `SerialSoftUSB`
   (the IDE's `ch32rv-hid://` port), with the CRC-32 of this image and of the BOOT area before and after, every 2 s.
3. Then upload your own sketch.

To write another image, change `#define IMAGE` in the sketch. For this board: `image_uiapduino_factory` (the factory one), `image_uiapduino_anyreset` (UIAP's modified one). `IMAGE_BACKUP` puts
back the one kept first.

## Notes

- Power lost while it writes leaves the BOOT area broken and no USB upload: upload this sketch again with a debug probe.
- Once the BOOT area holds the chosen image, it sets START_MODE to `start-mode=boot`, as shipped (rewriting the option bytes and resetting once when it differs); the rest of the option bytes it leaves alone. How the images differ, and the option bytes: [USB bootloaders](../../../../../../bootloaders/README.md).
- It works as the library's example [SoftUsbBootloader](../../../../../CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.md);
  `images.h` is made by `tools/generate/softusb_bootloader_images.py` (do not edit it).

## Related

- [The sketch](UIAPduinoProMicroBootloader.ino)
- [Basic examples: setup and list](../../../README.md)
