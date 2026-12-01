// softusb case: SerialSoftUSB's echo on the UIAPduino; the host (test_softusb.py) checks what comes back.
#include <SerialSoftUSB.h>

void setup()
{
#ifndef PIN_USB_DP
    SerialSoftUSB.setPins(PD3, PD4);   /* the bench builds the UIAPduino as the generic CH32V003: its USB lines */
#endif
    SerialSoftUSB.begin();
}

void loop()
{
    while (SerialSoftUSB.available()) {
        SerialSoftUSB.write((uint8_t)SerialSoftUSB.read());
    }
}
