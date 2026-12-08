# SoftUsbSerialKeyboard

[日本語](README.ja.md)

Two functions on the software USB: the HID serial (`SerialSoftUSB`) and a keyboard. The serial sends back what it
gets; the KEY button types `Hello from CH32V006!` and a newline; the LED shows the PC's Caps Lock. For the WeAct
CH32V006F8U6 CoreBoard (KEY on PD7, LED on PC4): board Generic CH32V006, Part Number CH32V006F8U6, Reset Pin GPIO (to
read KEY), CPU Clock 48 MHz.

1. A new board needs rv003usb's bootloader first: upload
   [WeActCH32V006F8U6Bootloader](../../../CH32RV/examples/08.Boards/WeActCH32V006F8U6/WeActCH32V006F8U6Bootloader/README.md)
   with a debug probe.
2. With the bootloader in, hold KEY while plugging in the USB: the bootloader stays, and you upload to its
   `ch32rv-hid://` port. A debug probe works too.
3. While this sketch runs, the next one uploads to the same `ch32rv-hid://` port with no button (the IDE asks the
   sketch's SerialSoftUSB to enter the bootloader: CMD `B`).
4. Open the serial monitor on that port and type: it comes back. From a PC directly: `ch32rv monitor --source hid`.
5. Put the cursor where text can go and press KEY. The characters follow the PC's keyboard layout (for the Japanese
   one, `keyboard.setLayout(CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP);`).
