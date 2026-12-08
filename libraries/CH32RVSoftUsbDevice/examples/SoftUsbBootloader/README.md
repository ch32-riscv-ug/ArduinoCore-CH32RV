# SoftUsbBootloader

[日本語](README.ja.md)

Swap a software-USB board's HID bootloader (its BOOT area) from the board alone, with no debug probe. It writes the
images of [bootloaders/uiapduino](../../../../bootloaders/uiapduino/README.md) and
[bootloaders/rv003usb](../../../../bootloaders/rv003usb/README.md); a build carries its chip's only.

| `IMAGE` | Chip | What |
|---|---|---|
| `image_uiapduino_softreboot` | CH32V003 | this core's (UIAP's V1.41 with an entry on the application's request): stays after a RESET-pin reset and when the application asks (`SerialSoftUSB`'s CMD `B`) |
| `image_uiapduino_factory` | CH32V003 | UIAP's factory V1.41: stays only after a RESET-pin reset |
| `image_uiapduino_anyreset` | CH32V003 | UIAP's modified V1.41: stays a while after any reset |
| `image_rv003usb_v003` | CH32V003 | rv003usb's own (1209:b003), D-'s pull-up from PD5: about 5 s after any reset |
| `image_rv003usb_v006` | CH32V006 | rv003usb's own (1209:b003): at a reset with PD7 held low, and when the application asks; LED on PC0 |
| `image_rv003usb_v006_led_pc4` | CH32V006 | the same, LED on PC4 |
| `IMAGE_BACKUP` | | the one this sketch kept the first time it ran |

The UIAPduino's three are for its wiring (D-'s pull-up fixed), rv003usb's for D-'s pull-up driven from PD5. The
default is the board's (what Tools > Burn Bootloader writes):

| Board | Default `IMAGE` |
|---|---|
| UIAPduino Pro Micro CH32V003 V1.4 | `image_uiapduino_softreboot` |
| WeAct CH32V003F4U6 CoreBoard | `image_rv003usb_v003` |
| WeAct CH32V006F8U6 CoreBoard | `image_rv003usb_v006_led_pc4` |

On another board the build stops: its wiring is not known here. Define the `IMAGE` that matches its wiring in the
sketch (and its USB pins with `setPins()` in `setup()`).

**For the IDE to upload to a UIAPduino by itself (no RESET), update its bootloader to softreboot (the UIAPduino's
default: upload the sketch as it is).** The factory one (`image_uiapduino_factory`) stays only after a RESET-pin reset,
so every upload needs RESET held while plugging in. With softreboot and rv003usb's, a sketch running `SerialSoftUSB`
([SoftUsbEcho](../SoftUsbEcho/README.md) and the like) takes the next upload on its `ch32rv-hid://` port without RESET.

## What you need

The board and a USB cable. Choose the board from the table and its USB port (the HID bootloader, or a running
sketch's HID serial).

## Operation and expected result

1. To write another than the default, enable `#define IMAGE` in the sketch and choose. Upload as usual.
2. At start it does nothing if the BOOT area already holds the chosen one. Otherwise it keeps the current one at the
   end of flash (`CH32RV_FLASH_STORE`, outside the uploaded image; only when nothing is kept yet), writes the chosen
   one and reads it back, in about a second.
3. The LED (`LED_BUILTIN`): a few short blinks, then off - the chosen one is in place; fast blinking - not written or
   failed, the reason on `SerialSoftUSB`.
4. On `SerialSoftUSB` (the IDE's HID serial port, `ch32rv monitor --source hid`), every 2 s: `chosen image`, the
   chosen image's CRC-32; `BOOT area before` / `after`, the BOOT area's before writing and read back after, each
   named when it is a known image. `after` equal to the chosen one: swapped.

To go back to the kept one, choose `IMAGE_BACKUP` and upload again. Uploading other sketches leaves the kept copy
alone (the image and a page with a mark and its CRC: taken for a copy only when both match); a full-chip erase (a
debug probe's Erase All) removes it.

## Notes

- The option bytes must start the chip in the BOOT area (`start-mode=boot`); the CH32V006 images also need PD7 a GPIO
  (`reset-pin=off`). If not, the sketch does not write and says why (it does not change the option bytes: a debug
  probe's Tools > Burn Bootloader sets them).
- Power lost while it writes leaves the BOOT area broken and no USB upload: write a bootloader with a debug probe
  (`ch32rv flash`, or the IDE's Tools > Burn Bootloader).
- It writes as [ch32_user_bootloader_flasher](https://github.com/monte-monte/ch32_user_bootloader_flasher) (MIT) does:
  FLASH's BOOT_MODEKEYR unlocks the BOOT area, erased and written by the chip's page (64 bytes on CH32V003, 256 on
  CH32V006).
- `images.h` is made from the bootloaders' images by `tools/generate/softusb_bootloader_images.py` (do not edit it).

日本語: [README.ja.md](README.ja.md)
