#include "SerialDMDATA.h"

#include "Arduino.h"
#include "internal/ch32rv_tick_hook.h"

using namespace arduino;

/* Debug module data registers, seen from the hart - the same pair SerialSDI
 * uses. The address is the QingKe core's hartinfo.dataaddr and differs per
 * family (0xE00000F4 on V2, 0xE0000340 on most V3, 0xE0000380 on V4 and V103),
 * so the board states it from ch32-device-data's debug_data.csv. */
#ifndef CH32RV_DM_DATA0_ADDR
#error "CH32RV_DM_DATA0_ADDR is not defined: this board does not say where the \
debug module's data0 is (ch32-device-data debug_data.csv), so SerialDMDATA \
cannot be built for it."
#endif
static volatile uint32_t *const CH32RV_DM_DATA0 =
    (volatile uint32_t *)CH32RV_DM_DATA0_ADDR;
static volatile uint32_t *const CH32RV_DM_DATA1 =
    (volatile uint32_t *)(CH32RV_DM_DATA0_ADDR + 4u);

/* The status word is the low byte of data0. */
#define ST_PENDING 0x80u          /* we left a frame; the host has not taken it */
#define ST_COUNT   0x3fu          /* byte count, biased by 4 */
#define ST_BIAS    4u

/* A word that says "nothing here", written after taking a frame from the host.
 * It reads as a zero-length frame in the other direction, which is what tells
 * the host the mailbox is ours again. */
#define ST_EMPTY   (ST_PENDING | ST_BIAS)

/* The most a host frame can carry, which is what "room to take one" means. */
#define RX_FRAME 3u

uint8_t CH32RVSerialDMDATA::rx_used(void) const
{
    const uint8_t h = _rx_head, t = _rx_tail;
    return (uint8_t)(t >= h ? t - h : sizeof(_rx) - h + t);
}

uint8_t CH32RVSerialDMDATA::tx_used(void) const
{
    const uint8_t h = _tx_head, t = _tx_tail;
    return (uint8_t)(h >= t ? h - t : sizeof(_tx) - t + h);
}

/* Leave a word for the host: data1 first, then data0, whose bit 7 hands it over. */
void CH32RVSerialDMDATA::leave(uint32_t w0, uint32_t w1)
{
    _w0 = w0;
    _w1 = w1;
    *CH32RV_DM_DATA1 = w1;
    *CH32RV_DM_DATA0 = w0;
    _repost_ms = millis();
    /* Read back at once: a debug module that is not active (a WCH-LinkE lets it
     * go between sessions; a V4 with nothing attached) keeps nothing and reads
     * 0, which the next look would take for the host's answer. */
    _dm_live = *CH32RV_DM_DATA0 != 0u;
}

/* One look at the mailbox; never waits. From the SysTick hook (once a
 * millisecond) and from the calls; a call sets _busy and the interrupt keeps
 * off meanwhile.
 *
 * - Bit 7 clear: the host took what we left (and may have written up to three
 *   bytes back, its count biased by 4). The host is present. Its bytes go to
 *   the receive queue - when there is no room for them the word is left as it
 *   is, which stops the host until read() makes room (the flow control) - and
 *   the next word goes up: up to seven queued bytes, or the empty invitation.
 * - Bit 7 set and ours: not taken yet. Past CH32RV_DMDATA_PRESENT_MS the host
 *   is gone and the queue is dropped; the word stays, for a host to come.
 * - Bit 7 set and not ours: what a probe attach left (0xffffffff): ours goes
 *   back, at most once a millisecond. */
void CH32RVSerialDMDATA::pump(void)
{
    const uint32_t now = millis();
    const uint32_t word = *CH32RV_DM_DATA0;
    if (word & ST_PENDING) {
        if (word != _w0) {
            if (now != _repost_ms) {
                leave(_w0, _w1);
            }
        } else if (_present && (uint32_t)(now - _taken_ms) > CH32RV_DMDATA_PRESENT_MS) {
            gone();                    /* the host is gone: drop what waits */
        }
        return;
    }
    if (word == 0u && !_dm_live) {
        /* Not an answer: the debug module keeps nothing. No host. */
        if (_present) {
            gone();
        }
        if (now != _repost_ms) {
            leave(_w0, _w1);           /* try again: a probe may attach */
        }
        return;
    }
    uint32_t n = word & ST_COUNT;
    if (n > ST_BIAS) {
        n -= ST_BIAS;
        if (n > RX_FRAME) {
            n = RX_FRAME;
        }
        if (sizeof(_rx) - 1u - rx_used() < n) {
            return;                    /* no room: hold the host off */
        }
        uint8_t t = _rx_tail;
        for (uint32_t k = 0; k < n; k++) {
            _rx[t] = (uint8_t)(word >> (8u * (k + 1u)));
            t = (uint8_t)(t + 1u >= sizeof(_rx) ? 0u : t + 1u);
        }
        _rx_tail = t;
    }
    _taken_ms = now;
    _present = true;
    uint8_t p[7] = {0, 0, 0, 0, 0, 0, 0};
    uint8_t m = 0;
    uint8_t t = _tx_tail;
    const uint8_t hd = _tx_head;
    while (m < 7u && t != hd) {
        p[m++] = _tx[t];
        t = (uint8_t)(t + 1u >= sizeof(_tx) ? 0u : t + 1u);
    }
    _tx_tail = t;
    leave((ST_PENDING | (uint32_t)(m + ST_BIAS)) | ((uint32_t)p[0] << 8) |
              ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 24),
          (uint32_t)p[3] | ((uint32_t)p[4] << 8) | ((uint32_t)p[5] << 16) |
              ((uint32_t)p[6] << 24));
}

/* What waits is dropped. The framing has no mark for it, so the line it cut is
 * not finished later: writes skip to its end. */
void CH32RVSerialDMDATA::gone(void)
{
    _present = false;
    const uint8_t h = _tx_head;
    if (_tx_tail != h) {
        _resync = _tx[h == 0u ? sizeof(_tx) - 1u : h - 1u] != '\n';
        _tx_tail = h;
    }
}

void CH32RVSerialDMDATA::pump_call(void)
{
    _busy = true;
    __asm__ volatile ("" ::: "memory");
    pump();
    __asm__ volatile ("" ::: "memory");
    _busy = false;
}

static void dmdata_tick(void)
{
    SerialDMDATA.tick();
}

void CH32RVSerialDMDATA::begin(unsigned long baudrate, uint16_t config)
{
    (void)baudrate;
    (void)config;
    ch32rv_tick_hook = nullptr;
    _rx_head = _rx_tail = 0;
    _tx_head = _tx_tail = 0;
    _present = false;
    _taken_ms = millis();
    /* Claim the mailbox with the empty invitation: what a host takes first, and
     * how it tells this framing from the others. Whatever an earlier session
     * left is overwritten. */
    leave(ST_EMPTY, 0);
    _started = true;
    ch32rv_tick_hook = dmdata_tick;
    ch32rv_log_offer(this);     /* the newest port takes the log (ch32rv_log.h) */
}

void CH32RVSerialDMDATA::end()
{
    ch32rv_log_withdraw(this);
    ch32rv_tick_hook = nullptr;
    _started = false;
    _present = false;
}

int CH32RVSerialDMDATA::available(void)
{
    if (!_started) {
        return 0;
    }
    pump_call();
    return rx_used();
}

int CH32RVSerialDMDATA::peek(void)
{
    return available() > 0 ? _rx[_rx_head] : -1;
}

int CH32RVSerialDMDATA::read(void)
{
    const int c = peek();
    if (c >= 0) {
        const uint8_t h = _rx_head;
        _rx_head = (uint8_t)(h + 1u >= sizeof(_rx) ? 0u : h + 1u);
    }
    return c;
}

/* Never waits: one look, so what is queued starts moving. */
void CH32RVSerialDMDATA::flush(void)
{
    if (_started) {
        pump_call();
    }
}

int CH32RVSerialDMDATA::availableForWrite(void)
{
    if (!_started || !_present) {
        return 0;
    }
    return (int)(sizeof(_tx) - 1u - tx_used());
}

size_t CH32RVSerialDMDATA::write(uint8_t c)
{
    return write(&c, 1);
}

/* Queues what fits. With no host the bytes are dropped at once. While a host
 * is present and the queue is full, it waits for room at the host's pace; if
 * the host goes away meanwhile, the wait ends when it is found gone
 * (CH32RV_DMDATA_PRESENT_MS, counted in polls where interrupts are masked and
 * millis() stands still) and the rest is dropped. Returns the bytes taken,
 * dropped ones too. */
size_t CH32RVSerialDMDATA::write(const uint8_t *buffer, size_t size)
{
    if (!_started || size == 0) {
        return 0;
    }
    pump_call();
    if (!_present) {
        _resync = buffer[size - 1] != '\n';
        return size;
    }
    size_t i = 0;
    if (_resync) {                     /* the rest of a line cut by a drop */
        while (i < size && buffer[i] != '\n') {
            i++;
        }
        if (i == size) {
            return size;
        }
        i++;
        _resync = false;
    }
    /* One poll measured about 10 cycles on CH32V003; 8 is assumed. */
    const uint32_t limit = (uint32_t)((uint64_t)F_CPU / 1000u / 8u * CH32RV_DMDATA_PRESENT_MS);
    while (i < size) {
        uint8_t h = _tx_head;
        const uint8_t t = _tx_tail;
        for (; i < size; i++) {
            const uint8_t next = (uint8_t)(h + 1u >= sizeof(_tx) ? 0u : h + 1u);
            if (next == t) {
                break;
            }
            _tx[h] = buffer[i];
            h = next;
        }
        __asm__ volatile ("" ::: "memory");
        _tx_head = h;
        pump_call();
        if (i == size) {
            break;
        }
        uint32_t spins = 0;
        while (_present && tx_used() >= sizeof(_tx) - 1u) {
            pump_call();
            if (++spins >= limit) {
                _busy = true;
                gone();
                _busy = false;
            }
        }
        if (!_present) {
            _resync = buffer[size - 1] != '\n';
            break;
        }
    }
    return size;
}

/* Its own translation unit, and one a sketch only reaches by including the
 * header. */
arduino::CH32RVSerialDMDATA SerialDMDATA;
