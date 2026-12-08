# WeActCH32V00xCoreBoard

[日本語](README.ja.md)

The smallest start for the WeAct CH32V00x CoreBoard (the CH32V006F8U6 / CH32V003F4U6 boards): blink the LED (PC4) and
print one line a second on the board's USB-C software USB (`SerialSoftUSB`). With the bootloader in, one USB cable
uploads it and shows the output.

## Hardware and connections

A WeAct CH32V00x CoreBoard and a USB-C cable. Select the generic board:

| The board's chip | Board | Part Number |
|---|---|---|
| CH32V006F8U6 | Generic CH32V006 | CH32V006F8U6 |
| CH32V003F4U6 | Generic CH32V003 | CH32V003F4U6 |

Uploading over USB needs rv003usb's bootloader in the BOOT area. To put it in the first time, wire a debug probe
(WCH-LinkE, an OEP probe) to SWIO (PD1), GND and 3.3 V.

## Putting the bootloader in (once)

1. Open the example [SoftUsbBootloader](../../../../CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.md); on the
   CH32V006F8U6 board set `#define IMAGE image_rv003usb_v006_led_pc4` (the bootloader's LED is the board's LED1). The
   CH32V003F4U6 board keeps the default image.
2. Pick the probe in Tools > Programmer and upload with it. The sketch writes the bootloader into the BOOT area and
   the LED blinks a few times, then goes off.
3. Then upload this sketch, with the probe or over USB (below).

## Uploading

- While this sketch (or any sketch running the software USB, such as `SerialSoftUSB`) runs, the port list shows
  `ch32rv-hid://<USB position>`. Pick it and press Upload: no button. ch32rv asks the sketch's DFU runtime to go into
  the bootloader and writes to the bootloader that shows up at the same position.
- **After a sketch that does not drive the USB:** on the CH32V006F8U6 board, with Reset Pin set to GPIO, plug the USB
  in while holding KEY to enter the bootloader. The CH32V003F4U6 board's bootloader stays for about 5 s after a reset:
  upload in that time.

## Steps and expected results

The LED flashes twice, briefly, then pauses, once a second. Open the serial monitor on the `ch32rv-hid://` port:
`hello from WeAct CH32V00x 0`, `1`, ... arrive once a second.

## The board's pins

| Function | Pin | Note |
|---|---|---|
| LED1 | PC4 | High lights it |
| KEY | PD7 | Pulls to GND. PD7 is NRST as shipped, so KEY is a reset button; with Tools > Reset Pin set to GPIO it is a button the sketch and the bootloader read |
| USB data | D+ PD3, D- PD4 | To the USB-C through 33 ohm. `SerialSoftUSB`'s default pins |
| D-'s pull-up | PD5 | 1.5 kohm. `SerialSoftUSB` drives it high to attach |
| Debug | PD1 | SWIO, for a WCH-LinkE or an OEP probe |

## Related

- [The sketch](WeActCH32V00xCoreBoard.ino)
- [CH32RVSoftUsbDevice](../../../../CH32RVSoftUsbDevice/README.md)
- [USB bootloaders](../../../../../bootloaders/README.md) (how the images differ, putting one in)
- [Basic examples: setup and list](../../README.md)
