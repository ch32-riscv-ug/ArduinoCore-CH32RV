#include "SerialSDI.h"

#include "Arduino.h"
#include "internal/ch32rv_tick_hook.h"

using namespace arduino;

/* Debug module data registers, seen from the hart. The address is the QingKe
 * core's hartinfo.dataaddr and it is NOT the same everywhere: the V2 families
 * map DATA0/DATA1 at 0xE00000F4/0xF8, most V3 families at 0xE0000340/0x344,
 * and the V4 families (with V103) at 0xE0000380/0x384. The board says which,
 * from ch32-device-data's debug_data.csv - a default here would be silently
 * wrong on two families out of three, writing into some other part of the
 * debug module. */
#ifndef CH32RV_DM_DATA0_ADDR
#error "CH32RV_DM_DATA0_ADDR is not defined: this board does not say where the \
debug module's data0 is (ch32-device-data debug_data.csv), so SerialSDI cannot \
be built for it."
#endif
static volatile uint32_t *const CH32RV_DM_DATA0 =
    (volatile uint32_t *)CH32RV_DM_DATA0_ADDR;
static volatile uint32_t *const CH32RV_DM_DATA1 =
    (volatile uint32_t *)(CH32RV_DM_DATA0_ADDR + 4u);

uint8_t CH32RVSerialSDI::tx_used(void) const
{
    const uint8_t h = _tx_head, t = _tx_tail;
    return (uint8_t)(h >= t ? h - t : sizeof(_tx) - t + h);
}

/* Leave a frame in data0 (payload high, the length low), data1 first. Read
 * back at once: a debug module that is not active (a WCH-LinkE lets it go
 * between sessions; a V4 with nothing attached) keeps nothing and reads 0 -
 * which would otherwise look like a host taking every frame. A host takes a
 * frame microseconds later at the earliest, so ours is still there when one
 * is. */
bool CH32RVSerialSDI::leave(uint32_t w0, uint32_t w1)
{
    _w0 = w0;
    _w1 = w1;
    *CH32RV_DM_DATA1 = w1;
    *CH32RV_DM_DATA0 = w0;
    _left_ms = millis();
    _left = *CH32RV_DM_DATA0 != 0u;
    return _left;
}

/* What waits is dropped. The host gets no mark of it (the framing has none),
 * so the line it cut is not finished later: writes skip to its end. */
void CH32RVSerialSDI::gone(void)
{
    _state = HOST_ABSENT;
    const uint8_t h = _tx_head;
    if (_tx_tail != h) {
        _resync = _tx[h == 0u ? sizeof(_tx) - 1u : h - 1u] != '\n';
        _tx_tail = h;
    }
}

/* Bytes of the line being written were dropped while the queue stays: the
 * part of that line still queued goes too, back to the last newline, so the
 * host does not get a line's head glued to the next one. A head already sent
 * stays as it is. The interrupt keeps off. */
void CH32RVSerialSDI::trim(void)
{
    const uint8_t t = _tx_tail;
    uint8_t h = _tx_head;
    while (h != t) {
        const uint8_t prev = (uint8_t)(h == 0u ? sizeof(_tx) - 1u : h - 1u);
        if (_tx[prev] == '\n') {
            break;
        }
        h = prev;
    }
    _tx_head = h;
}

/* The next frame from the queue, up to seven bytes. */
void CH32RVSerialSDI::post(void)
{
    uint8_t p[7] = {0, 0, 0, 0, 0, 0, 0};
    uint8_t n = 0;
    uint8_t t = _tx_tail;
    const uint8_t hd = _tx_head;
    while (n < 7u && t != hd) {
        p[n++] = _tx[t];
        t = (uint8_t)(t + 1u >= sizeof(_tx) ? 0u : t + 1u);
    }
    if (n == 0) {
        return;
    }
    const uint8_t t0 = _tx_tail;
    _tx_tail = t;
    if (!leave((uint32_t)n | ((uint32_t)p[0] << 8) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 24),
               (uint32_t)p[3] | ((uint32_t)p[4] << 8) | ((uint32_t)p[5] << 16) |
                   ((uint32_t)p[6] << 24))) {
        /* Not kept: the debug module is not active, so no host now. One not
         * known yet may still come (it activates the module): the bytes stay. */
        if (_state == HOST_PRESENT) {
            gone();
        } else {
            _tx_tail = t0;
        }
    }
}

/* One look at data0; never waits. Zero: the host took what was left (it is
 * present) - the next frame goes up. Ours: not taken yet; past
 * CH32RV_SDI_PRESENT_MS (CH32RV_SDI_GRACE_MS while a host is not known yet)
 * the host is gone and the queue is dropped, the frame staying for a host to
 * come. Something else (what a probe attach left): ours goes back. */
void CH32RVSerialSDI::pump(void)
{
    const uint32_t now = millis();
    /* Looked at less often than the presence window: the target itself was away
     * (a sleep, a halt, interrupts masked) and the host could not answer
     * meanwhile; after a stop-mode sleep an OEP probe needed 150-200 ms to
     * answer again (V203, 2026-12-01). Not known either way until it does, or
     * the grace runs out. */
    if ((uint32_t)(now - _seen_ms) > CH32RV_SDI_PRESENT_MS && _state == HOST_PRESENT) {
        _state = HOST_UNSURE;
        _unsure_ms = now;
    }
    _seen_ms = now;
    const uint32_t w = *CH32RV_DM_DATA0;
    if (w == 0u) {
        if (_left) {
            _left = false;
            _state = HOST_PRESENT;
        }
        if (_state != HOST_ABSENT) {
            post();
        }
    } else if (!_left) {
        /* not ours and nothing of ours to restore */
    } else if (w != _w0) {
        *CH32RV_DM_DATA1 = _w1;
        *CH32RV_DM_DATA0 = _w0;
    } else if (_state == HOST_PRESENT && (uint32_t)(now - _left_ms) > CH32RV_SDI_PRESENT_MS) {
        gone();
    }
    /* Not known yet: the grace runs only while something waits to go - with
     * nothing to send there is nothing to tell a host by. */
    if (_state == HOST_UNSURE) {
        if (!_left && _tx_tail == _tx_head) {
            _unsure_ms = now;
        } else if ((uint32_t)(now - _unsure_ms) > CH32RV_SDI_GRACE_MS) {
            gone();
        }
    }
}

void CH32RVSerialSDI::pump_call(void)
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
struct SerialSDITick {
    static void run() { SerialSDI.tick(); }
};
}  // namespace arduino

static void sdi_tick(void)
{
    arduino::SerialSDITick::run();
}

void CH32RVSerialSDI::begin(unsigned long baudrate, uint16_t config)
{
    (void)baudrate;
    (void)config;
    ch32rv_tick_hook = nullptr;
    /* Claim the mailbox. Whatever an earlier session left in it would
     * otherwise read as a frame. */
    *CH32RV_DM_DATA0 = 0;
    _tx_head = _tx_tail = 0;
    _left = false;
    _resync = false;
    /* Not known yet: what is written right after begin() is queued, not
     * dropped, until a host takes a frame or CH32RV_SDI_GRACE_MS passes with
     * one waiting. Without this, setup()'s first line was always lost - a host
     * answers the first frame only some ms after begin() (the bench's boot line
     * after a watchdog reset, 2026-12-01). */
    _state = HOST_UNSURE;
    _left_ms = _seen_ms = _unsure_ms = millis();
    _started = true;
    ch32rv_tick_hook = sdi_tick;
    ch32rv_log_offer(this);     /* the newest port takes the log (ch32rv_log.h) */
}

void CH32RVSerialSDI::end()
{
    ch32rv_log_withdraw(this);
    ch32rv_tick_hook = nullptr;
    _started = false;
    _state = HOST_ABSENT;
}

/* While a host is present, waits until what is queued has gone and the host
 * has taken the last frame - at the host's pace, as Serial.flush() waits for
 * the wire. With no host, or one not known yet, it returns at once. The wait
 * ends when CH32RV_SDI_PRESENT_MS of polls pass with no progress. */
void CH32RVSerialSDI::flush(void)
{
    if (!_started) {
        return;
    }
    pump_call();
    const uint32_t limit = (uint32_t)((uint64_t)F_CPU / 1000u / 8u * CH32RV_SDI_PRESENT_MS);
    uint32_t spins = 0;
    uint8_t tail = _tx_tail;
    while (_state == HOST_PRESENT && (_tx_tail != _tx_head || _left)) {
        pump_call();
        if (_tx_tail != tail) {
            tail = _tx_tail;
            spins = 0;
        } else if (++spins >= limit) {
            const bool was_busy0 = _busy;
            _busy = true;
            gone();
            _busy = was_busy0;
        }
    }
}

int CH32RVSerialSDI::availableForWrite(void)
{
    if (!_started || _state == HOST_ABSENT) {
        return 0;
    }
    return (int)(sizeof(_tx) - 1u - tx_used());
}

size_t CH32RVSerialSDI::write(uint8_t c)
{
    return write(&c, 1);
}

/* Queues what fits. With no host the bytes are dropped at once, and a frame
 * holding a newline stays in data0 for a host that comes: taking it is how one
 * is noticed (it shows as one empty line, not as half a line). After a drop
 * the rest of the line cut is skipped, so what the host reads starts at a line.
 * While a host is present and the queue is full, it waits for room at the
 * host's pace; if the host goes away meanwhile, the wait ends when it is found
 * gone (CH32RV_SDI_PRESENT_MS, counted in polls where interrupts are masked)
 * and the rest is dropped. While a host is not known yet, a full queue does
 * not wait: the rest is dropped. Returns the bytes taken, dropped ones too. */
size_t CH32RVSerialSDI::write(const uint8_t *buffer, size_t size)
{
    if (!_started || size == 0) {
        return 0;
    }
    pump_call();
    if (_state == HOST_ABSENT) {
        _resync = buffer[size - 1] != '\n';
        if (!_left) {
            const bool was_busy1 = _busy;
            _busy = true;
            leave(1u | ((uint32_t)'\n' << 8), 0);
            _busy = was_busy1;
        }
        return size;
    }
    size_t i = 0;
    if (_resync) {
        while (i < size && buffer[i] != '\n') {
            i++;
        }
        if (i == size) {
            return size;               /* still inside the line cut */
        }
        i++;
        _resync = false;
    }
    const uint32_t limit = (uint32_t)((uint64_t)F_CPU / 1000u / 8u * CH32RV_SDI_PRESENT_MS);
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
        while (_state == HOST_PRESENT && tx_used() >= sizeof(_tx) - 1u) {
            pump_call();
            if (++spins >= limit) {
                const bool was_busy2 = _busy;
                _busy = true;
                gone();
                _busy = was_busy2;
            }
        }
        if (_state != HOST_PRESENT) {
            const bool was_busy3 = _busy;
            _busy = true;
            if (_state == HOST_UNSURE) {
                trim();                /* the queue stays: no half line in it */
            }
            _busy = was_busy3;
            _resync = buffer[size - 1] != '\n';
            break;
        }
    }
    return size;
}

/* Its own translation unit, and one a sketch only reaches by including the
 * header. */
arduino::CH32RVSerialSDI SerialSDI;
