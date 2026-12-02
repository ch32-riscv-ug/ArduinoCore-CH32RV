/* Two-way serial through the debug module's data registers, in the framing
 * minichlink speaks.
 *
 * Same two words as SerialSDI - the debug module's data0/data1, mapped into
 * the hart's address space - but a different agreement about what the bytes in
 * them mean, and that agreement has a host-to-target direction. The low byte
 * of data0 is a status word: bit 7 says "the target has left something here",
 * bit 6 that the target gave up waiting, and the low bits carry the length.
 * Frames are up to 7 bytes out and 3 bytes in, one at a time, with the probe
 * clearing the word once it has taken a frame.
 *
 * **This cannot be used together with SerialSDI.** Both write the same two
 * registers, and a host reading one framing sees the other as noise. Pick the
 * one whose host tool you have:
 *
 *   SerialSDI      ch32rv --source sdi, wlink      send only, 20 bytes of RAM
 *   SerialDMDATA   minichlink (ch32fun)            two-way,   36 bytes of RAM
 *
 * The host side here is minichlink's terminal (`minichlink -T`), which this
 * core does not ship - see the README. The protocol is implemented from its
 * documented framing; no ch32fun code is used.
 *
 * Like SerialSDI, this never halts the core and uses no pin.
 *
 * Never waiting for a host (2026-12-01, as SerialDMSeq): nothing waits
 * for a host that is not there. write() queues; the mailbox is looked at once
 * per call and once a millisecond from the SysTick interrupt
 * (internal/ch32rv_tick_hook.h). A host is present while it keeps taking what
 * is left (the last within CH32RV_DMDATA_PRESENT_MS); while none is, writes and
 * the queue are dropped at once. While one is, a full queue waits for room at
 * its pace, as Serial waits for the wire. The framing has no sequence number,
 * so a drop cannot be marked; bit 6 is no longer set.
 */
#pragma once

#include <Arduino.h>

#include "internal/ch32rv_printf.h"
#include "api/HardwareSerial.h"

#include <stdint.h>

/* A host is present while the last frame it took is at most this old. Measured,
 * not waited for. */
#ifndef CH32RV_DMDATA_PRESENT_MS
#define CH32RV_DMDATA_PRESENT_MS 100u
#endif

/* After begin() and after the target itself was away (a sleep, a halt), a host
 * is not known either way until it takes a frame or this passes: writes are
 * queued, never waited for, and dropped once it runs out. An OEP probe needed
 * 150-200 ms to answer again after a stop-mode sleep (V203, 2026-12-01). */
#ifndef CH32RV_DMDATA_GRACE_MS
#define CH32RV_DMDATA_GRACE_MS 1000u
#endif

/* The send queue. Full while a host is present, write() waits for room at its
 * pace; with no host, nothing waits. */
#ifndef CH32RV_DMDATA_TX_BUFFER_SIZE
#define CH32RV_DMDATA_TX_BUFFER_SIZE 64u
#endif

/* Room to park what the host has sent. The register holds one three-byte frame
 * and printing overwrites it, so without somewhere to put those bytes an echo
 * loop loses two frames out of three. Anything from 3 up works; the default
 * covers a typed line. */
#ifndef CH32RV_DMDATA_RX_BUFFER_SIZE
#define CH32RV_DMDATA_RX_BUFFER_SIZE 16u
#endif

/* The offsets are bytes, and a frame has to fit with a slot left over to tell
 * full from empty. */
static_assert(CH32RV_DMDATA_RX_BUFFER_SIZE >= 4u && CH32RV_DMDATA_RX_BUFFER_SIZE <= 255u,
              "CH32RV_DMDATA_RX_BUFFER_SIZE must be between 4 and 255");
static_assert(CH32RV_DMDATA_TX_BUFFER_SIZE >= 8u && CH32RV_DMDATA_TX_BUFFER_SIZE <= 255u,
              "CH32RV_DMDATA_TX_BUFFER_SIZE must be between 8 and 255");

namespace arduino {

class CH32RVSerialDMDATA : public HardwareSerial {
public:
    /* The baud rate is meaningless here - there is no wire - and is accepted
     * only so that a sketch can swap this in for Serial without edits. */
    void begin(unsigned long baudrate) override { begin(baudrate, 0); }
    void begin(unsigned long baudrate, uint16_t config) override;
    void end() override;
    /* arduino-esp32's: true makes this port the log port (ch32rv_log.h) whatever
     * is begun later; false stops logging here. */
    void setDebugOutput(bool on) { ch32rv_log_set_debug_output(this, on); }

    int available(void) override;
    int peek(void) override;
    int read(void) override;
    void flush(void) override;
    size_t write(uint8_t c) override;
    size_t write(const uint8_t *buffer, size_t size) override;
    using Print::write;
    CH32RV_PRINTF_MEMBER   /* arduino-esp32's Print::printf */

    /* True once begin() has claimed the mailbox. It says nothing about whether
     * a host is listening; alive() does, once something has been sent. */
    operator bool() override { return _started; }

    /* Room in the send queue (0 while no host: writes would be dropped). */
    int availableForWrite(void) override;

    /* True while a host takes what is left (the last within
     * CH32RV_DMDATA_PRESENT_MS). Re-read it; it changes by itself. */
    bool alive(void) { return _state == HOST_PRESENT; }

private:
    friend struct SerialDMDATATick;   /* the SysTick hook, SerialDMDATA.cpp */
    void tick(void) { if (!_busy) { _busy = true; pump(); _busy = false; } }
    uint8_t _rx[CH32RV_DMDATA_RX_BUFFER_SIZE];
    uint8_t _tx[CH32RV_DMDATA_TX_BUFFER_SIZE];
    volatile uint8_t _rx_head = 0;   /* read() takes from here */
    volatile uint8_t _rx_tail = 0;   /* the pump puts here */
    volatile uint8_t _tx_head = 0;   /* write() puts here */
    volatile uint8_t _tx_tail = 0;   /* the pump takes from here */
    bool _started = false;
    enum : uint8_t { HOST_ABSENT, HOST_PRESENT, HOST_UNSURE };
    volatile uint8_t _state = HOST_ABSENT; /* present: took what was left within CH32RV_DMDATA_PRESENT_MS */
    uint32_t _unsure_until = 0;      /* HOST_UNSURE until then */
    volatile bool _busy = false;     /* a call is pumping: the interrupt keeps off */
    uint32_t _seen_ms = 0;           /* when the mailbox was last looked at */
    uint32_t _w0 = 0, _w1 = 0;       /* the word left in data0 (bit 7 set), to put back */
    uint32_t _taken_ms = 0;          /* when the host last took what was left */
    uint32_t _repost_ms = 0;
    bool _resync = false;            /* bytes of a line were dropped: skip to its end */
    bool _dm_live = false;           /* data0 kept what we wrote (the debug module is active) */
    volatile bool _data_left = false; /* the word left carries data (flush() waits for it) */

    uint8_t rx_used(void) const;
    uint8_t tx_used(void) const;
    void leave(uint32_t w0, uint32_t w1);
    void gone(void);
    void trim(void);
    bool overdue(uint32_t now) const;
    void unsure(uint32_t now);
    void pump(void);
    void pump_call(void);
};

}  // namespace arduino

extern arduino::CH32RVSerialDMDATA SerialDMDATA;
