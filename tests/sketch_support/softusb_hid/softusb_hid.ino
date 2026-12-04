// softusb-hid / softusb-mouse / softusb-gamepad cases: SerialSoftUSB and one HID class (CH32RVSoftUsbDeviceHid.h) on
// the UIAPduino, a composite of two HID interfaces (EP1, EP2): the keyboard, or the mouse (SOFTUSB_MOUSE), or the
// gamepad (SOFTUSB_GAMEPAD). The host (test_softusb_hid.py) asks over the serial; the class sends only then.
#include <SerialSoftUSB.h>
#include <CH32RVSoftUsbDeviceHid.h>

#if defined(SOFTUSB_MOUSE)
CH32RVSoftUsbDeviceHidMouse mouse;
CH32RVSoftUsbDeviceHidClass &hid = mouse;
#elif defined(SOFTUSB_GAMEPAD)
CH32RVSoftUsbDeviceHidGamepad gamepad;
CH32RVSoftUsbDeviceHidClass &hid = gamepad;
#else
CH32RVSoftUsbDeviceHidKeyboard keyboard;
CH32RVSoftUsbDeviceHidClass &hid = keyboard;
#endif

void setup()
{
#ifndef PIN_USB_DP
    SerialSoftUSB.setPins(PD3, PD4);   /* the bench builds the UIAPduino as the generic CH32V003: its USB lines */
#endif
    CH32RVSoftUsbDeviceConfig config;
    config.product = "softusb-test";     /* what the host finds it by */
    config.serialNumber = "0001";
    SoftUsbDevice.begin(config);
}

void loop()
{
    const int c = SerialSoftUSB.read();
    if (c == 'r') {                      /* the class's reports (each of them waits for the one before) */
#if defined(SOFTUSB_MOUSE)
        const bool a = mouse.move(5, -3, 1);
        const bool b = mouse.click(CH32RV_USB_DEVICE_MOUSE_RIGHT);
#elif defined(SOFTUSB_GAMEPAD)
        const bool a = gamepad.send(1, -2, 3, -4, 5, -6, CH32RV_USB_DEVICE_GAMEPAD_HAT_LEFT, 0x811);
        const bool b = gamepad.releaseAll();
#else
        const bool a = keyboard.tapUsage(0x68);   /* F13 (types nothing), then Ctrl+F14 by its own report */
        CH32RVUsbDeviceBootKeyboardReport r;
        r.modifiers = CH32RV_USB_DEVICE_MOD_LEFT_CTRL;
        r.keys[0] = 0x69;
        const bool b = keyboard.sendReport(r) && keyboard.releaseAll();
#endif
        SerialSoftUSB.printf("r %d %d\n", a, b);
    } else if (c == 'l') {
#if !defined(SOFTUSB_MOUSE) && !defined(SOFTUSB_GAMEPAD)
        const unsigned leds = keyboard.ledState().leds;
#else
        const unsigned leds = 0;
#endif
        SerialSoftUSB.printf("l %u %u\n", leds, hid.protocol());
    }
}
