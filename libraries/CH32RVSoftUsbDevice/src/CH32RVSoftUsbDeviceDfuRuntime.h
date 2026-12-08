/* CH32RVSoftUsbDevice's DFU runtime interface: declared, a host's DFU_DETACH restarts the board into its USB bootloader,
 * whatever the sketch's other functions are (a keyboard alone too). Not declared, none of its code is linked. */
#pragma once

#include "CH32RVSoftUsbDevice.h"

#ifdef CH32RV_SOFTUSB_SUPPORTED
/* One interface with no endpoint, named CH32RV_USB_DFU_RUNTIME_NAME, numbered in the order it is declared (declare
 * it after the others: they keep their numbers). With it the device is USB 2.01 and its Microsoft OS 2.0 descriptors
 * bind WinUSB to this interface on Windows (CH32RV_USB_DFU_RUNTIME_GUID), as CH32RVUsbDevice's DFU runtime. */
class CH32RVSoftUsbDeviceDfuRuntime : public CH32RVSoftUsbDeviceFunction {
public:
    CH32RVSoftUsbDeviceDfuRuntime();
};
#endif
