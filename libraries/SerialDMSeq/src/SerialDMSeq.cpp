#include "SerialDMSeq.h"

#include "Arduino.h"
#include "internal/ch32rv_tick_hook.h"

using namespace arduino;

/* Debug module data registers, seen from the hart - the pair SerialSDI and
 * SerialDMDATA use. The board states the address (ch32-device-data
 * debug_data.csv). */
#ifndef CH32RV_DM_DATA0_ADDR
#error "CH32RV_DM_DATA0_ADDR is not defined: this board does not say where the \
debug module's data0 is (ch32-device-data debug_data.csv), so SerialDMSeq \
cannot be built for it."
#endif
static volatile uint32_t *const CH32RV_DM_DATA0 =
    (volatile uint32_t *)CH32RV_DM_DATA0_ADDR;
static volatile uint32_t *const CH32RV_DM_DATA1 =
    (volatile uint32_t *)(CH32RV_DM_DATA0_ADDR + 4u);

/* data0's low byte. Target frame: T D S A SYN N(3). Host answer: 0 0 K H 0 M(3). */
#define ST_TARGET  0x80u          /* the word is the target's frame */
#define ST_DROPPED 0x40u          /* bytes were dropped before this frame's payload */
#define ST_SEQ     0x20u          /* S (frame) / K (answer) */
#define ST_ACK     0x10u          /* A (frame) / H (answer) */
#define ST_SYN     0x08u
#define ST_LEN     0x07u

#define FRAME_MAX  6u             /* payload bytes a frame carries */
#define ANSWER_MAX 2u             /* payload bytes an answer carries */

/* CRC-8, poly 0x07, init 0xFF, over the status byte and the payload; stored
 * right after the payload. Four bits at a time from a compact table. init
 * 0xFF makes an all-zero word
 * invalid, so a data0 that holds nothing (a V4 with no debugger attached reads
 * 0) is never taken for an answer. */
static uint8_t crc8(const uint8_t *p, uint8_t n)
{
    static const uint8_t t[16] = {0x00, 0x07, 0x0e, 0x09, 0x1c, 0x1b, 0x12, 0x15,
                                  0x38, 0x3f, 0x36, 0x31, 0x24, 0x23, 0x2a, 0x2d};
    uint8_t crc = 0xff;
    while (n--) {
        crc ^= *p++;
        crc = (uint8_t)(crc << 4) ^ t[crc >> 4];
        crc = (uint8_t)(crc << 4) ^ t[crc >> 4];
    }
    return crc;
}

uint8_t CH32RVSerialDMSeq::rx_used(void) const
{
    const uint8_t h = _rx_head, t = _rx_tail;
    return (uint8_t)(t >= h ? t - h : sizeof(_rx) - h + t);
}

uint8_t CH32RVSerialDMSeq::tx_used(void) const
{
    const uint8_t h = _tx_head, t = _tx_tail;
    return (uint8_t)(h >= t ? h - t : sizeof(_tx) - t + h);
}

/* Build a frame and hand it over: data1 first (when the frame reaches it), then
 * data0, whose bit 7 gives it to the host. */
void CH32RVSerialDMSeq::post(const uint8_t *p, uint8_t n, bool dropped)
{
    uint8_t b[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    b[0] = (uint8_t)(ST_TARGET | (dropped ? ST_DROPPED : 0u) | (_s ? ST_SEQ : 0u) |
                     (_last_h ? ST_ACK : 0u) | (_syn ? ST_SYN : 0u) | n);
    for (uint8_t i = 0; i < n; i++) {
        b[1 + i] = p[i];
    }
    b[1 + n] = crc8(b, (uint8_t)(1 + n));
    _long = n >= 3;
    _data_posted = n != 0;
    _w0 = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) |
          ((uint32_t)b[3] << 24);
    _w1 = (uint32_t)b[4] | ((uint32_t)b[5] << 8) | ((uint32_t)b[6] << 16) |
          ((uint32_t)b[7] << 24);
    repost();
    _posted = true;
}

void CH32RVSerialDMSeq::repost(void)
{
    if (_long) {
        *CH32RV_DM_DATA1 = _w1;
    }
    *CH32RV_DM_DATA0 = _w0;
    _repost_ms = millis();
}

/* One look at the mailbox; never waits. From the SysTick hook (once a
 * millisecond) and from the calls (pump_call). Only one of them at a time:
 * a call sets _busy first and the interrupt leaves the mailbox alone then.
 *
 * - The posted frame answered (a valid answer, an empty one too): the host is
 *   present; its payload goes to the receive queue (when there is room; else it
 *   is not taken and the host sends it again), and the next frame goes up - up
 *   to six queued bytes, or an empty frame for the host to answer (how input
 *   and presence keep coming).
 * - Not answered yet: nothing, unless the host has been silent past
 *   CH32RV_DMSEQ_PRESENT_MS - then it is gone: the queue is dropped (D on the
 *   next data frame) and the frame posted stays, for a host that comes back.
 * - Something else in data0 - what a probe attach left (0xffffffff, e339e339),
 *   a debug module reset (0), a corrupted answer: the frame goes up again, at
 *   most once a millisecond. */
void CH32RVSerialDMSeq::pump(void)
{
    const uint32_t now = millis();
    /* Looked at less often than the presence window: the target itself was away
     * (a sleep, a halt, interrupts masked) and a host could not answer meanwhile;
     * after a stop-mode sleep an OEP probe needed 150-200 ms to answer again
     * (V203, 2026-12-01). Not known either way until it does, or the grace runs
     * out. */
    if ((uint32_t)(now - _seen_ms) > CH32RV_DMSEQ_PRESENT_MS && _state == HOST_PRESENT) {
        _state = HOST_UNSURE;
        _unsure_until = now + CH32RV_DMSEQ_GRACE_MS;
    }
    _seen_ms = now;
    const uint32_t w = *CH32RV_DM_DATA0;
    bool answered = false;
    if (w & ST_TARGET) {
        if (w != _w0 && now != _repost_ms) {
            repost();                  /* not ours: an attach left it */
        }
    } else if (w == 0u) {
        if (now != _repost_ms) {
            repost();                  /* the debug module was reset */
        }
    } else {
        const uint8_t a[4] = {(uint8_t)w, (uint8_t)(w >> 8), (uint8_t)(w >> 16),
                              (uint8_t)(w >> 24)};
        const uint8_t m = a[0] & ST_LEN;
        /* M before the CRC: there is no byte 1+M past the word. */
        const bool valid = m <= ANSWER_MAX && crc8(a, (uint8_t)(1 + m)) == a[1 + m] &&
                           ((a[0] & ST_SEQ) != 0) == (_s != 0);
        if (!valid) {
            if (now != _repost_ms) {
                repost();
            }
        } else {
            answered = true;
            const uint8_t h = (a[0] & ST_ACK) ? 1u : 0u;
            if (m && h != _last_h && sizeof(_rx) - 1u - rx_used() >= m) {
                uint8_t t = _rx_tail;
                for (uint8_t i = 0; i < m; i++) {
                    _rx[t] = a[1 + i];
                    t = (uint8_t)(t + 1u >= sizeof(_rx) ? 0u : t + 1u);
                }
                _rx_tail = t;
                _last_h = h;
            }                          /* no room: not taken, the host sends it again */
        }
    }
    if (answered) {
        _posted = false;
        _data_posted = false;
        _syn = false;
        _s ^= 1u;
        _answer_ms = now;
        _state = HOST_PRESENT;
    } else if ((_state == HOST_PRESENT && (uint32_t)(now - _answer_ms) > CH32RV_DMSEQ_PRESENT_MS) ||
               (_state == HOST_UNSURE && (int32_t)(now - _unsure_until) >= 0)) {
        _state = HOST_ABSENT;          /* no host: drop what waits */
        if (_tx_tail != _tx_head) {
            const uint8_t hd = _tx_head;
            _tx_tail = hd;
            _gap = hd;
            _gap_pending = true;
        }
    }
    if (_posted) {
        return;
    }
    /* The next frame: queued bytes, or an empty one. */
    uint8_t p[FRAME_MAX];
    uint8_t n = 0;
    uint8_t t = _tx_tail;
    const uint8_t hd = _tx_head;
    /* A gap: what was queued before it goes first, in frames that end there; the
     * first frame after it carries D. */
    const bool gap = _gap_pending;
    const bool d = gap && t == _gap && t != hd;
    while (n < FRAME_MAX && t != hd) {
        p[n++] = _tx[t];
        t = (uint8_t)(t + 1u >= sizeof(_tx) ? 0u : t + 1u);
        if (gap && !d && t == _gap) {
            break;
        }
    }
    _tx_tail = t;
    if (d) {
        _gap_pending = false;
    }
    post(p, n, d);
}

/* write() dropped bytes: the gap is where the queue ends now. A second gap
 * before the first was told cuts what came between them too - a fragment with
 * a break on both sides - so one D covers both. The interrupt keeps off. */
void CH32RVSerialDMSeq::drop(void)
{
    const bool was_busy0 = _busy;
    _busy = true;
    __asm__ volatile ("" ::: "memory");
    if (_gap_pending) {
        _tx_head = _gap;
    } else {
        _gap = _tx_head;
        _gap_pending = true;
    }
    __asm__ volatile ("" ::: "memory");
    _busy = was_busy0;
}

void CH32RVSerialDMSeq::pump_call(void)
{
    if (_busy) {
        return;                        /* a pump this interrupted (the tick hook, or a call) is not done */
    }
    _busy = true;
    __asm__ volatile ("" ::: "memory");
    pump();
    __asm__ volatile ("" ::: "memory");
    _busy = false;
}

namespace arduino {
struct SerialDMSeqTick {
    static void run() { SerialDMSeq.tick(); }
};
}  // namespace arduino

static void dmseq_tick(void)
{
    arduino::SerialDMSeqTick::run();
}

void CH32RVSerialDMSeq::begin(unsigned long baudrate, uint16_t config)
{
    (void)baudrate;
    (void)config;
    ch32rv_tick_hook = nullptr;
    _rx_head = _rx_tail = 0;
    _tx_head = _tx_tail = 0;
    _s = 0;
    _last_h = 1;
    _syn = true;
    /* Not known yet: what is written right after begin() is queued, not dropped,
     * until a host answers or CH32RV_DMSEQ_GRACE_MS passes. Without this,
     * setup()'s first line was always lost - a host answers the first frame only
     * some ms after begin() (the bench's boot line after a reset, 2026-12-01). */
    _state = HOST_UNSURE;
    _unsure_until = millis() + CH32RV_DMSEQ_GRACE_MS;
    _gap_pending = false;
    _answer_ms = _seen_ms = millis();
    /* Claim the mailbox with an empty SYN frame: what a host answers first. A
     * zero word is never a valid answer (the CRC starts at 0xFF), so nothing an
     * earlier session left can be taken for one. */
    post(nullptr, 0, false);
    _started = true;
    ch32rv_tick_hook = dmseq_tick;
    ch32rv_log_offer(this);     /* the newest port takes the log (ch32rv_log.h) */
}

void CH32RVSerialDMSeq::end()
{
    ch32rv_log_withdraw(this);
    ch32rv_tick_hook = nullptr;
    _started = false;
    _state = HOST_ABSENT;
}

int CH32RVSerialDMSeq::available(void)
{
    if (!_started) {
        return 0;
    }
    pump_call();
    return rx_used();
}

int CH32RVSerialDMSeq::peek(void)
{
    if (!_started) {
        return -1;
    }
    pump_call();
    return rx_used() ? _rx[_rx_head] : -1;
}

int CH32RVSerialDMSeq::read(void)
{
    const int c = peek();
    if (c >= 0) {
        const uint8_t h = _rx_head;
        _rx_head = (uint8_t)(h + 1u >= sizeof(_rx) ? 0u : h + 1u);
    }
    return c;
}

/* While a host is present, waits until what is queued has gone and the host
 * has taken the last data frame - at the host's pace, as Serial.flush() waits
 * for the wire. With no host, or one not known yet, it returns at once. The
 * wait ends, as write()'s does, when CH32RV_DMSEQ_PRESENT_MS of polls pass
 * with no progress (counted in polls: interrupts may be masked). */
void CH32RVSerialDMSeq::flush(void)
{
    if (!_started) {
        return;
    }
    pump_call();
    const uint32_t limit = (uint32_t)((uint64_t)F_CPU / 1000u / 8u * CH32RV_DMSEQ_PRESENT_MS);
    uint32_t spins = 0;
    uint8_t tail = _tx_tail;
    while (_state == HOST_PRESENT && (_tx_tail != _tx_head || _data_posted)) {
        pump_call();
        if (_tx_tail != tail) {
            tail = _tx_tail;
            spins = 0;
        } else if (++spins >= limit) {
            _state = HOST_ABSENT;      /* gone, though millis() did not say so */
        }
    }
}

int CH32RVSerialDMSeq::availableForWrite(void)
{
    if (!_started || _state == HOST_ABSENT) {
        return 0;
    }
    return (int)(sizeof(_tx) - 1u - tx_used());
}

size_t CH32RVSerialDMSeq::write(uint8_t c)
{
    return write(&c, 1);
}

/* Queues what fits. With no host the bytes are dropped at once (D on the next
 * data frame) - nothing waits for a host that is not there. While a host is
 * present and the queue is full, it waits for room as Serial waits for the
 * wire: the host takes a frame every few milliseconds, so the wait is set by
 * its pace (64 bytes in about 20 ms at 2 ms a frame). If the host goes away
 * meanwhile, the wait ends when it is found gone (CH32RV_DMSEQ_PRESENT_MS since
 * its last answer, counted in polls where interrupts are masked and millis()
 * stands still) and the rest is dropped. The return value is the bytes taken,
 * dropped ones too: a sketch that loops on a short count would spin with no
 * host. */
size_t CH32RVSerialDMSeq::write(const uint8_t *buffer, size_t size)
{
    if (!_started || size == 0) {
        return 0;
    }
    pump_call();                       /* an answer may have come: present again */
    if (_state == HOST_ABSENT) {
        drop();
        return size;
    }
    /* Polls for CH32RV_DMSEQ_PRESENT_MS with millis() standing still: one poll
     * measured about 10 cycles on CH32V003; 8 is assumed, so it lasts at least
     * that long. */
    const uint32_t limit = (uint32_t)((uint64_t)F_CPU / 1000u / 8u * CH32RV_DMSEQ_PRESENT_MS);
    size_t i = 0;
    while (i < size) {
        uint8_t h = _tx_head;
        const uint8_t t = _tx_tail;
        for (; i < size; i++) {
            const uint8_t next = (uint8_t)(h + 1u >= sizeof(_tx) ? 0u : h + 1u);
            if (next == t) {
                break;                 /* full */
            }
            _tx[h] = buffer[i];
            h = next;
        }
        __asm__ volatile ("" ::: "memory");
        _tx_head = h;
        pump_call();                   /* hand over the next frame now */
        if (i == size) {
            break;
        }
        /* Full. With a host present, wait for its pace, never past its going.
         * Not known yet (after begin() or the target's own absence): no wait
         * for a host that may not be there - the rest is dropped. */
        uint32_t spins = 0;
        while (_state == HOST_PRESENT && tx_used() >= sizeof(_tx) - 1u) {
            pump_call();
            if (++spins >= limit) {
                _state = HOST_ABSENT;  /* gone, though millis() did not say so */
            }
        }
        if (_state != HOST_PRESENT) {
            drop();
            break;
        }
    }
    return size;
}

/* Its own translation unit, and one a sketch only reaches by including the
 * header - the global object's vtable keeps every virtual alive whether or not
 * the sketch calls one. */
arduino::CH32RVSerialDMSeq SerialDMSeq;
