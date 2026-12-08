/* CH32RVSoftUsbDevice: the control transfers, the standard requests and the descriptors (CH32RVSoftUsbDevice.h).
 * The bus side - receiving, the handshakes and replies, the HSI trim from the keep-alives - is
 * CH32RVSoftUsbDevice_v003.S; the interfaces' own parts are their files (SerialSoftUSB.cpp). */
#include "CH32RVSoftUsbDevice.h"
#include "internal/softusb_config.h"

#ifdef CH32RV_SOFTUSB_SUPPORTED

#include <ch32rv_priority.h>
#include "internal/ch32rv_gpio.h"
#include "internal/softusb_internal.h"

using namespace ch32rv_softusb;

extern "C" {
void ch32rv_exti_configure(pin_size_t pin, PinStatus mode);   /* the core (wiring_interrupts.c) */
SuState ch32rv_su_st;
TxPacket ch32rv_su_c_in[CH32RV_SOFTUSB_IN_SLOTS];   /* EP0's IN slots, in a row (the handler takes slot n at 20 n) */
/* The handshakes never change: SYNC, PID and the word's end mark (Packer's form), then the 0 word. In flash: the
 * transmitter reads their first word before the cells and the 0 at a word's end, both within the cells' slack. */
#define CH32RV_SU_HANDSHAKE(pid) {{0x80u | ((uint32_t)(pid) << 8) | (1u << 16), 0u}}
extern const TxShort ch32rv_su_c_ack, ch32rv_su_c_nak, ch32rv_su_c_stall;   /* external: the assembly takes them */
__attribute__((used)) const TxShort ch32rv_su_c_ack = CH32RV_SU_HANDSHAKE(0xD2);
__attribute__((used)) const TxShort ch32rv_su_c_nak = CH32RV_SU_HANDSHAKE(0x5A);
__attribute__((used)) const TxShort ch32rv_su_c_stall = CH32RV_SU_HANDSHAKE(0x1E);
void ch32rv_su_decide(void);
void ch32rv_su_bus_reset(void)
{
    ch32rv_su_st.addr = 0;
    ch32rv_su_st.expect = 0;
    ch32rv_su_st.in_rdy = 0;
    ch32rv_su_st.in_cur = 0;
    ch32rv_su_st.stall0 = 0;
    ch32rv_su_st.sent_ep = 0;
    ch32rv_su_st.ep_in[0] = nullptr;
    ch32rv_su_st.ep_in[1] = nullptr;
    ch32rv_su_st.ep_tog = 0;
    ch32rv_su_st.naddr = 0;
    ch32rv_su_st.resets++;
}
}

namespace ch32rv_softusb {

const uint16_t crc_tab[256] = {
    0x0000, 0xc0c1, 0xc181, 0x0140, 0xc301, 0x03c0, 0x0280, 0xc241, 0xc601, 0x06c0, 0x0780, 0xc741,
    0x0500, 0xc5c1, 0xc481, 0x0440, 0xcc01, 0x0cc0, 0x0d80, 0xcd41, 0x0f00, 0xcfc1, 0xce81, 0x0e40,
    0x0a00, 0xcac1, 0xcb81, 0x0b40, 0xc901, 0x09c0, 0x0880, 0xc841, 0xd801, 0x18c0, 0x1980, 0xd941,
    0x1b00, 0xdbc1, 0xda81, 0x1a40, 0x1e00, 0xdec1, 0xdf81, 0x1f40, 0xdd01, 0x1dc0, 0x1c80, 0xdc41,
    0x1400, 0xd4c1, 0xd581, 0x1540, 0xd701, 0x17c0, 0x1680, 0xd641, 0xd201, 0x12c0, 0x1380, 0xd341,
    0x1100, 0xd1c1, 0xd081, 0x1040, 0xf001, 0x30c0, 0x3180, 0xf141, 0x3300, 0xf3c1, 0xf281, 0x3240,
    0x3600, 0xf6c1, 0xf781, 0x3740, 0xf501, 0x35c0, 0x3480, 0xf441, 0x3c00, 0xfcc1, 0xfd81, 0x3d40,
    0xff01, 0x3fc0, 0x3e80, 0xfe41, 0xfa01, 0x3ac0, 0x3b80, 0xfb41, 0x3900, 0xf9c1, 0xf881, 0x3840,
    0x2800, 0xe8c1, 0xe981, 0x2940, 0xeb01, 0x2bc0, 0x2a80, 0xea41, 0xee01, 0x2ec0, 0x2f80, 0xef41,
    0x2d00, 0xedc1, 0xec81, 0x2c40, 0xe401, 0x24c0, 0x2580, 0xe541, 0x2700, 0xe7c1, 0xe681, 0x2640,
    0x2200, 0xe2c1, 0xe381, 0x2340, 0xe101, 0x21c0, 0x2080, 0xe041, 0xa001, 0x60c0, 0x6180, 0xa141,
    0x6300, 0xa3c1, 0xa281, 0x6240, 0x6600, 0xa6c1, 0xa781, 0x6740, 0xa501, 0x65c0, 0x6480, 0xa441,
    0x6c00, 0xacc1, 0xad81, 0x6d40, 0xaf01, 0x6fc0, 0x6e80, 0xae41, 0xaa01, 0x6ac0, 0x6b80, 0xab41,
    0x6900, 0xa9c1, 0xa881, 0x6840, 0x7800, 0xb8c1, 0xb981, 0x7940, 0xbb01, 0x7bc0, 0x7a80, 0xba41,
    0xbe01, 0x7ec0, 0x7f80, 0xbf41, 0x7d00, 0xbdc1, 0xbc81, 0x7c40, 0xb401, 0x74c0, 0x7580, 0xb541,
    0x7700, 0xb7c1, 0xb681, 0x7640, 0x7200, 0xb2c1, 0xb381, 0x7340, 0xb101, 0x71c0, 0x7080, 0xb041,
    0x5000, 0x90c1, 0x9181, 0x5140, 0x9301, 0x53c0, 0x5280, 0x9241, 0x9601, 0x56c0, 0x5780, 0x9741,
    0x5500, 0x95c1, 0x9481, 0x5440, 0x9c01, 0x5cc0, 0x5d80, 0x9d41, 0x5f00, 0x9fc1, 0x9e81, 0x5e40,
    0x5a00, 0x9ac1, 0x9b81, 0x5b40, 0x9901, 0x59c0, 0x5880, 0x9841, 0x8801, 0x48c0, 0x4980, 0x8941,
    0x4b00, 0x8bc1, 0x8a81, 0x4a40, 0x4e00, 0x8ec1, 0x8f81, 0x4f40, 0x8d01, 0x4dc0, 0x4c80, 0x8c41,
    0x4400, 0x84c1, 0x8581, 0x4540, 0x8701, 0x47c0, 0x4680, 0x8641, 0x8201, 0x42c0, 0x4380, 0x8341,
    0x4100, 0x81c1, 0x8081, 0x4040,
};

__attribute__((noinline)) uint16_t crc16(const uint8_t *p, int n)
{
    uint16_t crc = 0xffff;
    while (n--) {
        crc = crc_byte(crc, *p++);
    }
    return (uint16_t)~crc;
}

/* ch32rv_su_tx's words: 3 bytes each from the SYNC, LSB first, a 1 above the last bit, then a 0 word. The NRZI and
 * the bit stuffing are done as the cells go out. */
struct Packer {
    uint32_t *w, v;
    uint32_t k = 2;
    Packer(uint32_t *words, uint8_t pid) : w(words), v(0x80u | ((uint32_t)pid << 8)) {}   /* SYNC: KJKJKJKK */
    inline void put(uint8_t b)
    {
        v |= (uint32_t)b << (8 * k);
        if (++k == 3) {
            *w++ = v | (1u << 24);
            v = 0;
            k = 0;
        }
    }
    inline void end()
    {
        if (k) {
            *w++ = v | (1u << (8 * k));
        }
        *w = 0;
    }
};

__attribute__((noinline)) void pack(uint32_t *w, uint8_t pid, const uint8_t *d, int n, bool data)
{
    Packer pk(w, pid);
    uint16_t crc = 0xffff;
    for (int i = 0; i < n; i++) {
        crc = crc_byte(crc, d[i]);
        pk.put(d[i]);
    }
    if (data) {
        crc = (uint16_t)~crc;
        pk.put((uint8_t)crc);
        pk.put((uint8_t)(crc >> 8));
    }
    pk.end();
}

int unstuff(const uint32_t *w, int nbits, uint8_t *out, int max)
{
    int n = nbits >> 3;
    if (n > max) {
        n = max;
    }
    for (int i = 0; i < n; i++) {
        out[i] = (uint8_t)(w[i >> 2] >> ((i & 3) * 8));
    }
    return n;
}

}  // namespace ch32rv_softusb

namespace {

/* x * 5 by a shift and an add: RV32EC has no multiply, and the compiler folds a plain (x << 2) + x back into a call
 * to __mulsi3 (about 100 cycles) - the barrier keeps the shift. */
inline uint32_t times5(uint32_t x)
{
    uint32_t y = x << 2;
    __asm__("" : "+r"(y));
    return y + x;
}
uint32_t *slot_words(uint8_t i) { return (uint32_t *)((uint8_t *)ch32rv_su_c_in + (times5(i) << 2)); }   /* (no multiply) */

/* ---- descriptors ---- */
/* In flash; the config's ids (bytes 8 to 13) and its serial number's string index (16) are put in as the chunk that
 * holds them is made, and the strings are made from its ASCII a byte at a time (UTF-16LE). */
const uint8_t dev_desc[18] = {18, 1, 0x10, 0x01, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 1, 2, 0, 1};
const uint8_t str0[] = {4, 3, 0x09, 0x04};

uint8_t boot_request;

/* ---- the DFU runtime (CH32RVSoftUsbDeviceConfig::dfuRuntime) ---- */
/* Its interface number, 0xff: none. With it the device is USB 2.01, for the BOS that points Windows at the
 * Microsoft OS 2.0 set (WinUSB on the DFU interface with CH32RV_USB_DFU_RUNTIME_GUID, as CH32RVUsbDevice's). */
uint8_t dfu_itf = 0xff;
#define CH32RV_SU_DFU_STRING 4
#define CH32RV_SU_MSOS_CODE 0x02                  /* the vendor request's bRequest: CH32RVUsbDevice's */
#define CH32RV_SU_MSOS_LEN 184
#define CH32RV_SU_MSOS_HEAD 60                    /* the set's bytes kept as they are; the rest is made from ASCII */
const uint8_t bos[33] = {5, 0x0f, 33, 0, 1,
                         28, 0x10, 5, 0, 0xdf, 0x60, 0xdd, 0xd8, 0x89, 0x45, 0xc7, 0x4c, 0x9c, 0xd2, 0x65, 0x9d, 0x9e,
                         0x64, 0x8a, 0x9f, 0, 0, 3, 6, CH32RV_SU_MSOS_LEN, 0, CH32RV_SU_MSOS_CODE, 0};
/* SET_HEADER (Windows 8.1), the configuration's subset, the function's (its first interface, byte 22: dfu_itf), its
 * revision (2: Windows reads the set again when it changes), its compatible ID and the head of its registry property
 * (REG_MULTI_SZ, a 42-byte name). The rest is msos_tail widened to UTF-16LE: the name, the data's length (80: 'P'
 * widened) and CH32RV_USB_DFU_RUNTIME_GUID with two NULs. */
const uint8_t msos[CH32RV_SU_MSOS_HEAD] = {10, 0, 0, 0, 0, 0, 3, 6, CH32RV_SU_MSOS_LEN, 0,
                                           8, 0, 1, 0, 0, 0, CH32RV_SU_MSOS_LEN - 10, 0,
                                           8, 0, 2, 0, 0, 0, CH32RV_SU_MSOS_LEN - 18, 0,
                                           6, 0, 8, 0, 2, 0,
                                           20, 0, 3, 0, 'W', 'I', 'N', 'U', 'S', 'B', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                           132, 0, 4, 0, 7, 0, 42, 0};
const char msos_tail[] = "DeviceInterfaceGUIDs\0P" CH32RV_USB_DFU_RUNTIME_GUID "\0";
static_assert(sizeof msos_tail * 2 == CH32RV_SU_MSOS_LEN - CH32RV_SU_MSOS_HEAD, "the set's tail");
/* Runtime mode: WILL_DETACH (the device leaves by itself), detach timeout 1000 ms, DFU 1.1; no download claimed -
 * what comes next is the board's HID bootloader. */
const uint8_t dfu_desc[18] = {9, 4, 0, 0, 0, 0xfe, 1, 1, CH32RV_SU_DFU_STRING,
                              9, 0x21, 0x08, 0xe8, 0x03, 64, 0, 0x10, 0x01};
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
const CH32RVSoftUsbFunctionType dfu_type = {dfu_desc, sizeof dfu_desc, 0, nullptr, 0, dfu_setup, nullptr, nullptr,
                                            nullptr};
class CH32RVSoftUsbDeviceDfuRuntime : public CH32RVSoftUsbDeviceFunction {
public:
    CH32RVSoftUsbDeviceDfuRuntime() : CH32RVSoftUsbDeviceFunction(dfu_type) {}
};

/* A software reset into the BOOT area, the reset flags cleared first and 0xB007B007 left at 0x20000780. The
 * bootloaders that stay on an application's request see one or the other: the UIAPduino's softreboot one
 * (bootloaders/uiapduino) the word, rv003usb's with SOFT_REBOOT_TO_BOOTLOADER (bootloaders/rv003usb: the WeAct
 * boards') RSTSCKR holding the software reset's flag alone. The UIAPduino's factory one, which stays only on a
 * RESET-pin reset, starts this application again. D- is held low first, so the host sees a detach. */
[[noreturn]] void reboot_to_bootloader()
{
    noInterrupts();
    CH32RV_SU_REG32(0x40010400) &= ~ch32rv_su_st.m_dm;   /* EXTI_INTENR: D-'s line off */
    const uint32_t one = ch32rv_su_st.cfg_in >> 2;      /* 1 in each pin's CFGLR field */
#ifdef CH32RV_SERIES_CH32V003
    const uint32_t out = one << 1;                      /* push-pull, 2 MHz (MODE 10) */
#else
    const uint32_t out = one;                           /* push-pull (V00x: MODE is one bit) */
#endif
    CH32RV_SU_REG32(ch32rv_su_st.port) = (CH32RV_SU_REG32(ch32rv_su_st.port) & ~((one << 4) - one)) | out;
    CH32RV_SU_REG32(ch32rv_su_st.port + 0x10u) = ch32rv_su_st.m_both << 16;   /* both low: the host sees a detach */
    for (volatile uint32_t n = F_CPU / 400u; n; n--) {
    }                                                   /* about 10 ms of SE0 */
    CH32RV_SU_REG32(0x20000780) = 0xB007B007u;          /* the request: above the RAM the bootloader clears */
    CH32RV_SU_REG32(0x40022028) = 0x45670123u;          /* FLASH_BOOT_MODEKEYR */
    CH32RV_SU_REG32(0x40022028) = 0xCDEF89ABu;
    CH32RV_SU_REG32(0x4002200C) = 1u << 14;             /* STATR.BOOT_MODE: start in the BOOT area */
    CH32RV_SU_REG32(0x40021024) |= 1u << 24;            /* RCC_RSTSCKR.RMVF: the reset flags cleared */
    CH32RV_SU_REG32(0xE000ED10) = 1u << 31;             /* PFIC_SCTLR.SYSRESET */
    for (;;) {
    }
}

/* ---- control transfers (the software interrupt, below the USB one) ---- */
/* A reply goes out in 8-byte chunks from two slots: the handler sends the slot at in_cur and moves to the other on
 * the host's ACK; the task fills a slot as soon as it is free, so the host's IN finds the next chunk ready. */
enum : uint8_t { SRC_BYTES, SRC_DEVICE, SRC_CONFIG, SRC_STRING, SRC_STREAM, SRC_MSOS };
const uint8_t *ctl_p;
CH32RVSoftUsbDeviceFunction *ctl_iface;  /* SRC_STREAM: who makes the chunks; also who took the data stage */
uint16_t ctl_left, ctl_off;
uint8_t ctl_src;
bool ctl_zlp_end, ctl_status_only, ctl_more;
uint8_t ctl_toggle, ctl_slot, ctl_acked, pending_addr, configuration, cur_seq;
/* The last class request for data from an interface (a HID GET_REPORT the host polls with): its bits as the handler
 * took them, and its bytes. */
uint32_t get_raw[CH32RV_SOFTUSB_GET_BITS ? 4 : 1];
uint16_t get_bits = 0xffffu;
uint8_t get_setup[CH32RV_SOFTUSB_GET_BITS ? 8 : 1];

}  // namespace

/* What the functions' private parts the device reaches. */
struct CH32RVSoftUsbCore {
    static CH32RVSoftUsbDeviceFunction *first() { return SoftUsbDevice._first; }
    static CH32RVSoftUsbDeviceFunction *next(CH32RVSoftUsbDeviceFunction *i) { return i->_next; }
    static const CH32RVSoftUsbFunctionType &type(CH32RVSoftUsbDeviceFunction *i) { return i->_type; }
    static uint8_t number(CH32RVSoftUsbDeviceFunction *i) { return i->_number; }
    static const CH32RVSoftUsbDeviceConfig &config() { return SoftUsbDevice._config; }

    __attribute__((noinline)) static uint16_t config_length(uint8_t &count)
    {
        uint16_t n = 9;
        count = 0;
        for (CH32RVSoftUsbDeviceFunction *i = first(); i; i = next(i)) {
            n = (uint16_t)(n + type(i).descriptorLength);
            count++;
        }
        return n;
    }
    /* Byte k of the configuration descriptor: its header, then each interface's descriptors with its number. */
    __attribute__((noinline)) static uint8_t config_byte(uint16_t k)
    {
        if (k < 9) {
            static const uint8_t head[9] = {9, 2, 0, 0, 0, 1, 0, 0x80, 0};
            if (k == 8) {
                const uint16_t ma = config().maxPowerMilliamps;
                return (uint8_t)(ma >= 500 ? 250 : ma >> 1);   /* bMaxPower, in 2 mA */
            }
            if (k - 2u < 3u) {
                uint8_t count;
                const uint16_t total = config_length(count);
                return k == 4 ? count : k == 2 ? (uint8_t)total : (uint8_t)(total >> 8);
            }
            return head[k];
        }
        k = (uint16_t)(k - 9u);
        for (CH32RVSoftUsbDeviceFunction *i = first(); i; i = next(i)) {
            const CH32RVSoftUsbFunctionType &t = type(i);
            if (k < t.descriptorLength) {
                if (k == 2) {
                    return number(i);
                }
                if (k == t.endpointOffset && k) {   /* 0: no endpoint */
                    return (uint8_t)(0x81u + number(i));
                }
                if (k - 16u < 2u && t.reportDescriptor) {
                    return (uint8_t)(k == 16 ? t.reportDescriptorLength : t.reportDescriptorLength >> 8);
                }
                return t.descriptor[k];
            }
            k = (uint16_t)(k - t.descriptorLength);
        }
        return 0;
    }
    static CH32RVSoftUsbDeviceFunction *interface(uint8_t n)
    {
        for (CH32RVSoftUsbDeviceFunction *i = first(); i; i = next(i)) {
            if (number(i) == n) {
                return i;
            }
        }
        return nullptr;
    }
};

namespace {

/* The length of a string descriptor from ASCII (at most 126 characters). */
uint8_t string_length(const char *s)
{
    uint8_t n = 0;
    while (n < 126 && s[n]) {
        n++;
    }
    return (uint8_t)(2u + 2u * n);
}

/* Byte k of the descriptor being sent: the device's (with the config's ids, bytes 8 to 13, and its serial number's
 * index, 16), the configuration, or a string from ASCII (ctl_p). */
__attribute__((noinline)) uint8_t desc_byte(uint16_t k)
{
    if (ctl_src == SRC_CONFIG) {
        return CH32RVSoftUsbCore::config_byte(k);
    }
    if (ctl_src == SRC_STRING) {
        if (k < 2) {
            return k ? 3 : string_length((const char *)ctl_p);
        }
        return k & 1u ? 0 : ctl_p[(k - 2u) >> 1];
    }
    if (ctl_src == SRC_MSOS) {
        if (k < CH32RV_SU_MSOS_HEAD) {
            return k == 22 ? dfu_itf : msos[k];
        }
        k = (uint16_t)(k - CH32RV_SU_MSOS_HEAD);
        return k & 1u ? 0 : (uint8_t)msos_tail[k >> 1];
    }
    const CH32RVSoftUsbDeviceConfig &c = CH32RVSoftUsbCore::config();
    if (k == 2 && dfu_itf != 0xff) {
        return 0x01;                               /* bcdUSB 2.01: the BOS */
    }
    if (k == 3 && dfu_itf != 0xff) {
        return 0x02;
    }
    if (k - 8u < 6u) {
        const uint16_t id = k < 10 ? c.vid : k < 12 ? c.pid : c.deviceVersion;
        return (uint8_t)(k & 1u ? id >> 8 : id);
    }
    if (k == 16) {
        return c.serialNumber ? 3 : 0;
    }
    return dev_desc[k];
}


void fill_slots()
{
    while (ctl_more) {
        const uint32_t irq = ch32rv_irq_save();
        const bool stale = ch32rv_su_st.dpend || ch32rv_su_st.seq != cur_seq;
        const bool busy = (ch32rv_su_st.in_rdy >> ctl_slot) & 1u;
        uint32_t *const w = slot_words(ctl_slot);
        ch32rv_irq_restore(irq);
        if (stale || busy) {
            return;
        }
        const uint8_t pid = ctl_toggle ? PID_DATA1 : PID_DATA0;
        uint8_t n = 0;
        if (!ctl_status_only) {
            n = ctl_left > 8 ? 8 : (uint8_t)ctl_left;
            if (ctl_src == SRC_STREAM) {
                CH32RVSoftUsbCore::type(ctl_iface).packReply(*ctl_iface, w, pid, ctl_off, n);
            } else if (ctl_src == SRC_BYTES) {
                pack(w, pid, ctl_p + ctl_off, n, true);
            } else {
                uint8_t b[8];
                for (uint8_t i = 0; i < n; i++) {
                    b[i] = desc_byte((uint16_t)(ctl_off + i));
                }
                pack(w, pid, b, n, true);
            }
            ctl_off = (uint16_t)(ctl_off + n);
            ctl_left = (uint16_t)(ctl_left - n);
            ctl_more = ctl_left || (ctl_zlp_end && n == 8);
        } else {
            pack(w, pid, nullptr, 0, true);
            ctl_more = false;
        }
        ctl_toggle ^= 1u;
        const uint32_t irq2 = ch32rv_irq_save();
        if (!ch32rv_su_st.dpend && ch32rv_su_st.seq == cur_seq) {
            ch32rv_su_st.in_rdy |= (uint8_t)(1u << ctl_slot);
        }
        ch32rv_irq_restore(irq2);
        ctl_slot = (uint8_t)(ctl_slot + 1u >= CH32RV_SOFTUSB_IN_SLOTS ? 0u : ctl_slot + 1u);
    }
}

void ep0_begin(bool status_only)
{
    ctl_slot = 0;
    ctl_acked = ch32rv_su_st.in_done;
    ctl_toggle = 1;
    ctl_off = 0;
    ctl_status_only = status_only;
    ctl_more = true;
    fill_slots();
}

void ep0_reply(uint8_t src, const uint8_t *p, uint16_t len, uint16_t wlen)
{
    if (len > wlen) {
        len = wlen;
    }
    ctl_src = src;
    ctl_p = p;
    ctl_left = len;
    ctl_zlp_end = len < wlen && (len % 8) == 0;
    ep0_begin(len == 0);                               /* nothing to send: a zero-length DATA1 */
}

void stall0()
{
    ctl_more = false;
    const uint32_t irq = ch32rv_irq_save();
    if (!ch32rv_su_st.dpend && ch32rv_su_st.seq == cur_seq) {
        ch32rv_su_st.stall0 = 1;
    }
    ch32rv_irq_restore(irq);
}

void string_reply(const char *s, uint16_t wlen)
{
    ep0_reply(SRC_STRING, (const uint8_t *)s, string_length(s), wlen);
}

void handle_setup(const uint8_t *s)
{
    const uint8_t type = s[0], req = s[1];
    const uint16_t value = (uint16_t)(s[2] | (s[3] << 8)), wlen = (uint16_t)(s[6] | (s[7] << 8));
    if (boot_request) {
        reboot_to_bootloader();                    /* the request's status ACK was lost: the host has moved on */
    }
    pending_addr = 0;
    ch32rv_su_st.naddr = 0;                        /* a SETUP to the old address: the status did not get through */
    ctl_iface = nullptr;                           /* a new request: an older one's data stage is over */
    if ((type & 0x7f) == 0x21) {                   /* a class request to an interface: first, the host polls with them */
        if (CH32RVSoftUsbDeviceFunction *i = CH32RVSoftUsbCore::interface(s[4])) {
            ctl_iface = i;
            if (CH32RVSoftUsbCore::type(i).setup(*i, s)) {
                return;
            }
            ctl_iface = nullptr;
        }
    } else if (type == 0x80 && req == 6) {
        const uint8_t dt = (uint8_t)(value >> 8), di = (uint8_t)value;
        if (dt == 1) return ep0_reply(SRC_DEVICE, nullptr, sizeof dev_desc, wlen);
        if (dt == 2) {
            uint8_t count;
            return ep0_reply(SRC_CONFIG, nullptr, CH32RVSoftUsbCore::config_length(count), wlen);
        }
        if (dt == 3 && di == 0) return ep0_reply(SRC_BYTES, str0, sizeof str0, wlen);
        if (dt == 3 && di - 1u < 4u) {
            const CH32RVSoftUsbDeviceConfig &c = CH32RVSoftUsbCore::config();
            const char *s = di == 1 ? c.manufacturer : di == 2 ? c.product : di == 3 ? c.serialNumber
                                                                                     : CH32RV_USB_DFU_RUNTIME_NAME;
            if (s) {
                return string_reply(s, wlen);
            }
        }
        if (dt == 0x0f && dfu_itf != 0xff) return ep0_reply(SRC_BYTES, bos, sizeof bos, wlen);
    } else if (type == 0xc0 && req == CH32RV_SU_MSOS_CODE && s[4] == 7 && dfu_itf != 0xff) {
        return ep0_reply(SRC_MSOS, nullptr, CH32RV_SU_MSOS_LEN, wlen);
    } else if (type == 0x81 && req == 6 && (value >> 8) == 0x22) {
        if (CH32RVSoftUsbDeviceFunction *i = CH32RVSoftUsbCore::interface(s[4])) {
            const CH32RVSoftUsbFunctionType &t = CH32RVSoftUsbCore::type(i);
            if (t.reportDescriptor) {
                return ep0_reply(SRC_BYTES, t.reportDescriptor, t.reportDescriptorLength, wlen);
            }
        }
    } else if (type == 0x00 && req == 5) {
        pending_addr = (uint8_t)(value & 0x7f);
        ch32rv_su_st.naddr = pending_addr;
        return ep0_begin(true);
    } else if (type == 0x00 && req == 9) {
        configuration = (uint8_t)value;
        ch32rv_su_st.ep_tog = 0;                   /* the endpoints start again at DATA0 */
        return ep0_begin(true);
    } else if (type == 0x02 && req == 1) {
        ch32rv_su_st.ep_tog &= (uint8_t)~(1u << (s[4] & 0x0f));   /* CLEAR_FEATURE(HALT): that endpoint at DATA0 */
        return ep0_begin(true);
    } else if (type == 0x01 && req == 11) {
        return ep0_begin(true);                    /* SET_INTERFACE */
    } else if (type == 0x80 && req == 8) {
        static uint8_t c1;
        c1 = configuration;
        return ep0_reply(SRC_BYTES, &c1, 1, wlen);
    } else if (type == 0x80 && req == 0) {
        static const uint8_t z[2] = {0, 0};
        return ep0_reply(SRC_BYTES, z, 2, wlen);
    }
    stall0();
}

}  // namespace

extern "C" CH32RV_INTERRUPT void SW_Handler(void)
{
    SuState &st = ch32rv_su_st;
    for (;;) {
        /* In the order they came: the OUT DATA of the request being handled, then a newer SETUP, then what is left
         * of an older request (dropped). */
        const uint8_t ot = st.ot;
        const volatile OutSlot &o = *(const volatile OutSlot *)((const volatile uint8_t *)st.ring +
                                                                (times5(ot & (CH32RV_SOFTUSB_OUT_SLOTS - 1u)) << 2));
        if (ot != st.oh && o.seq == cur_seq) {
            if (ctl_iface) {
                /* the bytes as they came (the handler unstuffed them), PID first: the slot stays until st.ot moves */
                if (const auto out = CH32RVSoftUsbCore::type(ctl_iface).outData) {
                    out(*ctl_iface, (const uint32_t *)o.raw, o.bits);
                }
            }
            st.ot = (uint8_t)(ot + 1u);
            continue;
        }
        if (st.dpend) {
            uint32_t raw[4];
            const uint32_t irq = ch32rv_irq_save();
            for (int i = 0; i < 4; i++) {
                raw[i] = st.draw[i];
            }
            const int bits = st.dbits;
            cur_seq = st.dseq;
            st.dpend = 0;
            ch32rv_irq_restore(irq);
            /* A polled request comes again and again, the same bits each time (its CRC with them): known bits skip
             * the unpacking and the CRC, and the first chunk is ready for the host's first IN about 20 us after the
             * SETUP. */
            if (CH32RV_SOFTUSB_GET_BITS && bits == get_bits && raw[0] == get_raw[0] && raw[1] == get_raw[1] &&
                raw[2] == get_raw[2] && raw[3] == get_raw[3]) {
                handle_setup(get_setup);
                continue;
            }
            uint8_t b[12];
            const int n = unstuff(raw, bits, b, sizeof b);
            if (n == 11 && crc16(b + 1, 8) == (uint16_t)(b[9] | (b[10] << 8))) {
                if (CH32RV_SOFTUSB_GET_BITS && b[1] == 0xa1) {   /* class, to an interface, data to the host */
                    for (int i = 0; i < 4; i++) {
                        get_raw[i] = raw[i];
                    }
                    get_bits = (uint16_t)bits;
                    for (int i = 0; i < 8; i++) {
                        get_setup[i] = b[1 + i];
                    }
                }
                handle_setup(b + 1);
            } else {
                /* A SETUP whose bits did not come in whole. Its DATA0 was ACKed already (the handshake cannot wait for
                 * the CRC), so the host goes on to the data or status stage: STALL it, and the host's transfer fails
                 * at once and is asked again. Left NAKed, Windows waited out its 5 s timeout each time. */
                stall0();
            }
            continue;
        }
        if (ot != st.oh) {
            st.ot = (uint8_t)(ot + 1u);
            continue;
        }
        break;
    }
    /* Chunks the host has acknowledged: free slots to fill, and a status stage done. */
    const uint8_t acked = (uint8_t)(st.in_done - ctl_acked);
    if (acked) {
        ctl_acked = (uint8_t)(ctl_acked + acked);
        if (ctl_status_only && !ctl_more) {
            if (pending_addr) {
                st.addr = pending_addr;
                st.naddr = 0;
                pending_addr = 0;
            }
            if (boot_request) {
                reboot_to_bootloader();
            }
        }
    }
    fill_slots();
}

bool CH32RVSoftUsbDevice::configured() const { return _started && configuration != 0; }

void CH32RVSoftUsbDevice::reply(const uint8_t *data, uint16_t len, uint16_t wLength)
{
    ep0_reply(SRC_BYTES, data, len, wLength);
}

void CH32RVSoftUsbDevice::replyStream(CH32RVSoftUsbDeviceFunction &from, uint16_t len, uint16_t wLength)
{
    ctl_iface = &from;
    ep0_reply(SRC_STREAM, nullptr, len, wLength);
}

void CH32RVSoftUsbDevice::statusIn() { ep0_begin(true); }

void CH32RVSoftUsbDevice::rebootToBootloaderAfterThisRequest() { boot_request = 1; }

bool CH32RVSoftUsbDevice::interruptInBusy(uint8_t ep) const
{
    return ep - 1u < 2u && ch32rv_su_st.ep_in[ep - 1u] != nullptr;
}

bool CH32RVSoftUsbDevice::sendInterruptIn(uint8_t ep, CH32RVSoftUsbPacket &packet, const uint8_t *data, uint8_t len)
{
    if (ep - 1u >= 2u || len > 8 || !configured() || ch32rv_su_st.ep_in[ep - 1u]) {
        return false;
    }
    const uint8_t bit = (uint8_t)(1u << ep);
    pack(packet.w, ch32rv_su_st.ep_tog & bit ? PID_DATA1 : PID_DATA0, data, len, true);
    const uint32_t irq = ch32rv_irq_save();
    ch32rv_su_st.ep_tog ^= bit;                    /* the next one's; a bus reset meanwhile starts it at DATA0 */
    ch32rv_su_st.ep_in[ep - 1u] = packet.w;        /* the handler sends it from the next IN to it */
    ch32rv_irq_restore(irq);
    return true;
}

bool CH32RVSoftUsbDevice::setPins(int dp, int dm, int dpu)
{
    if (dp < 0 || dm < 0) {
        log_e("CH32RVSoftUsbDevice: setPins() needs D+ and D-");
        return false;
    }
    dp = (int)CH32RV_PIN_RESOLVE(dp);
    dm = (int)CH32RV_PIN_RESOLVE(dm);
    if (!ch32rv_pad_is_valid(dp) || !ch32rv_pad_is_valid(dm) || CH32RV_PIN_PORT(dp) != CH32RV_PIN_PORT(dm) ||
        CH32RV_PIN_BIT(dp) > 7 || CH32RV_PIN_BIT(dm) > 7 || dp == dm) {
        log_e("CH32RVSoftUsbDevice: D+ and D- must be two pins 0..7 of one port (%s, %s)",
              digitalPinToName((pin_size_t)dp), digitalPinToName((pin_size_t)dm));
        return false;
    }
    if (dpu >= 0) {
        dpu = (int)CH32RV_PIN_RESOLVE(dpu);
        if (!ch32rv_pad_is_valid(dpu) || dpu == dp || dpu == dm) {
            log_e("CH32RVSoftUsbDevice: the pull-up pin %s is not a third pin", digitalPinToName((pin_size_t)dpu));
            return false;
        }
    }
    _dp = (int16_t)dp;
    _dm = (int16_t)dm;
    _dpu = (int16_t)dpu;
    return true;
}

bool CH32RVSoftUsbDevice::begin(uint16_t vid, uint16_t pid)
{
    CH32RVSoftUsbDeviceConfig c;
    c.vid = vid;
    c.pid = pid;
    return begin(c);
}

bool CH32RVSoftUsbDevice::begin(const CH32RVSoftUsbDeviceConfig &c)
{
    end();
    if (_dp < 0) {
#if defined(PIN_USB_DP) && defined(PIN_USB_DM)
#ifdef PIN_USB_DPU
        setPins(PIN_USB_DP, PIN_USB_DM, PIN_USB_DPU);   /* a product board's own USB lines, D-'s pull-up from a pin */
#else
        setPins(PIN_USB_DP, PIN_USB_DM);           /* a product board's own USB lines */
#endif
#else
        /* rv003usb's wiring, which its bootloaders (bootloaders/rv003usb) take too */
        setPins(CH32RV_SOFTUSB_DEFAULT_DP, CH32RV_SOFTUSB_DEFAULT_DM, CH32RV_SOFTUSB_DEFAULT_DPU);
#endif
    }
    if (_dp < 0) {
        log_e("CH32RVSoftUsbDevice: no D+ / D- pins: setPins(dp, dm[, dpu]) first");
        return false;
    }
    if (!_first) {
        log_e("CH32RVSoftUsbDevice: no function declared on it");
        return false;
    }
    if (c.dfuRuntime && dfu_itf == 0xff) {
        static CH32RVSoftUsbDeviceDfuRuntime builtin;   /* the last interface: the others keep their numbers */
        dfu_itf = builtin.interfaceNumber();
    }
    for (CH32RVSoftUsbDeviceFunction *i = _first; i; i = i->_next) {
        if (i->_type.endpointOffset && i->_number >= 2) {
            log_e("CH32RVSoftUsbDevice: a low-speed device has two interrupt endpoints: the third function cannot have one");
            return false;
        }
    }
    SuState &st = ch32rv_su_st;
    const uint32_t dpb = 1u << CH32RV_PIN_BIT(_dp), dmb = 1u << CH32RV_PIN_BIT(_dm);
    st.port = CH32RV_GPIO_BASE(CH32RV_PIN_PORT(_dm));
    st.m_dm = dmb;
    st.m_both = dpb | dmb;
    st.b_j = dmb | (dpb << 16);                    /* low speed J: D- high, D+ low */
    st.cfg_in = (0x4u << (CH32RV_PIN_BIT(_dp) * 4u)) | (0x4u << (CH32RV_PIN_BIT(_dm) * 4u));   /* floating */
    /* The bus (CH32RVSoftUsbDevice_v003.S) from the library's archive: nothing else names it, and its
     * EXTI7_0_IRQHandler only overrides the core's weak one, which pulls nothing in. */
    __asm__ volatile("" ::"r"(ch32rv_su_decide));
    _config = c;
    configuration = 0;
    for (CH32RVSoftUsbDeviceFunction *i = _first; i; i = i->_next) {
        if (i->_type.reset) {
            i->_type.reset(*i);
        }
    }
    st.trim = (uint8_t)((CH32RV_SU_REG32(0x40021000) >> 3) & 0x1f);
    pinMode(_dp, OUTPUT);                          /* detached: both low (SE0) for 300 ms, then let go */
    pinMode(_dm, OUTPUT);
    digitalWrite(_dp, LOW);
    digitalWrite(_dm, LOW);
    if (_dpu >= 0) {
        pinMode(_dpu, OUTPUT);
        digitalWrite(_dpu, LOW);
    }
    delay(300);
    ch32rv_irq_set_priority(CH32RV_IRQN_CORE_SYSTICK, CH32RV_IRQ_PRIORITY(1));
    ch32rv_irq_set_priority(CH32RV_IRQN_USART1, CH32RV_IRQ_PRIORITY(1));
    ch32rv_irq_set_priority(CH32RV_IRQN_SW, CH32RV_IRQ_PRIORITY(1));
    ch32rv_irq_set_priority(CH32RV_IRQN_EXTI7_0, CH32RV_IRQ_PRIORITY(0));
    ch32rv_irq_enable(CH32RV_IRQN_SW);
    pinMode(_dp, INPUT);
    pinMode(_dm, INPUT);
    if (_dpu >= 0) {
        digitalWrite(_dpu, HIGH);                  /* attach */
    }
    ch32rv_exti_configure((pin_size_t)_dm, FALLING);   /* D-'s line, routed to its port: the series' own EXTICR */
    _started = true;
    return true;
}

void CH32RVSoftUsbDevice::end()
{
    if (ch32rv_su_st.m_dm) {
        ch32rv_irq_disable(CH32RV_IRQN_EXTI7_0);
        CH32RV_SU_REG32(0x40010400) &= ~ch32rv_su_st.m_dm;
    }
    if (_dm >= 0) {
        pinMode(_dp, OUTPUT);                      /* detached */
        pinMode(_dm, OUTPUT);
        digitalWrite(_dp, LOW);
        digitalWrite(_dm, LOW);
        if (_dpu >= 0) {
            digitalWrite(_dpu, LOW);
        }
    }
    _started = false;
}

#else   /* not CH32V003 / V00x / M007 at 48 MHz */

bool CH32RVSoftUsbDevice::setPins(int, int, int) { return false; }
bool CH32RVSoftUsbDevice::begin(uint16_t, uint16_t) { return begin(CH32RVSoftUsbDeviceConfig()); }
bool CH32RVSoftUsbDevice::begin(const CH32RVSoftUsbDeviceConfig &)
{
    log_e("CH32RVSoftUsbDevice: runs on CH32V003 / V002 / V004 / V005 / V006 / V007 / M007 at 48 MHz only "
          "(CPU Clock 48 MHz)");
    return false;
}
void CH32RVSoftUsbDevice::end() {}
bool CH32RVSoftUsbDevice::configured() const { return false; }
void CH32RVSoftUsbDevice::reply(const uint8_t *, uint16_t, uint16_t) {}
void CH32RVSoftUsbDevice::replyStream(CH32RVSoftUsbDeviceFunction &, uint16_t, uint16_t) {}
void CH32RVSoftUsbDevice::statusIn() {}
void CH32RVSoftUsbDevice::rebootToBootloaderAfterThisRequest() {}
bool CH32RVSoftUsbDevice::interruptInBusy(uint8_t) const { return false; }
bool CH32RVSoftUsbDevice::sendInterruptIn(uint8_t, CH32RVSoftUsbPacket &, const uint8_t *, uint8_t) { return false; }

#endif

CH32RVSoftUsbDeviceFunction::CH32RVSoftUsbDeviceFunction(const CH32RVSoftUsbFunctionType &type) : _type(type)
{
    uint8_t n = 0;
    CH32RVSoftUsbDeviceFunction **link = &SoftUsbDevice._first;
    while (*link) {
        link = &(*link)->_next;
        n++;
    }
    _number = n;
    *link = this;
}

CH32RVSoftUsbDevice SoftUsbDevice;
