# SoftUsbBootloader

[日本語](README.ja.md)

Rewrite a software-USB board's HID bootloader (its BOOT area) from the chip itself. On a board with a USB bootloader
in place it swaps it from the board alone, with no debug probe; the first time, upload this sketch with a debug probe.
It writes the images of [bootloaders/uiapduino](../../../../bootloaders/uiapduino/README.md) and
[bootloaders/rv003usb](../../../../bootloaders/rv003usb/README.md); a build carries its chip's only. The UIAPduino and the WeAct CH32V003F4U6 / CH32V006F8U6 CoreBoards have the same sketch with their image chosen in their folders under CH32RV's 08.Boards examples (`<board>Bootloader`). How the images differ and which to choose: [USB bootloaders](../../../../bootloaders/README.md).

| `IMAGE` | Chip | What |
|---|---|---|
| `image_uiapduino_softreboot` | CH32V003 | this core's (UIAP's V1.41 with an entry on the application's request): stays after a RESET-pin reset and when the application asks (CMD `B` or DFU_DETACH) |
| `image_uiapduino_factory` | CH32V003 | UIAP's factory V1.41: stays only after a RESET-pin reset |
| `image_uiapduino_anyreset` | CH32V003 | UIAP's modified V1.41: stays a while after any reset |
| `image_rv003usb_v003` | CH32V003 | rv003usb's own (1209:b003), D-'s pull-up from PD5: about 5 s after any reset |
| `image_rv003usb_v006` | CH32V006 | rv003usb's own (1209:b003): at a reset with PD7 held low, and when the application asks; LED on PC0 |
| `image_rv003usb_v006_led_pc4` | CH32V006 | the same, LED on PC4 (the WeAct CH32V006F8U6 CoreBoard's LED1) |
| `IMAGE_BACKUP` | | the one this sketch kept the first time it ran |

The UIAPduino's three are for its wiring (D-'s pull-up fixed), rv003usb's for D-'s pull-up driven from PD5
(CH32RVSoftUsbDevice's default pins). The default `IMAGE`:

| Board | Default `IMAGE` |
|---|---|
| UIAPduino Pro Micro CH32V003 V1.4 | `image_uiapduino_softreboot` |
| Generic CH32V003, WeAct CH32V003F4U6 CoreBoard | `image_rv003usb_v003` |
| Generic CH32V006 | `image_rv003usb_v006` |
| WeAct CH32V006F8U6 CoreBoard | `image_rv003usb_v006_led_pc4` |

On a board with other wiring, define the
`IMAGE` for its wiring and pass its USB pins with `setPins()` in `setup()`: a bootloader for other wiring leaves the
board with no USB upload.

**For the IDE to upload to a UIAPduino by itself (no RESET), update its bootloader to softreboot (the UIAPduino's
default: upload the sketch as it is).** The factory one (`image_uiapduino_factory`) stays only after a RESET-pin reset,
so every upload needs RESET held while plugging in. With softreboot and rv003usb's, a sketch running the software USB
([SoftUsbEcho](../SoftUsbEcho/README.md) and the like) takes the next upload on its `ch32rv-hid://` port without RESET.

## What you need

The board and a USB cable. With a bootloader in place, choose the board's USB port (the HID bootloader, or a running
sketch's `ch32rv-hid://`). The first time, wire a debug probe (WCH-LinkE, an OEP probe) to SWIO (PD1), GND and 3.3 V
and choose it in Tools > Programmer.

## Operation and expected result

1. To write another than the default, enable `#define IMAGE` in the sketch and choose. Upload as usual.
2. At start it does nothing if the BOOT area already holds the chosen one. Otherwise it keeps the current one at the
   end of flash (`CH32RV_FLASH_STORE`, outside the uploaded image; only when nothing is kept yet), writes the chosen
   one and reads it back, in about a second.
3. The LED (on a board with `LED_BUILTIN`): a few short blinks, then off - the chosen one is in place; fast blinking -
   not written or failed, the reason on `SerialSoftUSB`.
4. On `SerialSoftUSB` (the IDE's `ch32rv-hid://` port, `ch32rv monitor --source hid`), every 2 s: `chosen image`, the
   chosen image's CRC-32; `BOOT area before` / `after`, the BOOT area's before writing and read back after, each
   named when it is a known image. `after` equal to the chosen one: swapped.

To go back to the kept one, choose `IMAGE_BACKUP` and upload again. Uploading other sketches leaves the kept copy
alone (the image and a page with a mark and its CRC: taken for a copy only when both match); a full-chip erase (a
debug probe's Erase All) removes it.

## Notes

- Once the BOOT area holds the chosen image, it sets START_MODE to `start-mode=boot`, as shipped (rewriting the option
  bytes and resetting once when it differs): with `start-mode=user` the bootloader runs only when the application asks,
  never at a reset or with a button. The rest of the option bytes it leaves alone. CH32V006's PD7 is NRST as
  shipped: for a button on PD7 to enter the bootloader, upload a sketch built with Tools > Reset Pin set to GPIO.
- Power lost while it writes leaves the BOOT area broken and no USB upload: upload this sketch again with a debug probe
  (or write an image directly with `ch32rv flash`).
- The BOOT area is erased and written an erase unit at a time (64 bytes on CH32V003, 256 on CH32V006) by the core's
  `ch32rv_flash_write_unit()`. Writing the BOOT area follows
  [ch32_user_bootloader_flasher](https://github.com/monte-monte/ch32_user_bootloader_flasher) (MIT).
- `images.h` is made from the bootloaders' images by `tools/generate/softusb_bootloader_images.py` (do not edit it).
