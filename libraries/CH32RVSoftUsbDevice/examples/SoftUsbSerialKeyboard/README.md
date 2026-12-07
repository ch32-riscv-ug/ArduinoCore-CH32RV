# SoftUsbSerialKeyboard

Two functions on the software USB: the HID serial (`SerialSoftUSB`) and a keyboard. The serial sends back what it
gets; the KEY button types `Hello from CH32V006!` and a newline; the LED shows the PC's Caps Lock. For the WeAct
CH32V006F8U6 CoreBoard (CPU Clock 48 MHz).

1. A new board needs the bootloader first. Connect a debug probe (a WCH-LinkE ...) to SWIO (PD1), GND and 3.3 V,
   choose Tools > Programmer > WCH-Link and run Tools > Burn Bootloader. It sets the option bytes (start in the BOOT
   area, PD7 a GPIO) and writes rv003usb's bootloader ([bootloaders/rv003usb](../../../../bootloaders/rv003usb/README.md)).
2. For the first sketch, hold KEY while plugging in the USB (or while resetting the board): the bootloader stays, and
   you upload to its `ch32rv-hid://` port. A debug probe works too.
3. While this sketch runs, the next one uploads to the same `ch32rv-hid://` port without a reset (the IDE asks the
   serial to enter the bootloader).
4. Open the serial monitor on that port and type: it comes back. From a PC directly: `ch32rv monitor --source hid`.
5. Put the cursor where text can go and press KEY. The characters follow the PC's keyboard layout (for the Japanese
   one, `keyboard.setLayout(CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP);`).

For now the bundled ch32rv cannot write the flash through this V006 bootloader ([bootloaders/rv003usb](../../../../bootloaders/rv003usb/README.md),
"Current limits"): upload the sketch with a debug probe (Tools > Programmer > WCH-Link, Upload Using Programmer). The
serial, the keyboard and entering the bootloader by CMD `B` work.

日本語: [README.ja.md](README.ja.md)
