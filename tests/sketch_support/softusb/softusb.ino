// softusb case: SerialSoftUSB's echo on the UIAPduino; the host (test_softusb.py) checks what comes back.
#include <SerialSoftUSB.h>

void setup()
{
    SerialSoftUSB.begin();
}

void loop()
{
    while (SerialSoftUSB.available()) {
        SerialSoftUSB.write((uint8_t)SerialSoftUSB.read());
    }
}
