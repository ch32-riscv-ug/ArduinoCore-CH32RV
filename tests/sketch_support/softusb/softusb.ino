// softusb case: SerialSoftUSB's echo on the UIAPduino; the host (test_softusb.py) checks what comes back.
#include <SerialSoftUSB.h>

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
    while (SerialSoftUSB.available()) {
        SerialSoftUSB.write((uint8_t)SerialSoftUSB.read());
    }
}
