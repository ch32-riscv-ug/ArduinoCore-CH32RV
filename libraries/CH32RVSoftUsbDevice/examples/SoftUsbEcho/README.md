# SoftUsbEcho

[日本語](README.ja.md)

What a host sends over SerialSoftUSB comes back. For the UIAPduino Pro Micro CH32V003 V1.4 (CPU Clock 48 MHz).

1. Upload the sketch (the board's usual route: its HID bootloader, or a debug probe on SWIO). The factory bootloader is
   entered by plugging the USB in with RESET held. With the bootloader updated to softreboot (the example
   [UIAPduinoProMicroBootloader](../../../CH32RV/examples/08.Boards/UIAPduinoProMicro/UIAPduinoProMicroBootloader/README.md)), the next
   sketch goes in through the `ch32rv-hid://` port below with no RESET while this one runs.
2. The board appears on the USB as `1209:0001` "CH32V003F4U6" (manufacturer ch32-riscv-ug), a HID with no driver to install. The names and ids change with a `CH32RVSoftUsbDeviceConfig` given to `SoftUsbDevice.begin(config)`.
3. The IDE lists the port `ch32rv-hid://<USB position>`, "HID serial": open the Serial Monitor on it and type. From a
   terminal: `ch32rv monitor --source hid`. The convention is [HID Serial](../../../../docs/reference/hid-serial.md). If it does not
   open on Linux, install ch32rv's udev rules again (`ch32rv doctor --emit-udev | sudo tee /etc/udev/rules.d/60-ch32rv.rules`,
   then `sudo udevadm control --reload-rules && sudo udevadm trigger`, and replug).

An example that shows on an OLED: [SoftUsbOledMonitor](../SoftUsbOledMonitor/README.md).
