/* SerialSoftUSB: the control requests, the HID descriptors and the serial frames (SerialSoftUSB.h). The bus side -
 * receiving, the handshakes and replies, the HSI trim from the keep-alives - is SerialSoftUSB_v003.S. */
#include "SerialSoftUSB.h"

#ifdef CH32RV_SOFTUSB_SUPPORTED

#include <ch32rv_priority.h>
#include "internal/ch32rv_gpio.h"
#include <stddef.h>

#define REG32(a) (*(volatile uint32_t *)(a))

namespace {

enum : uint8_t {
    PID_OUT = 0xE1, PID_IN = 0x69, PID_SETUP = 0x2D, PID_DATA0 = 0xC3, PID_DATA1 = 0x4B,
    PID_ACK = 0xD2, PID_NAK = 0x5A, PID_STALL = 0x1E
};

constexpr uint8_t RX_MASK = CH32RV_SOFTUSB_RX_BUFFER_SIZE - 1u, TX_MASK = CH32RV_SOFTUSB_TX_BUFFER_SIZE - 1u;
static_assert((CH32RV_SOFTUSB_RX_BUFFER_SIZE & RX_MASK) == 0 && CH32RV_SOFTUSB_RX_BUFFER_SIZE <= 128, "a power of two");
static_assert((CH32RV_SOFTUSB_TX_BUFFER_SIZE & TX_MASK) == 0 && CH32RV_SOFTUSB_TX_BUFFER_SIZE <= 128, "a power of two");
constexpr uint8_t PAYLOAD = 59;

}  // namespace

/* The cells to send: n of them, 31 a word from bit 0 (1 = K), bit 31 of each word set above its cells. */
struct Cells { uint32_t n; uint32_t w[4]; };
struct Small { uint32_t n; uint32_t w[1]; };

/* The state the assembly shares (its ST_* offsets). */
struct OutSlot { uint32_t raw[4]; uint16_t bits; uint8_t seq, pad; };
struct SuState {
    volatile uint8_t addr, in_rdy, stall0, sent_ep, in_done, expect, expect_ep, dpend;      // 0..7
    volatile uint8_t tog, oh, ot, in_cur, seq, dseq, nbad, trim;                           // 8..15
    volatile uint16_t rbits, dbits;                                                         // 16, 18
    volatile uint32_t lastka;                                                               // 20
    volatile uint32_t resets;                                                               // 24
    const void *in_bufs[3];                                                                 // 28: EP0's three IN slots
    volatile uint32_t raw[4];                                                               // 40
    volatile uint32_t draw[4];                                                              // 56: a SETUP's DATA
    volatile uint32_t teop;                                                                 // 72
    volatile uint8_t nka, pad[3];                                                           // 76
    volatile OutSlot ring[4];                                                               // 80: OUT DATA, in order
    /* the pins (begin()): the GPIO port's base, INDR masks, BSHR words, CFGLR fields, D-'s EXTI line */
    uint32_t port, m_dm, m_both, b_j, b_jk, b_se0, cfg_clr, cfg_out, cfg_in, exti;         // 160..196
};
static_assert(offsetof(SuState, rbits) == 16 && offsetof(SuState, lastka) == 20 && offsetof(SuState, in_bufs) == 28 &&
              offsetof(SuState, raw) == 40 && offsetof(SuState, draw) == 56 && offsetof(SuState, teop) == 72 &&
              offsetof(SuState, nka) == 76 && offsetof(SuState, ring) == 80 && sizeof(OutSlot) == 20 &&
              offsetof(SuState, port) == 160 && offsetof(SuState, exti) == 196,
              "SerialSoftUSB_v003.S's offsets");

extern "C" {
void ch32rv_exti_configure(pin_size_t pin, PinStatus mode);   /* the core (wiring_interrupts.c) */
SuState ch32rv_su_st;
Small ch32rv_su_c_ack, ch32rv_su_c_nak, ch32rv_su_c_stall;
void EXTI7_0_IRQHandler(void);
void ch32rv_su_bus_reset(void)
{
    ch32rv_su_st.addr = 0;
    ch32rv_su_st.expect = 0;
    ch32rv_su_st.in_rdy = 0;
    ch32rv_su_st.in_cur = 0;
    ch32rv_su_st.stall0 = 0;
    ch32rv_su_st.sent_ep = 0;
    ch32rv_su_st.resets++;
}
}

namespace {

Cells c_in[3];                    /* EP0's three IN slots */

/* CRC-16/USB a byte at a time: a nibble table (32 bytes of flash). */
const uint16_t crc_nib[16] = {0x0000, 0xcc01, 0xd801, 0x1400, 0xf001, 0x3c00, 0x2800, 0xe401,
                              0xa001, 0x6c00, 0x7800, 0xb401, 0x5000, 0x9c01, 0x8801, 0x4400};
inline uint16_t crc_byte(uint16_t crc, uint8_t b)
{
    crc ^= b;
    crc = (uint16_t)((crc >> 4) ^ crc_nib[crc & 0xf]);
    return (uint16_t)((crc >> 4) ^ crc_nib[crc & 0xf]);
}
__attribute__((noinline)) uint16_t crc16(const uint8_t *p, int n)
{
    uint16_t crc = 0xffff;
    while (n--) {
        crc = crc_byte(crc, *p++);
    }
    return (uint16_t)~crc;
}

/* Byte tables for the fast path (flash): su_runs - ones at the start (bits 0..3) and at the end (4..7) of a byte,
 * LSB first; su_maxrun - its longest run of ones; su_nrz - the line levels after each bit from level 0 (a 0 flips). A
 * byte whose ones cannot make six in a row with the run before it has no stuffed bit: 8 bits at once. */
const uint8_t su_runs[256] = {
    0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x03, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x04,
    0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x03, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x05,
    0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x03, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x04,
    0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x03, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x06,
    0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x03, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x04,
    0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x03, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x05,
    0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x03, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x04,
    0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x03, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00, 0x07,
    0x10, 0x11, 0x10, 0x12, 0x10, 0x11, 0x10, 0x13, 0x10, 0x11, 0x10, 0x12, 0x10, 0x11, 0x10, 0x14,
    0x10, 0x11, 0x10, 0x12, 0x10, 0x11, 0x10, 0x13, 0x10, 0x11, 0x10, 0x12, 0x10, 0x11, 0x10, 0x15,
    0x10, 0x11, 0x10, 0x12, 0x10, 0x11, 0x10, 0x13, 0x10, 0x11, 0x10, 0x12, 0x10, 0x11, 0x10, 0x14,
    0x10, 0x11, 0x10, 0x12, 0x10, 0x11, 0x10, 0x13, 0x10, 0x11, 0x10, 0x12, 0x10, 0x11, 0x10, 0x16,
    0x20, 0x21, 0x20, 0x22, 0x20, 0x21, 0x20, 0x23, 0x20, 0x21, 0x20, 0x22, 0x20, 0x21, 0x20, 0x24,
    0x20, 0x21, 0x20, 0x22, 0x20, 0x21, 0x20, 0x23, 0x20, 0x21, 0x20, 0x22, 0x20, 0x21, 0x20, 0x25,
    0x30, 0x31, 0x30, 0x32, 0x30, 0x31, 0x30, 0x33, 0x30, 0x31, 0x30, 0x32, 0x30, 0x31, 0x30, 0x34,
    0x40, 0x41, 0x40, 0x42, 0x40, 0x41, 0x40, 0x43, 0x50, 0x51, 0x50, 0x52, 0x60, 0x61, 0x70, 0x88,
};
const uint8_t su_maxrun[256] = {
    0x00, 0x01, 0x01, 0x02, 0x01, 0x01, 0x02, 0x03, 0x01, 0x01, 0x01, 0x02, 0x02, 0x02, 0x03, 0x04,
    0x01, 0x01, 0x01, 0x02, 0x01, 0x01, 0x02, 0x03, 0x02, 0x02, 0x02, 0x02, 0x03, 0x03, 0x04, 0x05,
    0x01, 0x01, 0x01, 0x02, 0x01, 0x01, 0x02, 0x03, 0x01, 0x01, 0x01, 0x02, 0x02, 0x02, 0x03, 0x04,
    0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x03, 0x03, 0x03, 0x03, 0x03, 0x04, 0x04, 0x05, 0x06,
    0x01, 0x01, 0x01, 0x02, 0x01, 0x01, 0x02, 0x03, 0x01, 0x01, 0x01, 0x02, 0x02, 0x02, 0x03, 0x04,
    0x01, 0x01, 0x01, 0x02, 0x01, 0x01, 0x02, 0x03, 0x02, 0x02, 0x02, 0x02, 0x03, 0x03, 0x04, 0x05,
    0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x03, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x03, 0x04,
    0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x04, 0x04, 0x04, 0x04, 0x05, 0x05, 0x06, 0x07,
    0x01, 0x01, 0x01, 0x02, 0x01, 0x01, 0x02, 0x03, 0x01, 0x01, 0x01, 0x02, 0x02, 0x02, 0x03, 0x04,
    0x01, 0x01, 0x01, 0x02, 0x01, 0x01, 0x02, 0x03, 0x02, 0x02, 0x02, 0x02, 0x03, 0x03, 0x04, 0x05,
    0x01, 0x01, 0x01, 0x02, 0x01, 0x01, 0x02, 0x03, 0x01, 0x01, 0x01, 0x02, 0x02, 0x02, 0x03, 0x04,
    0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x03, 0x03, 0x03, 0x03, 0x03, 0x04, 0x04, 0x05, 0x06,
    0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x03, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x03, 0x04,
    0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x03, 0x02, 0x02, 0x02, 0x02, 0x03, 0x03, 0x04, 0x05,
    0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x04,
    0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x05, 0x05, 0x05, 0x05, 0x06, 0x06, 0x07, 0x08,
};
const uint8_t su_nrz[256] = {
    0x55, 0xaa, 0xab, 0x54, 0xa9, 0x56, 0x57, 0xa8, 0xad, 0x52, 0x53, 0xac, 0x51, 0xae, 0xaf, 0x50,
    0xa5, 0x5a, 0x5b, 0xa4, 0x59, 0xa6, 0xa7, 0x58, 0x5d, 0xa2, 0xa3, 0x5c, 0xa1, 0x5e, 0x5f, 0xa0,
    0xb5, 0x4a, 0x4b, 0xb4, 0x49, 0xb6, 0xb7, 0x48, 0x4d, 0xb2, 0xb3, 0x4c, 0xb1, 0x4e, 0x4f, 0xb0,
    0x45, 0xba, 0xbb, 0x44, 0xb9, 0x46, 0x47, 0xb8, 0xbd, 0x42, 0x43, 0xbc, 0x41, 0xbe, 0xbf, 0x40,
    0x95, 0x6a, 0x6b, 0x94, 0x69, 0x96, 0x97, 0x68, 0x6d, 0x92, 0x93, 0x6c, 0x91, 0x6e, 0x6f, 0x90,
    0x65, 0x9a, 0x9b, 0x64, 0x99, 0x66, 0x67, 0x98, 0x9d, 0x62, 0x63, 0x9c, 0x61, 0x9e, 0x9f, 0x60,
    0x75, 0x8a, 0x8b, 0x74, 0x89, 0x76, 0x77, 0x88, 0x8d, 0x72, 0x73, 0x8c, 0x71, 0x8e, 0x8f, 0x70,
    0x85, 0x7a, 0x7b, 0x84, 0x79, 0x86, 0x87, 0x78, 0x7d, 0x82, 0x83, 0x7c, 0x81, 0x7e, 0x7f, 0x80,
    0xd5, 0x2a, 0x2b, 0xd4, 0x29, 0xd6, 0xd7, 0x28, 0x2d, 0xd2, 0xd3, 0x2c, 0xd1, 0x2e, 0x2f, 0xd0,
    0x25, 0xda, 0xdb, 0x24, 0xd9, 0x26, 0x27, 0xd8, 0xdd, 0x22, 0x23, 0xdc, 0x21, 0xde, 0xdf, 0x20,
    0x35, 0xca, 0xcb, 0x34, 0xc9, 0x36, 0x37, 0xc8, 0xcd, 0x32, 0x33, 0xcc, 0x31, 0xce, 0xcf, 0x30,
    0xc5, 0x3a, 0x3b, 0xc4, 0x39, 0xc6, 0xc7, 0x38, 0x3d, 0xc2, 0xc3, 0x3c, 0xc1, 0x3e, 0x3f, 0xc0,
    0x15, 0xea, 0xeb, 0x14, 0xe9, 0x16, 0x17, 0xe8, 0xed, 0x12, 0x13, 0xec, 0x11, 0xee, 0xef, 0x10,
    0xe5, 0x1a, 0x1b, 0xe4, 0x19, 0xe6, 0xe7, 0x18, 0x1d, 0xe2, 0xe3, 0x1c, 0xe1, 0x1e, 0x1f, 0xe0,
    0xf5, 0x0a, 0x0b, 0xf4, 0x09, 0xf6, 0xf7, 0x08, 0x0d, 0xf2, 0xf3, 0x0c, 0xf1, 0x0e, 0x0f, 0xf0,
    0x05, 0xfa, 0xfb, 0x04, 0xf9, 0x06, 0x07, 0xf8, 0xfd, 0x02, 0x03, 0xfc, 0x01, 0xfe, 0xff, 0x00,
};

/* Cells into 31-cell words, bit 31 set above them (ch32rv_su_tx's marker). */
struct CellPacker {
    uint32_t *w, cur = 0, cnt = 0;
    int pos = 0;
    explicit CellPacker(uint32_t *words) : w(words) {}
    inline void put(uint32_t cells, int k)
    {
        cur |= cells << pos;
        pos += k;
        cnt += (uint32_t)k;
        if (pos >= 31) {
            *w++ = cur | 0x80000000u;
            pos -= 31;
            cur = pos ? (cells >> (k - pos)) & ((1u << pos) - 1u) : 0u;
        }
    }
    inline void finish() { *w = cur | (1u << pos); }
};

/* SYNC, PID, data and CRC to NRZI cells with bit stuffing. */
__attribute__((noinline)) void build_cells(uint32_t *nout, uint32_t *words, uint8_t pid, const uint8_t *d, int n, bool data)
{
    uint16_t crc = 0xffff;
    for (int i = 0; i < n; i++) {
        crc = crc_byte(crc, d[i]);
    }
    crc = (uint16_t)~crc;
    CellPacker pk(words);
    uint32_t level = 0, ones = 0;
    const int total = 2 + n + (data ? 2 : 0);
    for (int i = 0; i < total; i++) {
        const uint32_t v = i == 0 ? 0x80u : i == 1 ? pid : i < 2 + n ? d[i - 2] : i == 2 + n ? (crc & 0xffu) : (crc >> 8);
        const uint32_t r = su_runs[v];
        if (ones + (r & 15u) < 6u && su_maxrun[v] < 6u) {
            uint32_t lv = su_nrz[v];
            if (level) {
                lv ^= 0xffu;
            }
            pk.put(lv, 8);
            level = lv >> 7;
            ones = r >> 4;
            continue;
        }
        uint32_t x = v;
        for (int k = 0; k < 8; k++, x >>= 1) {
            if (x & 1u) {
                ones++;
            } else {
                level ^= 1u;
                ones = 0;
            }
            pk.put(level, 1);
            if (ones == 6) {
                level ^= 1u;                   /* the stuffed 0 */
                ones = 0;
                pk.put(level, 1);
            }
        }
    }
    pk.finish();
    *nout = pk.cnt;
}
template <class C> inline void build(C *c, uint8_t pid, const uint8_t *d, int n, bool data)
{
    build_cells(&c->n, c->w, pid, d, n, data);
}

/* NRZI bits (1 = no change) from PID bit 0 on, to bytes: stuffed bits dropped (the SYNC ends with a 1). */
__attribute__((noinline)) int unstuff(const volatile uint32_t *w, int nbits, uint8_t *out, int max)
{
    uint32_t ones = 1;
    int p = 0, n = 0;
    while (n < max && p < nbits) {
        const int i = p >> 5, sh = p & 31;
        uint32_t x = w[i] >> sh;
        if (sh > 24 && i < 3) {
            x |= w[i + 1] << (32 - sh);
        }
        x &= 0xffu;
        const uint32_t r = su_runs[x];
        if (p + 8 <= nbits && ones + (r & 15u) < 6u && su_maxrun[x] < 6u) {
            out[n++] = (uint8_t)x;
            p += 8;
            ones = r >> 4;
            continue;
        }
        uint32_t cur = 0;
        int k = 0;
        while (k < 8 && p < nbits) {
            const uint32_t bit = (w[p >> 5] >> (p & 31)) & 1u;
            p++;
            if (ones == 6) {
                ones = 0;
                continue;
            }
            ones = bit ? ones + 1 : 0;
            cur |= bit << k;
            k++;
        }
        if (k < 8) {
            break;
        }
        out[n++] = (uint8_t)cur;
    }
    return n;
}

/* ---- descriptors ---- */
uint8_t dev_desc[18] = {18, 1, 0x10, 0x01, 0, 0, 0, 8, 0x09, 0x12, 0x01, 0x00, 0x00, 0x01, 1, 2, 0, 1};
const uint8_t hid_report[] = {
    0x06, 0x32, 0xff, 0x09, 0x52, 0xa1, 0x01,   /* usage page 0xFF32 ("CH32"), usage 0x52 ("R"): the ch32rv serial */
    0x15, 0x00, 0x26, 0xff, 0x00, 0x75, 0x08,
    0x95, 0x08, 0x09, 0x02, 0x81, 0x02,         /* an 8-byte input (the interrupt endpoint HID asks for; never sent) */
    0x95, 0x40, 0x09, 0x04, 0xb1, 0x02,         /* the 64-byte feature report: the frames */
    0xc0};
const uint8_t cfg_desc[34] = {
    9, 2, 34, 0, 1, 1, 0, 0x80, 50,
    9, 4, 0, 0, 1, 3, 0, 0, 0,
    9, 0x21, 0x11, 0x01, 0, 1, 0x22, sizeof hid_report, 0,
    7, 5, 0x81, 3, 8, 0, 10};
const uint8_t str0[] = {4, 3, 0x09, 0x04};
const uint8_t str1[] = {2 + 2 * 6, 3, 'c', 0, 'h', 0, '3', 0, '2', 0, 'r', 0, 'v', 0};
const uint8_t str2[] = {2 + 2 * 13, 3, 'S', 0, 'e', 0, 'r', 0, 'i', 0, 'a', 0, 'l', 0, 'S', 0, 'o', 0, 'f', 0,
                        't', 0, 'U', 0, 'S', 0, 'B', 0};

/* ---- the serial frames ---- */
/* A SET's frame as it comes, 8 bytes at a time: its header, a running CRC, the payload straight into rxq past rx_t
 * (not yet counted), counted once the CRC holds. */
uint8_t in_hdr[3], in_first, in_room;
uint16_t in_crc, in_crc_got;
uint8_t frame_in = 0xff;           /* bytes of a SET collected; 0xff: none expected */
uint8_t rxq[CH32RV_SOFTUSB_RX_BUFFER_SIZE], txq[CH32RV_SOFTUSB_TX_BUFFER_SIZE];
volatile uint8_t rx_h, rx_t, tx_h, tx_t;
uint8_t posted_n, s_bit, last_h = 1, syn = 1, posted_d, fixed;
uint8_t frame_hdr, frame_room;     /* the posted frame, made byte by byte as it goes (frame_byte()) */
uint16_t frame_crc;
volatile uint8_t dropped;
volatile uint32_t set_ms, frames_in;
uint8_t boot_request;

/* A software reset into the BOOT area with 0xB007B007 left at 0x20000780: the bootloader built for the UIAPduino
 * (rv003usb's, with that check; docs) stays on it, and clears it. The factory one, which stays only on a RESET-pin
 * reset, starts this application again. D- is held low first, so the host sees a detach. */
[[noreturn]] void reboot_to_bootloader()
{
    noInterrupts();
    REG32(0x40010400) &= ~ch32rv_su_st.exti;       /* EXTI_INTENR: D-'s line off */
    REG32(ch32rv_su_st.port) = (REG32(ch32rv_su_st.port) & ch32rv_su_st.cfg_clr) | ch32rv_su_st.cfg_out;
    REG32(ch32rv_su_st.port + 0x10u) = ch32rv_su_st.b_se0;  /* both low: the host sees a detach */
    for (volatile uint32_t n = F_CPU / 400u; n; n--) {
    }                                              /* about 10 ms of SE0 */
    REG32(0x20000780) = 0xB007B007u;               /* the request: above the RAM the bootloader clears */
    REG32(0x40022028) = 0x45670123u;               /* FLASH_BOOT_MODEKEYR */
    REG32(0x40022028) = 0xCDEF89ABu;
    REG32(0x4002200C) = 1u << 14;                  /* STATR.BOOT_MODE: start in the BOOT area */
    REG32(0xE000ED10) = 1u << 31;                  /* PFIC_SCTLR.SYSRESET */
    for (;;) {
    }
}

uint8_t rx_room() { return (uint8_t)(RX_MASK - ((rx_t - rx_h) & RX_MASK)); }

void post_next()
{
    tx_t = (uint8_t)((tx_t + posted_n) & TX_MASK);
    posted_n = 0;
    fixed = 0;
}

void fix_frame()
{
    if (fixed) {
        return;
    }
    const uint8_t used = (uint8_t)((tx_h - tx_t) & TX_MASK);
    posted_n = used > PAYLOAD ? PAYLOAD : used;
    posted_d = (posted_n && dropped) ? 1 : 0;
    if (posted_d) {
        dropped = 0;
    }
    fixed = 1;
}

void frame_chunk(const uint8_t *b8)
{
    if (frame_in == 0) {
        in_crc = 0xffff;
        in_room = rx_room();
    }
    for (uint8_t i = 0; i < 8; i++) {
        const uint8_t idx = (uint8_t)(frame_in + i), v = b8[i];
        if (idx < 62) {
            in_crc = crc_byte(in_crc, v);
        }
        if (idx < 3) {
            in_hdr[idx] = v;
        } else if (idx < 62) {
            const uint8_t k = (uint8_t)(idx - 3u);
            if (k == 0) {
                in_first = v;
            }
            if (k < in_room) {
                rxq[(rx_t + k) & RX_MASK] = v;     /* past rx_t: not counted until the CRC holds */
            }
        } else if (idx == 62) {
            in_crc_got = v;
        } else {
            in_crc_got = (uint16_t)(in_crc_got | (v << 8));
        }
    }
    frame_in = (uint8_t)(frame_in + 8);
    if (frame_in < 64) {
        return;
    }
    frame_in = 0xff;
    const uint8_t f0 = in_hdr[0], n = in_hdr[1];
    if (n > PAYLOAD || (uint16_t)~in_crc != in_crc_got) {
        return;                                    /* dropped: our A does not move, the host sends it again */
    }
    frames_in++;
    set_ms = millis();
    if ((f0 & 0x04u) && n >= 1 && in_first == 'B') {
        boot_request = 1;                          /* CMD 'B': to the bootloader once this SET's status stage is done */
        return;
    }
    if (((f0 >> 4) & 1u) == s_bit) {
        s_bit ^= 1u;
        syn = 0;
        post_next();
    }
    const uint8_t hs = (uint8_t)((f0 >> 5) & 1u);
    if (n && hs != last_h && n <= in_room) {       /* the host sends no more than the room it was told */
        rx_t = (uint8_t)((rx_t + n) & RX_MASK);
        last_h = hs;
    }
}

/* Byte i of the posted frame: its header, the queued bytes in place (they stay until acknowledged), zeros, CRC. */
uint8_t frame_byte(uint8_t i)
{
    if (i == 0) return frame_hdr;
    if (i == 1) return posted_n;
    if (i == 2) return frame_room;
    if (i < 62) return (uint8_t)(i - 3u < posted_n ? txq[(tx_t + i - 3u) & TX_MASK] : 0u);
    return (uint8_t)(i == 62 ? frame_crc : frame_crc >> 8);
}

void make_frame()
{
    fix_frame();
    frame_hdr = (uint8_t)((posted_d ? 0x40u : 0u) | (s_bit << 5) | (last_h << 4) | (syn ? 0x08u : 0u));
    const uint8_t room = rx_room();
    frame_room = room > PAYLOAD ? PAYLOAD : room;
    frame_crc = 0xffff;                            /* accumulated as the chunks are made (fill_slots()) */
}

bool host_present()
{
    const uint32_t at = set_ms;                    /* before millis(): a SET taken meanwhile cannot make it negative */
    return frames_in && (uint32_t)(millis() - at) < CH32RV_SOFTUSB_PRESENT_MS;
}

/* ---- control transfers (the software interrupt, below the USB one) ---- */
/* A reply goes out in 8-byte chunks from two slots: the handler sends the slot at in_cur and moves to the other on
 * the host's ACK; the task fills a slot as soon as it is free, so the host's IN finds the next chunk ready. */
const uint8_t *ctl_p;
uint16_t ctl_left, ctl_off;
bool ctl_frame, ctl_zlp_end, ctl_status_only, ctl_more;
uint8_t ctl_toggle, ctl_slot, ctl_acked, pending_addr, config, cur_seq;

void fill_slots()
{
    while (ctl_more) {
        const uint32_t irq = ch32rv_irq_save();
        const bool stale = ch32rv_su_st.dpend || ch32rv_su_st.seq != cur_seq;
        const bool busy = (ch32rv_su_st.in_rdy >> ctl_slot) & 1u;
        ch32rv_irq_restore(irq);
        if (stale || busy) {
            return;
        }
        uint8_t b[8];
        uint8_t n = 0;
        if (!ctl_status_only) {
            n = ctl_left > 8 ? 8 : (uint8_t)ctl_left;
            for (uint8_t i = 0; i < n; i++) {
                if (ctl_frame) {
                    const uint8_t idx = (uint8_t)(ctl_off + i);
                    if (idx < 62) {
                        b[i] = frame_byte(idx);
                        frame_crc = crc_byte(frame_crc, b[i]);
                    } else {
                        b[i] = (uint8_t)(idx == 62 ? ~frame_crc : ~frame_crc >> 8);
                    }
                } else {
                    b[i] = ctl_p[ctl_off + i];
                }
            }
            ctl_off = (uint16_t)(ctl_off + n);
            ctl_left = (uint16_t)(ctl_left - n);
            ctl_more = ctl_left || (ctl_zlp_end && n == 8);
        } else {
            ctl_more = false;
        }
        build(&c_in[ctl_slot], ctl_toggle ? PID_DATA1 : PID_DATA0, b, n, true);
        ctl_toggle ^= 1u;
        const uint32_t irq2 = ch32rv_irq_save();
        if (!ch32rv_su_st.dpend && ch32rv_su_st.seq == cur_seq) {
            ch32rv_su_st.in_rdy |= (uint8_t)(1u << ctl_slot);
        }
        ch32rv_irq_restore(irq2);
        ctl_slot = (uint8_t)(ctl_slot + 1u >= 3u ? 0u : ctl_slot + 1u);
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

void ep0_reply(const uint8_t *p, uint16_t len, uint16_t wlen, bool frame_src = false)
{
    if (len > wlen) {
        len = wlen;
    }
    ctl_p = p;
    ctl_frame = frame_src;
    ctl_left = len;
    ctl_zlp_end = len < wlen && (len % 8) == 0;
    if (len == 0) {
        ep0_begin(true);                           /* nothing to send: a zero-length DATA1 */
        return;
    }
    ep0_begin(false);
}

void ep0_status_in() { ep0_begin(true); }

void handle_setup(const uint8_t *s)
{
    const uint8_t type = s[0], req = s[1];
    const uint16_t value = (uint16_t)(s[2] | (s[3] << 8)), wlen = (uint16_t)(s[6] | (s[7] << 8));
    if (boot_request) {
        reboot_to_bootloader();                    /* the CMD 'B' SET's status ACK was lost: the host has moved on */
    }
    pending_addr = 0;
    frame_in = 0xff;
    if (type == 0x80 && req == 6) {
        const uint8_t dt = (uint8_t)(value >> 8), di = (uint8_t)value;
        if (dt == 1) return ep0_reply(dev_desc, sizeof dev_desc, wlen);
        if (dt == 2) return ep0_reply(cfg_desc, sizeof cfg_desc, wlen);
        if (dt == 3 && di == 0) return ep0_reply(str0, sizeof str0, wlen);
        if (dt == 3 && di == 1) return ep0_reply(str1, sizeof str1, wlen);
        if (dt == 3 && di == 2) return ep0_reply(str2, sizeof str2, wlen);
    } else if (type == 0x81 && req == 6 && (value >> 8) == 0x22) {
        return ep0_reply(hid_report, sizeof hid_report, wlen);
    } else if (type == 0x00 && req == 5) {
        pending_addr = (uint8_t)(value & 0x7f);
        return ep0_status_in();
    } else if (type == 0x00 && req == 9) {
        config = (uint8_t)value;
        return ep0_status_in();
    } else if ((type == 0x01 && req == 11) || (type == 0x02 && req == 1)) {
        return ep0_status_in();                    /* SET_INTERFACE, CLEAR_FEATURE(HALT) */
    } else if (type == 0x80 && req == 8) {
        static uint8_t c1;
        c1 = config;
        return ep0_reply(&c1, 1, wlen);
    } else if (type == 0x80 && req == 0) {
        static const uint8_t z[2] = {0, 0};
        return ep0_reply(z, 2, wlen);
    } else if (type == 0xa1 && req == 0x01 && (value >> 8) == 3) {
        make_frame();                              /* GET_REPORT(feature): the posted frame */
        return ep0_reply(nullptr, 64, wlen, true);
    } else if (type == 0x21 && req == 0x09 && (value >> 8) == 3) {
        frame_in = 0;                              /* SET_REPORT(feature): its data stage follows */
        return ep0_status_in();
    } else if (type == 0x21 && (req == 0x0a || req == 0x09)) {
        return ep0_status_in();                    /* SET_IDLE, other SET_REPORTs */
    }
    ctl_more = false;
    const uint32_t irq = ch32rv_irq_save();
    if (!ch32rv_su_st.dpend && ch32rv_su_st.seq == cur_seq) {
        ch32rv_su_st.stall0 = 1;
    }
    ch32rv_irq_restore(irq);
}

void take_out(const volatile OutSlot &o)
{
    uint32_t raw[4];
    for (int i = 0; i < 4; i++) {
        raw[i] = o.raw[i];
    }
    uint8_t b[12];
    const int n = unstuff(raw, o.bits, b, sizeof b);
    if (n == 11 && frame_in < 64) {               /* a frame's 8 bytes: its own CRC-16 covers them */
        frame_chunk(b + 1);
        return;
    }
    if (n < 3 || crc16(b + 1, n - 3) != (uint16_t)(b[n - 2] | (b[n - 1] << 8))) {
        frame_in = 0xff;                           /* this SET's frame is lost: the host sends it again */
        return;
    }
    if (n == 11 && frame_in < 64) {
        frame_chunk(b + 1);
    }
}

}  // namespace

extern "C" CH32RV_INTERRUPT void SW_Handler(void)
{
    SuState &st = ch32rv_su_st;
    for (;;) {
        /* In the order they came: the OUT DATA of the request being handled, then a newer SETUP, then what is left
         * of an older request (dropped). */
        const uint8_t ot = st.ot;
        if (ot != st.oh && st.ring[ot].seq == cur_seq) {
            take_out(st.ring[ot]);
            st.ot = (uint8_t)(ot + 1u >= 4u ? 0u : ot + 1u);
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
            uint8_t b[12];
            const int n = unstuff(raw, bits, b, sizeof b);
            if (n == 11 && crc16(b + 1, 8) == (uint16_t)(b[9] | (b[10] << 8))) {
                handle_setup(b + 1);
            } else {
                ctl_more = false;
            }
            continue;
        }
        if (ot != st.oh) {
            st.ot = (uint8_t)(ot + 1u >= 4u ? 0u : ot + 1u);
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
                pending_addr = 0;
            }
            if (boot_request) {
                reboot_to_bootloader();
            }
        }
    }
    fill_slots();
}

bool CH32RVSerialSoftUSB::setPins(int dp, int dm, int dpu)
{
    if (dp < 0 || dm < 0) {
        log_e("SerialSoftUSB: setPins() needs D+ and D-");
        return false;
    }
    dp = (int)CH32RV_PIN_RESOLVE(dp);
    dm = (int)CH32RV_PIN_RESOLVE(dm);
    if (!ch32rv_pad_is_valid(dp) || !ch32rv_pad_is_valid(dm) || CH32RV_PIN_PORT(dp) != CH32RV_PIN_PORT(dm) ||
        CH32RV_PIN_BIT(dp) > 7 || CH32RV_PIN_BIT(dm) > 7 || dp == dm) {
        log_e("SerialSoftUSB: D+ and D- must be two pins 0..7 of one port (%s, %s)", digitalPinToName((pin_size_t)dp),
              digitalPinToName((pin_size_t)dm));
        return false;
    }
    if (dpu >= 0) {
        dpu = (int)CH32RV_PIN_RESOLVE(dpu);
        if (!ch32rv_pad_is_valid(dpu) || dpu == dp || dpu == dm) {
            log_e("SerialSoftUSB: the pull-up pin %s is not a third pin", digitalPinToName((pin_size_t)dpu));
            return false;
        }
    }
    _dp = (int16_t)dp;
    _dm = (int16_t)dm;
    _dpu = (int16_t)dpu;
    return true;
}

bool CH32RVSerialSoftUSB::begin(uint16_t vid, uint16_t pid)
{
    end();
#if defined(PIN_USB_DP) && defined(PIN_USB_DM)
    if (_dp < 0) {
        setPins(PIN_USB_DP, PIN_USB_DM);           /* the board's own USB lines */
    }
#endif
    if (_dp < 0) {
        log_e("SerialSoftUSB: no D+ / D- pins: setPins(dp, dm) first");
        return false;
    }
    SuState &st = ch32rv_su_st;
    const uint32_t dpb = 1u << CH32RV_PIN_BIT(_dp), dmb = 1u << CH32RV_PIN_BIT(_dm);
    st.port = CH32RV_GPIO_BASE(CH32RV_PIN_PORT(_dm));
    st.m_dm = dmb;
    st.m_both = dpb | dmb;
    st.b_j = dmb | (dpb << 16);                    /* low speed J: D- high, D+ low */
    st.b_jk = (dpb | dmb) | ((dpb | dmb) << 16);
    st.b_se0 = (dpb | dmb) << 16;
    const uint32_t f = (0xfu << (CH32RV_PIN_BIT(_dp) * 4u)) | (0xfu << (CH32RV_PIN_BIT(_dm) * 4u));
#ifdef CH32RV_SERIES_CH32V003
    const uint32_t out = 0x2u;                     /* push-pull, 2 MHz (MODE 10) */
#else
    const uint32_t out = 0x1u;                     /* push-pull (V00x: MODE is one bit) */
#endif
    st.cfg_clr = ~f;
    st.cfg_out = (out << (CH32RV_PIN_BIT(_dp) * 4u)) | (out << (CH32RV_PIN_BIT(_dm) * 4u));
    st.cfg_in = (0x4u << (CH32RV_PIN_BIT(_dp) * 4u)) | (0x4u << (CH32RV_PIN_BIT(_dm) * 4u));   /* floating */
    st.exti = dmb;
    dev_desc[8] = (uint8_t)vid;
    dev_desc[9] = (uint8_t)(vid >> 8);
    dev_desc[10] = (uint8_t)pid;
    dev_desc[11] = (uint8_t)(pid >> 8);
    st.in_bufs[0] = &c_in[0];
    st.in_bufs[1] = &c_in[1];
    st.in_bufs[2] = &c_in[2];
    st.trim = (uint8_t)((REG32(0x40021000) >> 3) & 0x1f);
    build(&ch32rv_su_c_ack, PID_ACK, nullptr, 0, false);
    build(&ch32rv_su_c_nak, PID_NAK, nullptr, 0, false);
    build(&ch32rv_su_c_stall, PID_STALL, nullptr, 0, false);
    rx_h = rx_t = tx_h = tx_t = 0;
    posted_n = posted_d = s_bit = fixed = 0;
    last_h = syn = 1;
    dropped = 0;
    frames_in = 0;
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
    return true;
}

void CH32RVSerialSoftUSB::end()
{
    if (ch32rv_su_st.exti) {
        ch32rv_irq_disable(CH32RV_IRQN_EXTI7_0);
        REG32(0x40010400) &= ~ch32rv_su_st.exti;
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
    frames_in = 0;
}

bool CH32RVSerialSoftUSB::connected() const { return host_present(); }

int CH32RVSerialSoftUSB::available() { return (uint8_t)((rx_t - rx_h) & RX_MASK); }

int CH32RVSerialSoftUSB::peek() { return rx_h == rx_t ? -1 : rxq[rx_h]; }

int CH32RVSerialSoftUSB::read()
{
    if (rx_h == rx_t) {
        return -1;
    }
    const uint8_t b = rxq[rx_h];
    rx_h = (uint8_t)((rx_h + 1u) & RX_MASK);
    return b;
}

int CH32RVSerialSoftUSB::availableForWrite() { return (uint8_t)(TX_MASK - ((tx_h - tx_t) & TX_MASK)); }

size_t CH32RVSerialSoftUSB::write(uint8_t b)
{
    for (;;) {
        if (!host_present()) {
            dropped = 1;                           /* no host: dropped, D on the next data frame */
            return 1;
        }
        const uint32_t irq = ch32rv_irq_save();
        const uint8_t next = (uint8_t)((tx_h + 1u) & TX_MASK);
        if (next != tx_t) {
            txq[tx_h] = b;
            tx_h = next;
            ch32rv_irq_restore(irq);
            return 1;
        }
        ch32rv_irq_restore(irq);                   /* full while a host reads: wait, at its pace */
    }
}

size_t CH32RVSerialSoftUSB::write(const uint8_t *buffer, size_t size)
{
    for (size_t i = 0; i < size; i++) {
        write(buffer[i]);
    }
    return size;
}

void CH32RVSerialSoftUSB::flush()
{
    while (host_present() && tx_h != tx_t) {
    }
}

#else   /* not CH32V003 / V00x / M007 at 48 MHz */

bool CH32RVSerialSoftUSB::begin(uint16_t, uint16_t)
{
    log_e("SerialSoftUSB: runs on CH32V003 / V002 / V004 / V005 / V006 / V007 / M007 at 48 MHz only (CPU Clock 48 MHz)");
    return false;
}
bool CH32RVSerialSoftUSB::setPins(int, int, int) { return false; }
void CH32RVSerialSoftUSB::end() {}
bool CH32RVSerialSoftUSB::connected() const { return false; }
int CH32RVSerialSoftUSB::available() { return 0; }
int CH32RVSerialSoftUSB::peek() { return -1; }
int CH32RVSerialSoftUSB::read() { return -1; }
int CH32RVSerialSoftUSB::availableForWrite() { return 0; }
size_t CH32RVSerialSoftUSB::write(uint8_t) { return 0; }
size_t CH32RVSerialSoftUSB::write(const uint8_t *, size_t) { return 0; }
void CH32RVSerialSoftUSB::flush() {}

#endif

CH32RVSerialSoftUSB SerialSoftUSB;
