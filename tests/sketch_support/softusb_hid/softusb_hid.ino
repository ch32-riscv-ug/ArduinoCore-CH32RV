// softusb-hid case: SerialSoftUSB and a keyboard (CH32RVSoftUsbDeviceHid.h) on the UIAPduino, a composite of two
// HID interfaces (EP1, EP2). The host (test_softusb_hid.py) asks over the serial; the keyboard sends only then.
#include <SerialSoftUSB.h>
#include <CH32RVSoftUsbDeviceHid.h>

CH32RVSoftUsbDeviceHidKeyboard keyboard;

void setup()
{
#ifndef PIN_USB_DP
    SerialSoftUSB.setPins(PD3, PD4);   /* the bench builds the UIAPduino as the generic CH32V003: its USB lines */
#endif
    SerialSoftUSB.begin();
}

void loop()
{
    const int c = SerialSoftUSB.read();
    if (c == 'k') {                      /* F13 (types nothing), then F14 by its own report, then all released */
        const bool a = keyboard.tapUsage(0x68);
        CH32RVUsbDeviceBootKeyboardReport r;
        r.modifiers = CH32RV_USB_DEVICE_MOD_LEFT_CTRL;
        r.keys[0] = 0x69;
        const bool b = keyboard.sendReport(r) && keyboard.releaseAll();
        SerialSoftUSB.printf("k %d %d\n", a, b);
    } else if (c == 'l') {
        SerialSoftUSB.printf("l %u %u\n", keyboard.ledState().leds, keyboard.protocol());
    }
}
