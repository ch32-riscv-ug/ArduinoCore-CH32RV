/* SerialSoftUSB: the HID serial function - its descriptors, its requests and the serial frames (SerialSoftUSB.h).
 * The device's side (EP0, the standard requests) is CH32RVSoftUsbDevice.cpp, the bus CH32RVSoftUsbDevice_v003.S. */
#include "SerialSoftUSB.h"
#include "internal/softusb_config.h"

#ifdef CH32RV_SOFTUSB_SUPPORTED

#include "internal/softusb_internal.h"

using namespace ch32rv_softusb;

namespace {

constexpr uint8_t RX_MASK = CH32RV_SOFTUSB_RX_BUFFER_SIZE - 1u, TX_MASK = CH32RV_SOFTUSB_TX_BUFFER_SIZE - 1u;
static_assert((CH32RV_SOFTUSB_RX_BUFFER_SIZE & RX_MASK) == 0 && CH32RV_SOFTUSB_RX_BUFFER_SIZE <= 128, "a power of two");
static_assert((CH32RV_SOFTUSB_TX_BUFFER_SIZE & TX_MASK) == 0 && CH32RV_SOFTUSB_TX_BUFFER_SIZE <= 128, "a power of two");
constexpr uint8_t PAYLOAD = 59;

const uint8_t hid_report[] = {
    0x06, 0x32, 0xff, 0x09, 0x52, 0xa1, 0x01,   /* usage page 0xFF32 ("CH32"), usage 0x52 ("R"): the ch32rv serial.
                                                 * Keep 06 32 ff 09 52 as these bytes, in this order: ch32rv finds the
                                                 * device by them (no fixed VID:PID), its udev rule too */
    0x15, 0x00, 0x26, 0xff, 0x00, 0x75, 0x08,
    0x95, 0x08, 0x09, 0x02, 0x81, 0x02,         /* an 8-byte input (the interrupt endpoint HID asks for; never sent) */
    0x95, 0x40, 0x09, 0x04, 0xb1, 0x02,         /* the 64-byte feature report: the frames */
    0xc0};
/* The interface (its number put in by the device), the HID descriptor and the interrupt IN endpoint. */
const uint8_t itf_desc[25] = {
    9, 4, 0, 0, 1, 3, 0, 0, 0,
    9, 0x21, 0x11, 0x01, 0, 1, 0x22, sizeof hid_report, 0,
    7, 5, 0x81, 3, 8, 0, 10};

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
    set_stk = CH32RV_SU_STK_CNT;
    if ((f0 & 0x04u) && n >= 1 && in_first == 'B') {
        SerialSoftUSB.device().rebootToBootloaderAfterThisRequest();   /* CMD 'B': once this SET's status stage is done */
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
    frame_crc = 0xffff;                            /* accumulated as the chunks are made (pack_frame()) */
}

/* SysTick counts the CPU clock here (48 MHz; the handler times the bits with it): one register read a call, where
 * millis() was the most of what a write() cost besides the queue. */
bool host_present()
{
    const uint32_t at = set_stk;                   /* before the count: a SET taken meanwhile cannot make it negative */
    return frames_in && (uint32_t)(CH32RV_SU_STK_CNT - at) < (uint32_t)(F_CPU / 1000u * CH32RV_SOFTUSB_PRESENT_MS);
}

bool hid_serial_setup(CH32RVSoftUsbDeviceFunction &self, const uint8_t *s)
{
    const uint8_t type = s[0], req = s[1], report_type = s[3];
    frame_in = 0xff;
    if (type == 0xa1 && req == 0x01 && report_type == 3) {
        make_frame();                              /* GET_REPORT(feature): the posted frame */
        SoftUsbDevice.replyStream(self, 64, (uint16_t)(s[6] | (s[7] << 8)));
        return true;
    }
    if (type == 0x21 && req == 0x09 && report_type == 3) {
        frame_in = 0;                              /* SET_REPORT(feature): its data stage follows */
        SoftUsbDevice.statusIn();
        return true;
    }
    if (type == 0x21 && (req == 0x0a || req == 0x09)) {
        SoftUsbDevice.statusIn();                       /* SET_IDLE, other SET_REPORTs */
        return true;
    }
    return false;
}

void hid_serial_out(CH32RVSoftUsbDeviceFunction &, const uint32_t *raw, int bits)
{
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

void hid_serial_pack(CH32RVSoftUsbDeviceFunction &, uint32_t *words, uint8_t pid, uint16_t off, uint8_t n)
{
    pack_frame(words, pid, (uint8_t)off, n);
}

/* The device begins: the queues empty, the frames' numbers as at the start (SYN set). */
void hid_serial_reset(CH32RVSoftUsbDeviceFunction &)
{
    rx_h = rx_t = tx_h = tx_t = 0;
    posted_n = posted_d = s_bit = fixed = 0;
    last_h = syn = 1;
    dropped = 0;
    frames_in = 0;
    frame_in = 0xff;
}

const CH32RVSoftUsbFunctionType hid_serial_type = {
    itf_desc, sizeof itf_desc, 20, hid_report, sizeof hid_report, hid_serial_setup, hid_serial_out, hid_serial_pack,
    hid_serial_reset,
};

}  // namespace

CH32RVSoftUsbDeviceHidSerial::CH32RVSoftUsbDeviceHidSerial() : CH32RVSoftUsbDeviceFunction(hid_serial_type)
{
}

bool CH32RVSoftUsbDeviceHidSerial::begin(uint16_t vid, uint16_t pid) { return device().begin(vid, pid); }

void CH32RVSoftUsbDeviceHidSerial::end()
{
    device().end();
    frames_in = 0;
}

bool CH32RVSoftUsbDeviceHidSerial::connected() const { return host_present(); }

int CH32RVSoftUsbDeviceHidSerial::available() { return (uint8_t)((rx_t - rx_h) & RX_MASK); }

int CH32RVSoftUsbDeviceHidSerial::peek() { return rx_h == rx_t ? -1 : rxq[rx_h]; }

int CH32RVSoftUsbDeviceHidSerial::read()
{
    if (rx_h == rx_t) {
        return -1;
    }
    const uint8_t b = rxq[rx_h];
    rx_h = (uint8_t)((rx_h + 1u) & RX_MASK);
    return b;
}

size_t CH32RVSoftUsbDeviceHidSerial::read(uint8_t *buffer, size_t size)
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

int CH32RVSoftUsbDeviceHidSerial::availableForWrite() { return (uint8_t)(TX_MASK - ((tx_h - tx_t) & TX_MASK)); }

size_t CH32RVSoftUsbDeviceHidSerial::write(uint8_t b)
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

size_t CH32RVSoftUsbDeviceHidSerial::write(const uint8_t *buffer, size_t size)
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

void CH32RVSoftUsbDeviceHidSerial::flush()
{
    while (host_present() && tx_h != tx_t) {
    }
}

#else   /* not CH32V003 / V00x / M007 at 48 MHz */

namespace {
bool hid_serial_setup(CH32RVSoftUsbDeviceFunction &, const uint8_t *) { return false; }
const CH32RVSoftUsbFunctionType hid_serial_type = {nullptr, 0, 0, nullptr, 0, hid_serial_setup, nullptr, nullptr,
                                                   nullptr};
}  // namespace
CH32RVSoftUsbDeviceHidSerial::CH32RVSoftUsbDeviceHidSerial() : CH32RVSoftUsbDeviceFunction(hid_serial_type)
{
}
bool CH32RVSoftUsbDeviceHidSerial::begin(uint16_t vid, uint16_t pid) { return device().begin(vid, pid); }
void CH32RVSoftUsbDeviceHidSerial::end() {}
bool CH32RVSoftUsbDeviceHidSerial::connected() const { return false; }
int CH32RVSoftUsbDeviceHidSerial::available() { return 0; }
int CH32RVSoftUsbDeviceHidSerial::peek() { return -1; }
int CH32RVSoftUsbDeviceHidSerial::read() { return -1; }
size_t CH32RVSoftUsbDeviceHidSerial::read(uint8_t *, size_t) { return 0; }
int CH32RVSoftUsbDeviceHidSerial::availableForWrite() { return 0; }
size_t CH32RVSoftUsbDeviceHidSerial::write(uint8_t) { return 0; }
size_t CH32RVSoftUsbDeviceHidSerial::write(const uint8_t *, size_t) { return 0; }
void CH32RVSoftUsbDeviceHidSerial::flush() {}

#endif

CH32RVSoftUsbDeviceHidSerial SerialSoftUSB;
