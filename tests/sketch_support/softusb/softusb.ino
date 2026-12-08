// softusb case: SerialSoftUSB's echo on the UIAPduino; the host (test_softusb.py) checks what comes back.
#include <SerialSoftUSB.h>

void setup()
{
#ifndef PIN_USB_DP
    /* The bench builds the boards as their generic series: their USB lines. D-'s pull-up from PD5 is the WeAct
     * CH32V00x CoreBoards' (rv003usb's wiring); the UIAPduino's is fixed and leaves PD5 alone (it only goes high). */
    SerialSoftUSB.setPins(PD3, PD4, PD5);
#endif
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
    while (SerialSoftUSB.available()) {
        SerialSoftUSB.write((uint8_t)SerialSoftUSB.read());
    }
}
