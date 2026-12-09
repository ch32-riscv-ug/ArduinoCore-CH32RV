# USB bootloaders

[日本語](README.ja.md)

CH32V003 and CH32V006 have no USB peripheral. The bootloaders here sit in the BOOT area and speak a USB HID in
software, so a sketch uploads from a PC over the USB cable alone. The bundled ch32rv writes through any of them (the
IDE's `ch32rv-hid://` port). They differ in **when they stay in the bootloader**, and so in **whether an upload needs a
button**.

## Which one

| Board | Board to select | Image | Entering by hand |
|---|---|---|---|
| UIAPduino Pro Micro CH32V003 V1.4 | UIAPduino Pro Micro CH32V003 V1.4 | `uiapduino-softreboot.bin` (it ships with `uiapduino-factory-v1.41.bin`) | plug the USB in with RESET held, let go at once |
| WeAct CH32V006F8U6 CoreBoard | WeAct CH32V006F8U6 CoreBoard | `rv003usb-v006-led-pc4-7f78d7b5.bin` | plug the USB in with KEY held (with PD7 a GPIO: Option bytes below) |
| WeAct CH32V003F4U6 CoreBoard | WeAct CH32V003F4U6 CoreBoard | `rv003usb-v003-7f78d7b5.bin` | upload within about 5 s of plugging the USB in |
| Another board with rv003usb's wiring | its chip's Generic board | the chip's `rv003usb-v003-…` / `rv003usb-v006-…` | as the WeAct boards above |

rv003usb's wiring is D+ PD3, D- PD4 and D-'s 1.5 kohm pull-up from PD5 (the software USB's default pins). The UIAPduino
has a fixed pull-up on D-, and its images are for that wiring. An image for other wiring leaves the board with no USB
upload.

## How the images differ

| Image | Chip | What | USB id | Stays | Upload with no button | At power-on |
|---|---|---|---|---|---|---|
| `uiapduino/uiapduino-softreboot.bin` | V003 | UIAP's factory V1.41 with an entry on the application's request (built by this core) | 1209:b803 | after a RESET-pin reset, on the application's request | yes | the sketch at once |
| `uiapduino/uiapduino-factory-v1.41.bin` | V003 | the UIAPduino's factory one | 1209:b803 | after a RESET-pin reset only | no | the sketch at once |
| `uiapduino/uiapduino-uiap-anyreset-v1.41.bin` | V003 | UIAP's modified one (no check of the reset's kind) | 1209:b803 | after any reset, as long as a host has it enumerated | yes | plugged into a PC, the sketch does not start |
| `rv003usb/rv003usb-v003-7f78d7b5.bin` | V003 | rv003usb's own, as it is | 1209:b003 | about 5 s after any reset (until done once a host starts writing) | yes | the sketch about 5 s late |
| `rv003usb/rv003usb-v006-7f78d7b5.bin` | V006 | rv003usb's own, as it is (its LED on PC0) | 1209:b003 | at a reset with PD7 held low, on the application's request (until written once a host talks to it) | yes | the sketch at once |
| `rv003usb/rv003usb-v006-led-pc4-7f78d7b5.bin` | V006 | the same with the LED on PC4 | 1209:b003 | as above | yes | the sketch at once |

**An upload with no button** works while a sketch runs SerialSoftUSB or declares the DFU runtime
([CH32RVSoftUsbDevice](../libraries/CH32RVSoftUsbDevice/README.md), "Entering the bootloader"):

1. In the IDE, pick the sketch's `ch32rv-hid://<USB position>` port and press Upload.
2. ch32rv asks the sketch for its bootloader (DFU_DETACH to its DFU runtime if it has one, else SerialSoftUSB's frame
   CMD `B`).
3. The sketch leaves the request for the bootloader (0xB007B007 at 0x20000780, RCC_RSTSCKR's flags cleared) and resets
   into the BOOT area.
4. A bootloader that stays on that request shows up at the same USB position; ch32rv writes to it and starts the sketch.

The UIAPduino's factory image does not stay at step 3: the sketch just starts again and ch32rv asks for RESET. While a
sketch with neither (a keyboard alone and the like) runs, every image is entered by hand ("Entering by hand" above).

## Option bytes

- **START_MODE** (V003, V006): shipped starting in the BOOT area (`start-mode=boot`), which every image takes. With
  `start-mode=user` a bootloader runs only on the application's request, never at a reset, a power-on or a button. The
  boards' `<board>Bootloader` examples (and SoftUsbBootloader) set it back to `start-mode=boot` once the BOOT area is
  right.
- **V006's PD7** (RST_MODE): NRST as shipped, so the WeAct board's KEY is a reset button. Then KEY does not enter the
  bootloader and only the upload with no button works. Upload a sketch built with Tools > Reset Pin: GPIO once (this
  example or any other) and PD7 is a GPIO, so KEY enters it from then on.
- **The UIAPduino's PD7** (RST_MODE): the RESET button. The UIAPduino's images stay only after a pin reset, so a sketch
  built with Tools > Reset Pin: GPIO leaves RESET unable to enter them. To undo it, upload a sketch built with Reset
  Pin: Reset pin (NRST) through the upload with no button (a sketch running the software USB, with the softreboot
  image) or a debug probe.

## Putting one in, swapping it

| How | When | Steps |
|---|---|---|
| Upload the board's example over USB | an image is in already | the board folder's `<board>Bootloader` under 08.Boards ([UIAPduinoProMicroBootloader](../libraries/CH32RV/examples/08.Boards/UIAPduinoProMicro/UIAPduinoProMicroBootloader/README.md), [WeActCH32V003F4U6Bootloader](../libraries/CH32RV/examples/08.Boards/WeActCH32V003F4U6/WeActCH32V003F4U6Bootloader/README.md), [WeActCH32V006F8U6Bootloader](../libraries/CH32RV/examples/08.Boards/WeActCH32V006F8U6/WeActCH32V006F8U6Bootloader/README.md)); the sketch rewrites the BOOT area from the chip and keeps the one it replaces. A board with other wiring: the library's example [SoftUsbBootloader](../libraries/CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.md), naming the image with `IMAGE` |
| Upload the same example with a debug probe | the first time, or a broken BOOT area | wire a WCH-LinkE or an OEP probe to SWIO (PD1), GND and 3.3 V, pick it in Tools > Programmer, upload |
| `ch32rv flash <image> --format bin --at <BOOT area>` | from the command line | the BOOT area: V003 0x1FFFF000 (1920 B), V006 0x1FFF0000 (3328 B) |

The images work with the shipped option bytes above.

## The directories

- [uiapduino/](uiapduino/README.md): where the UIAPduino's three images come from, and how softreboot is built.
- [rv003usb/](rv003usb/README.md): where rv003usb's three images come from, and how they are built.
