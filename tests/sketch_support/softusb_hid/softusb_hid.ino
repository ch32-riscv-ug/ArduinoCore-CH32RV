// softusb-hid / -mouse / -gamepad / -consumer / -system / -custom cases: SerialSoftUSB and one HID class
// (CH32RVSoftUsbDeviceHid.h) on the UIAPduino, a composite of two HID interfaces (EP1, EP2): the keyboard, or the class
// its build flag names (SOFTUSB_MOUSE ...). The host (test_softusb_hid.py) asks over the serial; the class sends only
// then, and only what does nothing on a PC (F13, a reserved consumer usage, Wake Host). The DFU runtime declared last
// (interface 2) keeps its descriptors under test; the echo sketch (softusb) has none, so its upload goes by CMD 'B'.
#include <SerialSoftUSB.h>
#include <CH32RVSoftUsbDeviceHid.h>
#include <CH32RVSoftUsbDeviceDfuRuntime.h>

#if defined(SOFTUSB_MOUSE)
CH32RVSoftUsbDeviceHidMouse mouse;
CH32RVSoftUsbDeviceHidClass &hid = mouse;
#elif defined(SOFTUSB_GAMEPAD)
CH32RVSoftUsbDeviceHidGamepad gamepad;
CH32RVSoftUsbDeviceHidClass &hid = gamepad;
#elif defined(SOFTUSB_CONSUMER)
CH32RVSoftUsbDeviceHidConsumerControl consumer;
CH32RVSoftUsbDeviceHidClass &hid = consumer;
#elif defined(SOFTUSB_SYSTEM)
CH32RVSoftUsbDeviceHidSystemControl system_control;
CH32RVSoftUsbDeviceHidClass &hid = system_control;
#elif defined(SOFTUSB_CUSTOM)
static const uint8_t custom_report[] = {          /* vendor page, report ID 7, 4 bytes in (25 bytes: the host tells */
    0x06, 0x00, 0xff, 0x09, 0x01, 0xa1, 0x01, 0x85, 0x07, 0x15, 0x00, 0x26, 0xff, 0x00, 0x35, 0x00,   /* it by that) */
    0x75, 0x08, 0x95, 0x04, 0x09, 0x01, 0x81, 0x02, 0xc0};
CH32RVSoftUsbDeviceHidCustom custom(custom_report, sizeof custom_report);
CH32RVSoftUsbDeviceHidClass &hid = custom;
#else
#define SOFTUSB_KEYBOARD 1
CH32RVSoftUsbDeviceHidKeyboard keyboard;
CH32RVSoftUsbDeviceHidClass &hid = keyboard;
#endif
CH32RVSoftUsbDeviceDfuRuntime dfu;

void setup()
{
    /* The bench builds the boards as their generic series: CH32RVSoftUsbDevice's default pins (rv003usb's wiring,
     * D-'s pull-up from PD5: the WeAct CH32V00x CoreBoards'). The UIAPduino's pull-up is fixed and leaves PD5 alone
     * (it only goes high). */
    CH32RVSoftUsbDeviceConfig config;
    config.product = "softusb-test";     /* what the host finds it by */
#ifdef BENCH_BUILD_ID
    config.serialNumber = BENCH_BUILD_ID;   /* the host tells this DUT from another software-USB board by it */
#else
    config.serialNumber = "0001";
#endif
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
#elif defined(SOFTUSB_CONSUMER)
        const bool a = consumer.click(0x3ff);     /* a reserved usage */
        const bool b = consumer.usage() == 0;
#elif defined(SOFTUSB_SYSTEM)
        const bool a = system_control.click(CH32RV_USB_DEVICE_SYSTEM_CONTROL_WAKE_HOST);
        const bool b = !system_control.sendUsage(0x80);   /* not a system control usage: refused, nothing sent */
#elif defined(SOFTUSB_CUSTOM)
        static const uint8_t data[4] = {1, 2, 3, 4};
        const bool a = custom.sendReport(data, sizeof data, 7);
        const bool b = !custom.sendReport(data, 8, 7);    /* 9 bytes: more than a low-speed packet */
#else
        const bool a = keyboard.tapUsage(0x68);   /* F13 (types nothing), then Ctrl+F14 by its own report */
        CH32RVUsbDeviceBootKeyboardReport r;
        r.modifiers = CH32RV_USB_DEVICE_MOD_LEFT_CTRL;
        r.keys[0] = 0x69;
        const bool b = keyboard.sendReport(r) && keyboard.releaseAll();
#endif
        SerialSoftUSB.printf("r %d %d\n", a, b);
    } else if (c == 'l') {
#if defined(SOFTUSB_KEYBOARD)
        const unsigned leds = keyboard.ledState().leds;
#else
        const unsigned leds = 0;
#endif
        SerialSoftUSB.printf("l %u %u\n", leds, hid.protocol());
    }
}
