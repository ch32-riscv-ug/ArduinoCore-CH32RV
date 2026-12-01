# SoftUsbEcho

What a host sends over SerialSoftUSB comes back. For the UIAPduino Pro Micro CH32V003 V1.4 (CPU Clock 48 MHz).

1. Upload the sketch (the board's usual route: its HID bootloader, or a debug probe on SWIO).
2. The board appears on the USB as `1209:0001` "SerialSoftUSB", a HID with no driver to install.
3. A host polls it as the library's README describes; the bundled ch32rv's monitor is to read it (in progress).
