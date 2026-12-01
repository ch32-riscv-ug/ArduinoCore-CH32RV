/* SerialSoftUSB: the control requests, the HID descriptors and the serial frames (SerialSoftUSB.h). The bus side -
 * receiving, the handshakes and replies, the HSI trim from the keep-alives - is SerialSoftUSB_v003.S. */
#include "SerialSoftUSB.h"

#if defined(CH32RV_SERIES_CH32V003) && F_CPU == 48000000L

#include <ch32rv_priority.h>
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
struct SuState {
    volatile uint8_t addr, in_ready, stall0, sent_ep, in_done, expect, expect_ep, dpend;   // 0..7
    volatile uint8_t dropped_setups, stalls, ntok, ndata, nin, nbad, nka, trim;           // 8..15
    volatile uint16_t rbits, dbits;                                                         // 16, 18
    volatile uint32_t lastka;                                                               // 20
    volatile uint32_t resets;                                                               // 24
    const void *in_bufs[2];                                                                 // 28
    volatile uint32_t raw[4];                                                               // 36
    volatile uint32_t draw[4];                                                              // 52: a SETUP's DATA
    volatile uint32_t oraw[4];                                                              // 68: an OUT's DATA
    volatile uint32_t teop;                                                                 // 84
    volatile uint16_t obits;                                                                // 88
    volatile uint8_t opend, pad;                                                            // 90
};
static_assert(offsetof(SuState, rbits) == 16 && offsetof(SuState, lastka) == 20 && offsetof(SuState, in_bufs) == 28 &&
              offsetof(SuState, raw) == 36 && offsetof(SuState, draw) == 52 && offsetof(SuState, oraw) == 68 &&
              offsetof(SuState, teop) == 84 && offsetof(SuState, obits) == 88 && offsetof(SuState, opend) == 90,
              "SerialSoftUSB_v003.S's offsets");

extern "C" {
SuState ch32rv_su_st;
Small ch32rv_su_c_ack, ch32rv_su_c_nak, ch32rv_su_c_stall;
void EXTI7_0_IRQHandler(void);
void ch32rv_su_bus_reset(void)
{
    ch32rv_su_st.addr = 0;
    ch32rv_su_st.expect = 0;
    ch32rv_su_st.in_ready = 0;
    ch32rv_su_st.stall0 = 0;
    ch32rv_su_st.sent_ep = 0;
    ch32rv_su_st.resets++;
}
}

namespace {

Cells c_in0;

__attribute__((noinline)) uint16_t crc16(const uint8_t *p, int n)
{
    uint16_t crc = 0xffff;
    while (n--) {
        crc ^= *p++;
        for (int i = 0; i < 8; i++) {
            crc = (crc & 1) ? (uint16_t)((crc >> 1) ^ 0xa001) : (uint16_t)(crc >> 1);
        }
    }
    return (uint16_t)~crc;
}

/* SYNC, PID, data and CRC to NRZI cells with bit stuffing. */
template <class C> __attribute__((noinline)) void build(C *c, uint8_t pid, const uint8_t *d, int n, bool data)
{
    uint8_t bytes[12];
    int nb = 0;
    bytes[nb++] = 0x80;
    bytes[nb++] = pid;
    for (int i = 0; i < n; i++) {
        bytes[nb++] = d[i];
    }
    if (data) {
        const uint16_t crc = crc16(d, n);
        bytes[nb++] = (uint8_t)crc;
        bytes[nb++] = (uint8_t)(crc >> 8);
    }
    uint8_t level = 0, ones = 0;
    unsigned cnt = 0;
    for (auto &w : c->w) {
        w = 0;
    }
    auto put = [&](uint8_t lv) {
        c->w[cnt / 31] |= (uint32_t)lv << (cnt % 31);
        cnt++;
    };
    for (int i = 0; i < nb; i++) {
        for (int b = 0; b < 8; b++) {
            if ((bytes[i] >> b) & 1) {
                ones++;
            } else {
                level ^= 1;
                ones = 0;
            }
            put(level);
            if (ones == 6) {
                level ^= 1;
                ones = 0;
                put(level);
            }
        }
    }
    for (unsigned k = 0; k <= cnt / 31 && k < sizeof c->w / 4; k++) {
        c->w[k] |= 1u << (cnt - 31 * k < 31 ? cnt - 31 * k : 31);
    }
    c->n = cnt;
}

/* NRZI bits (1 = no change) from PID bit 0 on, to bytes: stuffed bits dropped (the SYNC ends with a 1). */
int unstuff(const volatile uint32_t *w, int nbits, uint8_t *out, int max)
{
    int ones = 1, nb = 0, n = 0;
    uint8_t cur = 0;
    for (int i = 0; i < nbits; i++) {
        const uint8_t bit = (w[i >> 5] >> (i & 31)) & 1;
        if (ones == 6) {
            ones = 0;
            continue;
        }
        ones = bit ? ones + 1 : 0;
        cur |= (uint8_t)(bit << nb);
        if (++nb == 8) {
            if (n < max) {
                out[n++] = cur;
            }
            cur = 0;
            nb = 0;
        }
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
uint8_t frame[64];                 /* the device's frame a GET sends */
uint8_t set_frame[64];             /* a SET's frame being collected: apart, as a GET's SETUP may be handled before a SET's last OUT */
uint8_t frame_in = 0xff;           /* bytes of a SET collected; 0xff: none expected */
uint8_t rxq[CH32RV_SOFTUSB_RX_BUFFER_SIZE], txq[CH32RV_SOFTUSB_TX_BUFFER_SIZE];
volatile uint8_t rx_h, rx_t, tx_h, tx_t;
uint8_t posted_n, s_bit, last_h = 1, syn = 1, posted_d, fixed;
volatile uint8_t dropped;
volatile uint32_t set_ms, frames_in;
uint8_t boot_request;

/* A software reset into the BOOT area with 0xB007B007 left at 0x20000780: the bootloader built for the UIAPduino
 * (rv003usb's, with that check; docs) stays on it, and clears it. The factory one, which stays only on a RESET-pin
 * reset, starts this application again. D- is held low first, so the host sees a detach. */
[[noreturn]] void reboot_to_bootloader()
{
    noInterrupts();
    REG32(0x40010400) &= ~(1u << 4);               /* EXTI line 4 off */
    REG32(0x40011400) = (REG32(0x40011400) & ~(0xfu << 16)) | (0x3u << 16);   /* PD4 push-pull */
    REG32(0x40011410) = 1u << (4 + 16);            /* PD4 low */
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

/* The acknowledged frame's bytes go; the next frame is fixed at the next GET (fix_frame()), not now: what the sketch
 * writes during the host's poll goes with it. Fixed at the acknowledgement, an echo that writes a byte at a time
 * fell into posting one or two bytes a frame - 133 B/s, 2 runs of about 10 (2026-12-02). */
void post_next()
{
    tx_t = (uint8_t)((tx_t + posted_n) & TX_MASK);
    posted_n = 0;
    fixed = 0;
}

/* The frame a GET sends, fixed by the first GET after an acknowledgement and the same until the next. */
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

void take_frame(const uint8_t *f)
{
    if (f[1] > PAYLOAD || crc16(f, 62) != (uint16_t)(f[62] | (f[63] << 8))) {
        return;                                    /* dropped: our A does not move, the host sends it again */
    }
    frames_in++;
    set_ms = millis();
    if ((f[0] & 0x04u) && f[1] >= 1 && f[3] == 'B') {
        boot_request = 1;                          /* CMD 'B': to the bootloader once this SET's status stage is done */
        return;
    }
    if (((f[0] >> 4) & 1u) == s_bit) {
        s_bit ^= 1u;
        syn = 0;
        post_next();
    }
    const uint8_t hs = (uint8_t)((f[0] >> 5) & 1u), n = f[1];
    if (n && hs != last_h && rx_room() >= n) {     /* the host sends no more than the room it was told */
        uint8_t t = rx_t;
        for (uint8_t i = 0; i < n; i++) {
            rxq[t] = f[3 + i];
            t = (uint8_t)((t + 1u) & RX_MASK);
        }
        rx_t = t;
        last_h = hs;
    }
}

void make_frame()
{
    fix_frame();
    for (auto &b : frame) {
        b = 0;
    }
    frame[0] = (uint8_t)((posted_d ? 0x40u : 0u) | (s_bit << 5) | (last_h << 4) | (syn ? 0x08u : 0u));
    frame[1] = posted_n;
    const uint8_t room = rx_room();
    frame[2] = room > PAYLOAD ? PAYLOAD : room;
    for (uint8_t i = 0; i < posted_n; i++) {
        frame[3 + i] = txq[(tx_t + i) & TX_MASK];
    }
    const uint16_t c = crc16(frame, 62);
    frame[62] = (uint8_t)c;
    frame[63] = (uint8_t)(c >> 8);
}

bool host_present()
{
    const uint32_t at = set_ms;                    /* before millis(): a SET taken meanwhile cannot make it negative */
    return frames_in && (uint32_t)(millis() - at) < CH32RV_SOFTUSB_PRESENT_MS;
}

/* ---- control transfers (the software interrupt, below the USB one) ---- */
const uint8_t *ctl_p;
uint16_t ctl_left;
bool ctl_zlp_end, ctl_status_only;
uint8_t ctl_toggle, pending_addr, config, out_pid;

/* The reply goes up unless a newer SETUP came while it was made: that one's reply is next. */
void arm_in0()
{
    const uint32_t irq = ch32rv_irq_save();   /* the handler's own state back after, not MIE set */
    if (!ch32rv_su_st.dpend) {
        ch32rv_su_st.in_ready |= 1;
    }
    ch32rv_irq_restore(irq);
}

void ep0_send_chunk()
{
    const uint8_t n = ctl_left > 8 ? 8 : (uint8_t)ctl_left;
    build(&c_in0, ctl_toggle ? PID_DATA1 : PID_DATA0, ctl_p, n, true);
    ctl_p += n;
    ctl_left -= n;
    ctl_toggle ^= 1;
    arm_in0();
}

void ep0_reply(const uint8_t *p, uint16_t len, uint16_t wlen)
{
    if (len > wlen) {
        len = wlen;
    }
    ctl_p = p;
    ctl_left = len;
    ctl_zlp_end = len < wlen && (len % 8) == 0;
    ctl_toggle = 1;
    ctl_status_only = false;
    ep0_send_chunk();
}

void ep0_status_in()
{
    build(&c_in0, PID_DATA1, nullptr, 0, true);
    ctl_left = 0;
    ctl_zlp_end = false;
    ctl_status_only = true;
    arm_in0();
}

void handle_setup(const uint8_t *s)
{
    const uint8_t type = s[0], req = s[1];
    const uint16_t value = (uint16_t)(s[2] | (s[3] << 8)), wlen = (uint16_t)(s[6] | (s[7] << 8));
    if (boot_request) {
        reboot_to_bootloader();                    /* the CMD 'B' SET's status ACK was lost: the host has moved on */
    }
    pending_addr = 0;
    out_pid = PID_DATA1;                           /* a data stage begins with DATA1 */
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
        return ep0_reply(frame, sizeof frame, wlen);
    } else if (type == 0x21 && req == 0x09 && (value >> 8) == 3) {
        frame_in = 0;                              /* SET_REPORT(feature): its data stage follows */
        return ep0_status_in();
    } else if (type == 0x21 && (req == 0x0a || req == 0x09)) {
        return ep0_status_in();                    /* SET_IDLE, other SET_REPORTs */
    }
    const uint32_t irq = ch32rv_irq_save();   /* the handler's own state back after, not MIE set */
    if (!ch32rv_su_st.dpend) {
        ch32rv_su_st.stall0 = 1;
    }
    ch32rv_irq_restore(irq);
}

}  // namespace

extern "C" CH32RV_INTERRUPT void SW_Handler(void)
{
    SuState &st = ch32rv_su_st;
    while (st.dpend) {                             /* a SETUP's DATA (again if a newer one came meanwhile) */
        /* Taken with the USB interrupt held off: a newer SETUP overwrites one not yet taken. */
        uint32_t raw[4];
        const uint32_t irq = ch32rv_irq_save();   /* the handler's own state back after, not MIE set */
        for (int i = 0; i < 4; i++) {
            raw[i] = st.draw[i];
        }
        const int bits = st.dbits;
        st.dpend = 0;
        ch32rv_irq_restore(irq);
        uint8_t b[12];
        const int n = unstuff(raw, bits, b, sizeof b);
        if (n == 11 && crc16(b + 1, 8) == (uint16_t)(b[9] | (b[10] << 8))) {
            handle_setup(b + 1);
        }
    }
    if (st.opend) {                                /* an OUT's DATA: SET_REPORT's */
        uint8_t b[12];
        const int n = unstuff(st.oraw, st.obits, b, sizeof b);
        st.opend = 0;
        if (n >= 3 && crc16(b + 1, n - 3) == (uint16_t)(b[n - 2] | (b[n - 1] << 8)) && b[0] == out_pid) {
            out_pid = out_pid == PID_DATA1 ? PID_DATA0 : PID_DATA1;   /* another with the old one: sent again */
            if (n == 11 && frame_in < sizeof set_frame) {
                for (int i = 0; i < 8; i++) {
                    set_frame[frame_in + i] = b[1 + i];
                }
                frame_in = (uint8_t)(frame_in + 8);
                if (frame_in >= sizeof set_frame) {
                    frame_in = 0xff;
                    take_frame(set_frame);
                }
            }
        }
    }
    if (st.in_done & 1) {
        st.in_done &= (uint8_t)~1u;
        if (ctl_status_only && pending_addr) {
            st.addr = pending_addr;
            pending_addr = 0;
        }
        if (ctl_status_only && boot_request) {
            reboot_to_bootloader();
        }
        if (ctl_left || ctl_zlp_end) {
            if (!ctl_left) {
                ctl_zlp_end = false;
            }
            ep0_send_chunk();
        }
    }
}

bool CH32RVSerialSoftUSB::begin(uint16_t vid, uint16_t pid)
{
    end();
    dev_desc[8] = (uint8_t)vid;
    dev_desc[9] = (uint8_t)(vid >> 8);
    dev_desc[10] = (uint8_t)pid;
    dev_desc[11] = (uint8_t)(pid >> 8);
    ch32rv_su_st.in_bufs[0] = &c_in0;
    ch32rv_su_st.in_bufs[1] = &c_in0;            /* EP1 IN: never ready, NAKed */
    ch32rv_su_st.trim = (uint8_t)((REG32(0x40021000) >> 3) & 0x1f);
    build(&ch32rv_su_c_ack, PID_ACK, nullptr, 0, false);
    build(&ch32rv_su_c_nak, PID_NAK, nullptr, 0, false);
    build(&ch32rv_su_c_stall, PID_STALL, nullptr, 0, false);
    rx_h = rx_t = tx_h = tx_t = 0;
    posted_n = posted_d = s_bit = fixed = 0;
    last_h = syn = 1;
    dropped = 0;
    frames_in = 0;
    REG32(0x40021018) |= (1u << 0) | (1u << 5);  /* AFIO, GPIOD */
    pinMode(PD3, INPUT);
    pinMode(PD4, OUTPUT);                          /* detached: D- held low, then let go */
    digitalWrite(PD4, LOW);
    delay(300);
    REG32(0x40010008) = (REG32(0x40010008) & ~(3u << 8)) | (3u << 8);   /* EXTI line 4: port D */
    REG32(0x4001040C) |= 1u << 4;                  /* falling edge */
    ch32rv_irq_set_priority(CH32RV_IRQN_CORE_SYSTICK, CH32RV_IRQ_PRIORITY(1));
    ch32rv_irq_set_priority(CH32RV_IRQN_USART1, CH32RV_IRQ_PRIORITY(1));
    ch32rv_irq_set_priority(CH32RV_IRQN_SW, CH32RV_IRQ_PRIORITY(1));
    ch32rv_irq_set_priority(CH32RV_IRQN_EXTI7_0, CH32RV_IRQ_PRIORITY(0));
    ch32rv_irq_enable(CH32RV_IRQN_SW);
    pinMode(PD4, INPUT);
    REG32(0x40010414) = 1u << 4;
    REG32(0x40010400) |= 1u << 4;
    ch32rv_irq_enable(CH32RV_IRQN_EXTI7_0);
    return true;
}

void CH32RVSerialSoftUSB::end()
{
    ch32rv_irq_disable(CH32RV_IRQN_EXTI7_0);
    REG32(0x40010400) &= ~(1u << 4);
    pinMode(PD4, OUTPUT);                          /* detached */
    digitalWrite(PD4, LOW);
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

#else   /* not a CH32V003 at 48 MHz */

bool CH32RVSerialSoftUSB::begin(uint16_t, uint16_t)
{
    log_e("SerialSoftUSB: runs on a CH32V003 at 48 MHz only (CPU Clock 48 MHz)");
    return false;
}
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
