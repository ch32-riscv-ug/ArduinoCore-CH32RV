/* Serial output through the debug module's data registers (WCH's "SDI print").
 *
 * The two words at 0xE0000380/0x384 are the RISC-V debug module's abstract
 * data registers, mapped into the hart's address space. hartinfo says so on
 * these parts (dataaccess=1, datasize=2, dataaddr=0x380), so the addresses are
 * a fact the hardware reports rather than a magic number. The bundled ch32rv
 * reads them over the debug transport (`ch32rv monitor --source sdi`, and the
 * IDE monitor's default `auto`); a WCH-LinkE told to forward polls them itself
 * and sends what it finds to its own USB CDC port (`ch32rv monitor sdi on`, then
 * read the CDC as the UART).
 *
 * What that buys: **no UART, no pin, no wiring**, and the core is never
 * halted. What it costs: a host has to be reading the debug module.
 *
 * This is a separate Stream rather than a compile-time switch inside
 * HardwareSerial - which is how WCH's own examples and the older community
 * core do it - so a sketch can use both at once: the UART for the user and
 * SerialSDI for tracing.
 *
 * Receive is not implemented. The protocol has a host-to-target direction, but
 * nothing has been verified for it here, and a read() that silently returns
 * nothing is easier to reason about than one that half-works.
 */
#pragma once

#include <Arduino.h>

#include "internal/ch32rv_printf.h"
#include "api/HardwareSerial.h"

#include <stdint.h>

/* Never waiting for a host (2026-12-01, as SerialDMSeq): nothing waits
 * for a host that is not there. write() queues; data0 is looked at once per
 * call and once a millisecond from the SysTick interrupt
 * (internal/ch32rv_tick_hook.h), and the next frame goes up when the host has
 * taken the last (data0 back to zero). The host never answers, so it counts as
 * present while what was left is taken within CH32RV_SDI_PRESENT_MS; with none
 * the queue and writes are dropped, and a frame holding a newline stays up for
 * a host that comes - taking it is how one is noticed, and it shows as an
 * empty line rather than half a line. After a drop the rest of the cut line is
 * skipped. While one is present, a full queue waits
 * for room at its pace. */
#ifndef CH32RV_SDI_PRESENT_MS
#define CH32RV_SDI_PRESENT_MS 100u
#endif

/* After begin() and after the target itself was away (a sleep, a halt), a host
 * is not known either way until it takes a frame or one waits this long:
 * writes are queued, never waited for, and dropped once it runs out. An OEP
 * probe needed 150-200 ms to answer again after a stop-mode sleep (V203,
 * 2026-12-01). */
#ifndef CH32RV_SDI_GRACE_MS
#define CH32RV_SDI_GRACE_MS 1000u
#endif

/* The send queue: small, to keep SerialSDI the lightest console. */
#ifndef CH32RV_SDI_TX_BUFFER_SIZE
#define CH32RV_SDI_TX_BUFFER_SIZE 32u
#endif
static_assert(CH32RV_SDI_TX_BUFFER_SIZE >= 8u && CH32RV_SDI_TX_BUFFER_SIZE <= 255u,
              "CH32RV_SDI_TX_BUFFER_SIZE must be between 8 and 255");

namespace arduino {

class CH32RVSerialSDI : public HardwareSerial {
public:
    /* The baud rate is meaningless here - there is no wire - and is accepted
     * only so that a sketch can swap this in for Serial without edits. */
    void begin(unsigned long baudrate) override { begin(baudrate, 0); }
    void begin(unsigned long baudrate, uint16_t config) override;
    void end() override;
    /* arduino-esp32's: true makes this port the log port (ch32rv_log.h) whatever
     * is begun later; false stops logging here. */
    void setDebugOutput(bool on) { ch32rv_log_set_debug_output(this, on); }

    int available(void) override { return 0; }
    int peek(void) override { return -1; }
    int read(void) override { return -1; }
    void flush(void) override;
    int availableForWrite(void) override;
    size_t write(uint8_t c) override;
    size_t write(const uint8_t *buffer, size_t size) override;
    using Print::write;
    CH32RV_PRINTF_MEMBER   /* arduino-esp32's Print::printf */

    /* True once begin() has claimed the mailbox. */
    operator bool() override { return _started; }

    /* True while the host takes what is left (within CH32RV_SDI_PRESENT_MS). */
    bool alive(void) { return _state == HOST_PRESENT; }

private:
    friend struct SerialSDITick;   /* the SysTick hook, SerialSDI.cpp */
    void tick(void) { if (!_busy) { _busy = true; pump(); _busy = false; } }
    uint8_t _tx[CH32RV_SDI_TX_BUFFER_SIZE];
    volatile uint8_t _tx_head = 0;
    volatile uint8_t _tx_tail = 0;
    bool _started = false;
    volatile bool _left = false;     /* a frame is in data0, not taken yet */
    enum : uint8_t { HOST_ABSENT, HOST_PRESENT, HOST_UNSURE };
    volatile uint8_t _state = HOST_ABSENT; /* present: took what was left within CH32RV_SDI_PRESENT_MS */
    uint32_t _unsure_ms = 0;         /* HOST_UNSURE: since when something waited */
    volatile bool _busy = false;     /* a call is pumping: the interrupt keeps off */
    uint32_t _seen_ms = 0;           /* when the mailbox was last looked at */
    uint32_t _w0 = 0;                /* the frame left, to put back after an attach */
    uint32_t _w1 = 0;
    uint32_t _left_ms = 0;           /* when it was left */
    bool _resync = false;            /* bytes of a line were dropped: skip to its end */

    uint8_t tx_used(void) const;
    bool leave(uint32_t w0, uint32_t w1);
    void gone(void);
    void trim(void);
    void post(void);
    void pump(void);
    void pump_call(void);
};

}  // namespace arduino

extern arduino::CH32RVSerialSDI SerialSDI;
