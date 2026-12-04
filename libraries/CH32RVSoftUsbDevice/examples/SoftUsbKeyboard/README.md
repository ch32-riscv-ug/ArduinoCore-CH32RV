# SoftUsbKeyboard

A keyboard over USB done in software. Pin 5 (PC3) to GND types `Hello from CH32V003!` and a newline; the board's LED
(pin 2, PC0) shows the PC's Caps Lock. For the UIAPduino Pro Micro CH32V003 V1.4 (CPU Clock 48 MHz).

1. Upload the sketch (the board's usual way: its HID bootloader, or a debug probe on SWIO). This sketch does not run
   SerialSoftUSB, so the next upload enters the bootloader with RESET held while the USB is plugged in.
2. The board shows up as a boot keyboard, `1209:0001`. No driver is needed.
3. Put the cursor where text can go, then touch pin 5 to GND. The characters typed follow the PC's keyboard layout;
   on a PC with the Japanese layout, enable `keyboard.setLayout(CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP);`.
4. Caps Lock on the PC lights the LED.

To have the serial port beside it, add `#include <SerialSoftUSB.h>` and call `SerialSoftUSB.begin()` (uploads without
RESET and `ch32rv monitor --source hid` then work). A device carries two functions, the serial included
([the library's README](../../README.md)).

日本語: [README.ja.md](README.ja.md)
