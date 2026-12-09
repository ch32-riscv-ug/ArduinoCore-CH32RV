# WeActCH32V006F8U6Basic

[日本語](README.ja.md)

The smallest start for the WeAct CH32V006F8U6 CoreBoard: blink the LED (PC4) and print one line a second on the board's
USB-C software USB (`SerialSoftUSB`). With the bootloader in, one USB cable uploads it and shows the output.

## Hardware and connections

A WeAct CH32V006F8U6 CoreBoard and a USB-C cable. Select the board WeAct CH32V006F8U6 CoreBoard.

Uploading over USB needs rv003usb's bootloader (`rv003usb-v006-led-pc4-7f78d7b5.bin`) in the BOOT area. To put it in the first time, wire a
debug probe (WCH-LinkE, an OEP probe) to SWIO (PD1), GND and 3.3 V, pick the probe's port (`wchlink://…`, `oep://…`) and
upload the example [WeActCH32V006F8U6Bootloader](../WeActCH32V006F8U6Bootloader/README.md). Then upload this sketch over USB.
For KEY to enter the bootloader, upload a sketch built with Tools > Reset Pin: GPIO once (PD7 becomes a GPIO).

## Uploading

- While this sketch (or any sketch running the software USB) runs, the port list shows `ch32rv-hid://<USB position>`.
  Pick it and press Upload: no button.
- **After a sketch that does not drive the USB:** plug the USB in while holding KEY to enter the bootloader (it stays until written).

How the bootloaders differ: [USB bootloaders](../../../../../../bootloaders/README.md).

## Steps and expected results

The LED flashes twice, briefly, then pauses, once a second. Open the serial monitor on the `ch32rv-hid://` port:
`hello from WeAct CH32V006F8U6 0`, `1`, ... arrive once a second.

## The board's pins

| Function | Pin | Note |
|---|---|---|
| LED1 | PC4 | High lights it |
| KEY | PD7 | Pulls to GND. Uploaded with Tools > Reset Pin: GPIO, it is a button the sketch and the bootloader read (NRST as shipped: a reset button) |
| USB data | D+ PD3, D- PD4 | To the USB-C through 33 ohm. `SerialSoftUSB`'s default pins |
| D-'s pull-up | PD5 | 1.5 kohm. `SerialSoftUSB` drives it high to attach |
| Debug | PD1 | SWIO, for a WCH-LinkE or an OEP probe |

## Related

- [The sketch](WeActCH32V006F8U6Basic.ino)
- [WeActCH32V006F8U6Bootloader](../WeActCH32V006F8U6Bootloader/README.md)
- [CH32RVSoftUsbDevice](../../../../../CH32RVSoftUsbDevice/README.md)
- [Basic examples: setup and list](../../../README.md)
