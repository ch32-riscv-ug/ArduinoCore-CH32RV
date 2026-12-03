/* SerialSoftUSB: the control requests, the HID descriptors and the serial frames (SerialSoftUSB.h). The bus side -
 * receiving, the handshakes and replies, the HSI trim from the keep-alives - is SerialSoftUSB_v003.S. */
#include "SerialSoftUSB.h"
#include "internal/softusb_config.h"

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
#define STK_CNT (*(volatile uint32_t *)0xE000F008u)   /* SysTick's count (the handler's STK) */

}  // namespace

/* A packet to send (ch32rv_su_tx): its bytes from the SYNC, 3 a word LSB first with a 1 above the last bit, then a
 * 0 word. A DATA packet's 12 bytes take 4 words, a handshake's 2 bytes 1. */
struct TxPacket { uint32_t w[5]; };
struct TxShort { uint32_t w[2]; };
static_assert(sizeof(TxPacket) == 20, "SerialSoftUSB_v003.S");

/* The state the assembly shares (its ST_* offsets). */
static_assert(CH32RV_SOFTUSB_IN_SLOTS >= 1 && CH32RV_SOFTUSB_IN_SLOTS <= 3, "CH32RV_SOFTUSB_IN_SLOTS: 1 to 3");
static_assert((CH32RV_SOFTUSB_OUT_SLOTS & (CH32RV_SOFTUSB_OUT_SLOTS - 1)) == 0 && CH32RV_SOFTUSB_OUT_SLOTS <= 4,
              "the OUT ring's slot is its count's low bits: 1, 2 or 4");
struct OutSlot { uint32_t raw[4]; uint16_t bits; uint8_t seq, pad; };
struct SuState {
    volatile uint8_t addr, in_rdy, stall0, sent_ep, in_done, expect, expect_ep, dpend;      // 0..7
    volatile uint8_t tog, oh, ot, in_cur, seq, dseq, nbad, trim;                           // 8..15
    volatile uint16_t rbits, dbits;                                                         // 16, 18
    volatile uint32_t lastka;                                                               // 20
    volatile uint32_t resets;                                                               // 24
    volatile uint32_t raw[4];                                                               // 28
    volatile uint32_t draw[4];                                                              // 44: a SETUP's DATA
    volatile uint32_t teop;                                                                 // 60
    volatile uint8_t nka, pad[3];                                                           // 64
    volatile OutSlot ring[CH32RV_SOFTUSB_OUT_SLOTS];                                        // 68: OUT DATA, in order
    /* the pins (begin()): the GPIO port's base, INDR masks (D-'s is its EXTI line too: the line is the pin's bit),
     * BSHR words, CFGLR fields */
    uint32_t port, m_dm, m_both, b_j, cfg_in;
};
static_assert(offsetof(SuState, rbits) == 16 && offsetof(SuState, lastka) == 20 && offsetof(SuState, raw) == 28 &&
              offsetof(SuState, draw) == 44 && offsetof(SuState, teop) == 60 && offsetof(SuState, nka) == 64 &&
              offsetof(SuState, ring) == 68 && sizeof(OutSlot) == 20 &&
              offsetof(SuState, port) == 68 + 20 * CH32RV_SOFTUSB_OUT_SLOTS &&
              offsetof(SuState, cfg_in) == offsetof(SuState, port) + 16,
              "SerialSoftUSB_v003.S's offsets");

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


/* x * 5 by a shift and an add: RV32EC has no multiply, and the compiler folds a plain (x << 2) + x back into a call
 * to __mulsi3 (about 100 cycles) - the barrier keeps the shift. */
inline uint32_t times5(uint32_t x)
{
    uint32_t y = x << 2;
    __asm__("" : "+r"(y));
    return y + x;
}
uint32_t *slot_words(uint8_t i) { return (uint32_t *)((uint8_t *)ch32rv_su_c_in + (times5(i) << 2)); }   /* (no multiply) */

/* CRC-16/USB a byte at a time: a byte table (512 bytes of flash). The task makes a chunk's CRC and the frame's as
 * the bytes go into the slot, while the host's next IN is on its way. */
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
inline uint16_t crc_byte(uint16_t crc, uint8_t b)
{
    return (uint16_t)((crc >> 8) ^ crc_tab[(uint8_t)(crc ^ b)]);
}
__attribute__((noinline)) uint16_t crc16(const uint8_t *p, int n)
{
    uint16_t crc = 0xffff;
    while (n--) {
        crc = crc_byte(crc, *p++);
    }
    return (uint16_t)~crc;
}

/* ch32rv_su_tx's words: 3 bytes each from the SYNC, LSB first, a 1 above the last bit, then a 0 word. The NRZI and the
 * bit stuffing are done as the cells go out. */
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

/* The received words (the handler dropped the stuffed bits as they came) to bytes, the PID first. */
int unstuff(const volatile uint32_t *w, int nbits, uint8_t *out, int max)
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

/* ---- descriptors ---- */
/* In flash; the VID and PID (bytes 8 to 11) begin() was given are put in as the chunk that holds them is made. */
const uint8_t dev_desc[18] = {18, 1, 0x10, 0x01, 0, 0, 0, 8, 0x09, 0x12, 0x01, 0x00, 0x00, 0x01, 1, 2, 0, 1};
uint16_t dev_vid = 0x1209, dev_pid = 0x0001;
const uint8_t hid_report[] = {
    0x06, 0x32, 0xff, 0x09, 0x52, 0xa1, 0x01,   /* usage page 0xFF32 ("CH32"), usage 0x52 ("R"): the ch32rv serial.
                                                 * Keep 06 32 ff 09 52 as these bytes, in this order: ch32rv finds the
                                                 * device by them (no fixed VID:PID), its udev rule too */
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
uint8_t frame_hdr, frame_room;     /* the posted frame, made chunk by chunk as it goes (pack_frame()) */
uint16_t frame_crc;
volatile uint8_t dropped;
volatile uint32_t set_stk, frames_in;   /* SysTick (cycles) at the last frame taken: the host's presence */
uint8_t boot_request;
uint32_t get_raw[CH32RV_SOFTUSB_GET_BITS ? 4 : 1];   /* the GET_REPORT(feature) SETUP's bits, as the handler took them */
uint16_t get_bits = 0xffffu;
uint8_t get_setup[CH32RV_SOFTUSB_GET_BITS ? 8 : 1];

/* A software reset into the BOOT area with 0xB007B007 left at 0x20000780: the bootloader built for the UIAPduino
 * (rv003usb's, with that check; docs) stays on it, and clears it. The factory one, which stays only on a RESET-pin
 * reset, starts this application again. D- is held low first, so the host sees a detach. */
[[noreturn]] void reboot_to_bootloader()
{
    noInterrupts();
    REG32(0x40010400) &= ~ch32rv_su_st.m_dm;       /* EXTI_INTENR: D-'s line off */
    const uint32_t one = ch32rv_su_st.cfg_in >> 2;  /* 1 in each pin's CFGLR field */
#ifdef CH32RV_SERIES_CH32V003
    const uint32_t out = one << 1;                 /* push-pull, 2 MHz (MODE 10) */
#else
    const uint32_t out = one;                      /* push-pull (V00x: MODE is one bit) */
#endif
    REG32(ch32rv_su_st.port) = (REG32(ch32rv_su_st.port) & ~((one << 4) - one)) | out;
    REG32(ch32rv_su_st.port + 0x10u) = ch32rv_su_st.m_both << 16;   /* both low: the host sees a detach */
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
    if (frame_in >= 3 && frame_in <= 62 - 8) {
        /* payload only (chunks 1 to 6): the CRC and the bytes past rx_t */
        uint16_t c = in_crc;
        const uint8_t k0 = (uint8_t)(frame_in - 3u), room = in_room, rt = rx_t;
        for (uint8_t i = 0; i < 8; i++) {
            const uint8_t v = b8[i], k = (uint8_t)(k0 + i);
            c = crc_byte(c, v);
            if (k < room) {
                rxq[(uint8_t)(rt + k) & RX_MASK] = v;
            }
        }
        in_crc = c;
        frame_in = (uint8_t)(frame_in + 8);
        return;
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
    set_stk = STK_CNT;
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

/* An 8-byte DATA packet's 12 bytes from the SYNC as 4 full words, its CRC given. */
inline void pack_words(uint32_t *w, uint8_t pid, const uint8_t *b, uint16_t c)
{
    const uint32_t end = 1u << 24;
    w[0] = 0x80u | ((uint32_t)pid << 8) | ((uint32_t)b[0] << 16) | end;
    w[1] = b[1] | ((uint32_t)b[2] << 8) | ((uint32_t)b[3] << 16) | end;
    w[2] = b[4] | ((uint32_t)b[5] << 8) | ((uint32_t)b[6] << 16) | end;
    w[3] = b[7] | ((uint32_t)(c & 0xffu) << 8) | ((uint32_t)(c >> 8) << 16) | end;
    w[4] = 0;
}

/* A chunk of the posted frame into a slot: its header, the queued bytes in place (they stay until acknowledged),
 * zeros, the frame's CRC; then the chunk's own CRC, and the 12 bytes from the SYNC as 4 full words. */
__attribute__((noinline)) void pack_frame(uint32_t *w, uint8_t pid, uint8_t off, uint8_t n)
{
    uint8_t b[8];
    const uint8_t pn = posted_n, tt = tx_t;
    if (n == 8 && off >= 3 && off + 8 <= 62) {
        /* payload only (chunks 1 to 6): one pass, both CRCs - the task has about 1000 cycles between two INs (the
         * handler holds the CPU for the token, the DATA and the ACK). The registers are 32 bits wide: a 16-bit CRC
         * kept in them needs no masking (x >> 8 of it is a byte, the table's words are 16 bits). */
        uint32_t fc = frame_crc, c = 0xffffu;
        const uint8_t k0 = (uint8_t)(off - 3u);
        const uint32_t have = pn > k0 ? (uint32_t)(pn - k0) : 0u;
        const uint32_t from = (uint32_t)(tt + k0);
        for (uint32_t i = 0; i < 8u; i++) {
            const uint32_t v = i < have ? txq[(from + i) & TX_MASK] : 0u;
            fc = (fc >> 8) ^ crc_tab[(fc ^ v) & 0xffu];
            c = (c >> 8) ^ crc_tab[(c ^ v) & 0xffu];
            b[i] = (uint8_t)v;
        }
        frame_crc = (uint16_t)fc;
        pack_words(w, pid, b, (uint16_t)~c);
        return;
    }
    if (n == 8 && off == 0) {
        /* the first chunk, which the host's first IN asks for about 20 us after the SETUP: the header and the first 5
         * bytes. The frame's CRC and the chunk's both start at 0xffff over the same 8 bytes: one pass. */
        b[0] = frame_hdr;
        b[1] = pn;
        b[2] = frame_room;
        const uint32_t have = pn < 5u ? pn : 5u;
        for (uint32_t i = 0; i < 5u; i++) {
            b[3 + i] = i < have ? txq[(uint32_t)(tt + i) & TX_MASK] : 0u;
        }
        uint32_t c = 0xffffu;
        for (uint32_t i = 0; i < 8u; i++) {
            c = (c >> 8) ^ crc_tab[(c ^ b[i]) & 0xffu];
        }
        frame_crc = (uint16_t)c;
        pack_words(w, pid, b, (uint16_t)~c);
        return;
    }
    for (uint8_t i = 0; i < n; i++) {
        const uint8_t idx = (uint8_t)(off + i), k = (uint8_t)(idx - 3u);
        b[i] = idx < 3 ? (idx == 0 ? frame_hdr : idx == 1 ? pn : frame_room)
                       : (k < pn ? txq[(uint8_t)(tt + k) & TX_MASK] : 0u);
    }
    uint16_t fc = frame_crc;
    const uint8_t m = (uint8_t)(off + n > 62 ? 62 - off : n);
    for (uint8_t i = 0; i < m; i++) {
        fc = crc_byte(fc, b[i]);
    }
    frame_crc = fc;
    if (m < n) {
        b[m] = (uint8_t)~fc;                       /* bytes 62 and 63: the frame's CRC */
        if (m + 1 < n) {
            b[m + 1] = (uint8_t)(~fc >> 8);
        }
    }
    if (n != 8) {
        pack(w, pid, b, n, true);
        return;
    }
    uint16_t c = 0xffff;
    for (uint8_t i = 0; i < 8; i++) {
        c = crc_byte(c, b[i]);
    }
    pack_words(w, pid, b, (uint16_t)~c);
}

void make_frame()
{
    fix_frame();
    frame_hdr = (uint8_t)((posted_d ? 0x40u : 0u) | (s_bit << 5) | (last_h << 4) | (syn ? 0x08u : 0u));
    const uint8_t room = rx_room();
    frame_room = room > PAYLOAD ? PAYLOAD : room;
    frame_crc = 0xffff;                            /* accumulated as the chunks are made (fill_slots()) */
}

/* SysTick counts the CPU clock here (48 MHz; the handler times the bits with it): one register read a call, where
 * millis() was the most of what a write() cost besides the queue. */
bool host_present()
{
    const uint32_t at = set_stk;                   /* before the count: a SET taken meanwhile cannot make it negative */
    return frames_in && (uint32_t)(STK_CNT - at) < (uint32_t)(F_CPU / 1000u * CH32RV_SOFTUSB_PRESENT_MS);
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
        uint32_t *const w = slot_words(ctl_slot);
        ch32rv_irq_restore(irq);
        if (stale || busy) {
            return;
        }
        const uint8_t pid = ctl_toggle ? PID_DATA1 : PID_DATA0;
        uint8_t n = 0;
        if (!ctl_status_only) {
            n = ctl_left > 8 ? 8 : (uint8_t)ctl_left;
            if (ctl_frame) {
                pack_frame(w, pid, (uint8_t)ctl_off, n);
            } else if (ctl_p == dev_desc && ctl_off < 12 && ctl_off + n > 8) {
                uint8_t b[8];                      /* the device descriptor's idVendor and idProduct (bytes 8 to 11) */
                const uint8_t ids[4] = {(uint8_t)dev_vid, (uint8_t)(dev_vid >> 8), (uint8_t)dev_pid,
                                        (uint8_t)(dev_pid >> 8)};
                for (uint8_t i = 0; i < n; i++) {
                    const uint16_t k = (uint16_t)(ctl_off + i);
                    b[i] = k >= 8 && k < 12 ? ids[k - 8] : dev_desc[k];
                }
                pack(w, pid, b, n, true);
            } else {
                pack(w, pid, ctl_p + ctl_off, n, true);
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
    uint32_t raw[4];                               /* the bytes as they came (the handler unstuffed them), PID first */
    for (int i = 0; i < 4; i++) {
        raw[i] = o.raw[i];
    }
    const int bits = o.bits;
    if (bits >> 3 == 11 && frame_in < 64) {        /* a frame's 8 bytes: its own CRC-16 covers them */
        frame_chunk((const uint8_t *)raw + 1);
        return;
    }
    uint8_t b[12];
    const int n = unstuff(raw, bits, b, sizeof b);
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
        const volatile OutSlot &o = *(const volatile OutSlot *)((const volatile uint8_t *)st.ring +
                                                                (times5(ot & (CH32RV_SOFTUSB_OUT_SLOTS - 1u)) << 2));
        if (ot != st.oh && o.seq == cur_seq) {
            take_out(o);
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
            /* The host's GET of the posted frame comes again and again, the same bits each time (its CRC with them):
             * known bits skip the unpacking and the CRC, and the first chunk is ready for the host's first IN about
             * 20 us after the SETUP. */
            if (CH32RV_SOFTUSB_GET_BITS && bits == get_bits && raw[0] == get_raw[0] && raw[1] == get_raw[1] &&
                raw[2] == get_raw[2] && raw[3] == get_raw[3]) {
                handle_setup(get_setup);
                continue;
            }
            uint8_t b[12];
            const int n = unstuff(raw, bits, b, sizeof b);
            if (n == 11 && crc16(b + 1, 8) == (uint16_t)(b[9] | (b[10] << 8))) {
                if (CH32RV_SOFTUSB_GET_BITS && b[1] == 0xa1 && b[2] == 0x01 && b[4] == 3 &&
                    (b[7] | (b[8] << 8)) >= 64) {                     /* GET_REPORT(feature) */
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
                 * at once and is asked again. Left NAKed, Windows waited out its 5 s timeout (35 of 3931 SETUPs with
                 * a bad CRC on a user's PC, none on the bench; 2026-12-03). */
                ctl_more = false;
                const uint32_t irq2 = ch32rv_irq_save();
                if (!st.dpend && st.seq == cur_seq) {
                    st.stall0 = 1;
                }
                ch32rv_irq_restore(irq2);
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
    st.cfg_in = (0x4u << (CH32RV_PIN_BIT(_dp) * 4u)) | (0x4u << (CH32RV_PIN_BIT(_dm) * 4u));   /* floating */
    dev_vid = vid;
    dev_pid = pid;
    st.trim = (uint8_t)((REG32(0x40021000) >> 3) & 0x1f);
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
    if (ch32rv_su_st.m_dm) {
        ch32rv_irq_disable(CH32RV_IRQN_EXTI7_0);
        REG32(0x40010400) &= ~ch32rv_su_st.m_dm;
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

size_t CH32RVSerialSoftUSB::read(uint8_t *buffer, size_t size)
{
    uint8_t h = rx_h;
    const uint8_t t = rx_t;
    size_t n = 0;
    while (n < size && h != t) {
        buffer[n++] = rxq[h];
        h = (uint8_t)((h + 1u) & RX_MASK);
    }
    rx_h = h;
    return n;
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
    size_t done = 0;
    while (done < size) {
        if (!host_present()) {
            dropped = 1;                           /* no host: the rest dropped, D on the next data frame */
            return size;
        }
        /* As many as fit, interrupts left on: the bytes go past tx_h, which the task does not read until the one
         * store below moves it (a byte: whole). Masked for the copy, 59 bytes kept the USB interrupt off for about
         * 12 us - longer than a SYNC. */
        uint8_t h = tx_h;
        const uint8_t t = tx_t;
        while (done < size && (uint8_t)((h + 1u) & TX_MASK) != t) {
            txq[h] = buffer[done++];
            h = (uint8_t)((h + 1u) & TX_MASK);
        }
        __asm__ volatile("" ::: "memory");      /* the bytes before the index */
        tx_h = h;                                  /* full while a host reads: wait, at its pace */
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
size_t CH32RVSerialSoftUSB::read(uint8_t *, size_t) { return 0; }
int CH32RVSerialSoftUSB::availableForWrite() { return 0; }
size_t CH32RVSerialSoftUSB::write(uint8_t) { return 0; }
size_t CH32RVSerialSoftUSB::write(const uint8_t *, size_t) { return 0; }
void CH32RVSerialSoftUSB::flush() {}

#endif

CH32RVSerialSoftUSB SerialSoftUSB;
