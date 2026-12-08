/* CH32RVSoftUsbDevice's DFU runtime interface (CH32RVSoftUsbDeviceDfuRuntime.h). */
#include "CH32RVSoftUsbDeviceDfuRuntime.h"
#include "internal/softusb_config.h"

#ifdef CH32RV_SOFTUSB_SUPPORTED
#include "internal/softusb_internal.h"

namespace {

#define CH32RV_SU_DFU_STRING 4
#define CH32RV_SU_MSOS_CODE 0x02                  /* the vendor request's bRequest: CH32RVUsbDevice's */
#define CH32RV_SU_MSOS_LEN 184
#define CH32RV_SU_MSOS_HEAD 60                    /* the set's bytes kept as they are; the rest is made from ASCII */
const uint8_t bos[33] = {5, 0x0f, 33, 0, 1,
                         28, 0x10, 5, 0, 0xdf, 0x60, 0xdd, 0xd8, 0x89, 0x45, 0xc7, 0x4c, 0x9c, 0xd2, 0x65, 0x9d, 0x9e,
                         0x64, 0x8a, 0x9f, 0, 0, 3, 6, CH32RV_SU_MSOS_LEN, 0, CH32RV_SU_MSOS_CODE, 0};
/* SET_HEADER (Windows 8.1), the configuration's subset, the function's (its first interface, byte 22: this
 * interface), its revision (2: Windows reads the set again when it changes), its compatible ID and the head of its
 * registry property (REG_MULTI_SZ, a 42-byte name). The rest is msos_tail widened to UTF-16LE: the name, the data's
 * length (80: 'P' widened) and CH32RV_USB_DFU_RUNTIME_GUID with two NULs. */
const uint8_t msos[CH32RV_SU_MSOS_HEAD] = {10, 0, 0, 0, 0, 0, 3, 6, CH32RV_SU_MSOS_LEN, 0,
                                           8, 0, 1, 0, 0, 0, CH32RV_SU_MSOS_LEN - 10, 0,
                                           8, 0, 2, 0, 0, 0, CH32RV_SU_MSOS_LEN - 18, 0,
                                           6, 0, 8, 0, 2, 0,
                                           20, 0, 3, 0, 'W', 'I', 'N', 'U', 'S', 'B', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                           132, 0, 4, 0, 7, 0, 42, 0};
const char msos_tail[] = "DeviceInterfaceGUIDs\0P" CH32RV_USB_DFU_RUNTIME_GUID "\0";
static_assert(sizeof msos_tail * 2 == CH32RV_SU_MSOS_LEN - CH32RV_SU_MSOS_HEAD, "the set's tail");
/* Its name's string descriptor, widened at compile time. */
struct NameString {
    uint8_t b[2 + 2 * (sizeof CH32RV_USB_DFU_RUNTIME_NAME - 1)];
    constexpr NameString() : b{}
    {
        b[0] = sizeof b;
        b[1] = 3;
        for (unsigned i = 0; i + 1 < sizeof CH32RV_USB_DFU_RUNTIME_NAME; i++) {
            b[2 + 2 * i] = (uint8_t)CH32RV_USB_DFU_RUNTIME_NAME[i];
        }
    }
};
constexpr NameString name_string;
/* Runtime mode: WILL_DETACH (the device leaves by itself), detach timeout 1000 ms, DFU 1.1; no download claimed -
 * what comes next is the board's HID bootloader. */
const uint8_t dfu_desc[18] = {9, 4, 0, 0, 0, 0xfe, 1, 1, CH32RV_SU_DFU_STRING,
                              9, 0x21, 0x08, 0xe8, 0x03, 64, 0, 0x10, 0x01};

CH32RVSoftUsbDeviceFunction *self_;

/* Byte k of the Microsoft OS 2.0 set (streamed: its tail widened as it goes). */
uint8_t reply_byte(uint16_t k)
{
    if (k < CH32RV_SU_MSOS_HEAD) {
        return k == 22 ? self_->interfaceNumber() : msos[k];
    }
    k = (uint16_t)(k - CH32RV_SU_MSOS_HEAD);
    return k & 1u ? 0 : (uint8_t)msos_tail[k >> 1];
}

void dfu_pack(CH32RVSoftUsbDeviceFunction &, uint32_t *w, uint8_t pid, uint16_t off, uint8_t n)
{
    uint8_t b[8];
    for (uint8_t i = 0; i < n; i++) {
        b[i] = reply_byte((uint16_t)(off + i));
    }
    ch32rv_softusb::pack(w, pid, b, n, true);
}

/* The device's requests the device leaves to it: its name's string, the BOS, the Microsoft OS 2.0 set. */
bool device_request(const uint8_t *s)
{
    const uint16_t value = (uint16_t)(s[2] | (s[3] << 8)), wlen = (uint16_t)(s[6] | (s[7] << 8));
    if (s[0] == 0x80 && s[1] == 6) {
        if (value == (0x0300 | CH32RV_SU_DFU_STRING)) {
            SoftUsbDevice.reply(name_string.b, sizeof name_string.b, wlen);
            return true;
        }
        if (value == 0x0f00) {
            SoftUsbDevice.reply(bos, sizeof bos, wlen);
            return true;
        }
    } else if (s[0] == 0xc0 && s[1] == CH32RV_SU_MSOS_CODE && s[4] == 7) {
        SoftUsbDevice.replyStream(*self_, CH32RV_SU_MSOS_LEN, wlen);
        return true;
    }
    return false;
}

bool dfu_setup(CH32RVSoftUsbDeviceFunction &, const uint8_t *s)
{
    static const uint8_t status[6] = {0, 0, 0, 0, 0, 0};   /* OK, appIDLE */
    const uint16_t wlen = (uint16_t)(s[6] | (s[7] << 8));
    if (s[0] == 0x21 && s[1] == 0) {               /* DFU_DETACH: leave once its status stage is acknowledged */
        SoftUsbDevice.rebootToBootloaderAfterThisRequest();
        SoftUsbDevice.statusIn();
        return true;
    }
    if (s[0] == 0xa1 && (s[1] == 3 || s[1] == 5)) {   /* GETSTATUS, GETSTATE */
        SoftUsbDevice.reply(s[1] == 3 ? status : status + 4, s[1] == 3 ? 6 : 1, wlen);
        return true;
    }
    return false;
}

const CH32RVSoftUsbFunctionType dfu_type = {dfu_desc, sizeof dfu_desc, 0, nullptr, 0, dfu_setup, nullptr, dfu_pack,
                                            nullptr};

}  // namespace

CH32RVSoftUsbDeviceDfuRuntime::CH32RVSoftUsbDeviceDfuRuntime() : CH32RVSoftUsbDeviceFunction(dfu_type)
{
    self_ = this;
    ch32rv_softusb::device_request = ::device_request;
}
#endif
