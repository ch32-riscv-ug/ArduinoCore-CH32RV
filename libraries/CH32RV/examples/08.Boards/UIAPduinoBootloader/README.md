# UIAPduinoBootloader

[日本語](README.ja.md)

Swaps the UIAPduino Pro Micro's USB bootloader (the BOOT area, 0x1FFFF000, 1920 bytes) from the board alone, without
a debug probe. It writes one of the four in [bootloaders/uiapduino](../../../../../bootloaders/uiapduino/README.md):

| `IMAGE` | What |
|---|---|
| `image_softreboot` (default) | This core's: stays after a RESET-pin reset and when the application asks (SerialSoftUSB's CMD `B`) |
| `image_factory` | UIAP's factory V1.41: stays after a RESET-pin reset only |
| `image_anyreset` | UIAP's modified V1.41: stays a while after any reset |
| `image_rv003usb` | rv003usb's bootloader unchanged (1209:b003): stays about 5 s after any reset (power-on too) |
| `IMAGE_BACKUP` | The one this sketch kept the first time it ran |

**For the IDE to upload automatically (with no RESET), update the bootloader to `image_softreboot`** (the sketch's
default: upload it as it is). The factory one (`image_factory`) stays only after a reset on the RESET pin, so every upload needs the USB plugged in with
RESET held. With softreboot, a sketch that drives SerialSoftUSB ([SoftUsbEcho](../../../../SerialSoftUSB/examples/SoftUsbEcho/README.md)
and the like) is uploaded to through its `ch32rv-hid://` "HID serial" port with no RESET. While a sketch that does not
drive the USB runs (the blink of [UIAPduinoProMicro](../UIAPduinoProMicro/README.md), say), RESET is still needed.

## What you need and wiring

The UIAPduino Pro Micro CH32V003 V1.4 and a USB cable. Board "UIAPduino Pro Micro CH32V003 V1.4", port the board's
USB (its HID bootloader).

## Operation and expected result

1. Choose the bootloader with the sketch's `#define IMAGE` and upload as usual.
2. At start, if the BOOT area already holds it, nothing happens. Otherwise it keeps the one in place at the end of
   flash (`CH32RV_FLASH_STORE`, outside the uploaded image; only when nothing is kept yet), writes the chosen one and
   reads it back, in about a second.
3. The LED (`LED_BUILTIN`: PC0, printed 2) blinks a few times and goes off: the chosen one is in place. Fast blinking that goes on: it
   failed, and SerialSoftUSB says why.
4. On SerialSoftUSB (the IDE's HID serial port, `ch32rv monitor --source hid`), every 2 seconds: `chosen image`, the
   chosen image's CRC-32, and `BOOT area before` / `after`, the CRC-32 of the BOOT area before writing and read back
   after it, each named when it is a known one (softreboot, factory, anyreset, rv003usb, the kept copy). `after` equal
   to the chosen image's means it is in place.

To go back to the kept one, upload again with `IMAGE_BACKUP`. Uploading other sketches leaves the kept copy (the last
1984 bytes of flash: the 1920-byte image and a page with a mark and its CRC, taken for a kept copy only when they
match) alone; erasing the whole flash (a debug probe's Erase All) clears it.

## Things to know

- For the UIAPduino Pro Micro CH32V003 V1.4 only. The images are CH32V003 code for its BOOT area and this board's USB
  pins; a UIAPduino with another chip (V006 and later) has a BOOT area of another size. Any other board stops the build.
- Power lost while it writes (about 0.2 s) leaves a broken BOOT area and no USB uploads. Write a bootloader back with
  a debug probe (`ch32rv flash`, or the IDE's Tools > Burn Bootloader; [bootloaders/uiapduino](../../../../../bootloaders/uiapduino/README.md)).
- Back on the factory one (`image_factory`), the board enters its bootloader only with RESET; the IDE's automatic
  upload (CMD `B`) needs `image_softreboot`.
- It writes the way [ch32_user_bootloader_flasher](https://github.com/monte-monte/ch32_user_bootloader_flasher) (MIT)
  does: FLASH's BOOT_MODEKEYR unlocks the BOOT area, then 64-byte pages are erased and programmed.
- Checked on the bench's UIAPduino (2026-12-02): on a board with softreboot, `image_factory` left the BOOT area equal to the
  factory image and the kept copy equal to softreboot (with its mark and CRC); `IMAGE_BACKUP` put softreboot back, read
  twice equal. The sketch went on through the probe.
- `images.h` is made by `tools/generate/uiapduino_bootloader_images.py` from bootloaders/uiapduino's images (do not
  edit it).
