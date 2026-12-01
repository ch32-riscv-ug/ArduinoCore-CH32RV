/* Two-way serial through the debug module's data registers, with sequence
 * numbers and a CRC on every word - the "dmseq" framing (oep-spec
 * docs/target-console-dmseq.ja.md, target.console framing 2).
 *
 * The same two words SerialSDI and SerialDMDATA use - the debug module's
 * data0/data1, mapped into the hart's address space - and the same strictly
 * alternating ownership as SerialDMDATA: the target writes data0 only while its
 * bit 7 is clear, the host only while it is set. What dmseq adds is the part
 * minichlink's framing does not have: a 1-bit sequence number each way, a SYN
 * bit for a restarted target, and a CRC-8 right after the payload. With those,
 * a DMI access that goes astray - an answer the probe wrote that never landed,
 * a word read or written corrupted - neither duplicates nor drops a byte. On
 * framing 1 both happened: a CH32L103 behind flying wires got bytes twice, and
 * rewriting to cover for that dropped a repeated character on a CH32V003.
 *
 * **This cannot be used together with SerialSDI or SerialDMDATA.** All three
 * write the same two registers. Pick the one whose host you have:
 *
 *   SerialSDI      ch32rv --source sdi, wlink      send only
 *   SerialDMDATA   minichlink (ch32fun)            two-way
 *   SerialDMSeq    ch32rv --source dmseq, OEP      two-way, checked
 *
 * Up to six bytes out and two in per frame; frames of up to two bytes use data0
 * alone. It never halts the core and uses no pin.
 *
 * Never waiting for a host (2026-12-01): nothing here waits for one. write()
 * only queues; the mailbox is looked at once per call (write / available /
 * read / peek / flush) and once a millisecond from the SysTick interrupt
 * (internal/ch32rv_tick_hook.h), which takes the host's answer, hands over the
 * next frame and brings input in. A host is present while answers keep coming
 * (the last within CH32RV_DMSEQ_PRESENT_MS); while none is, writes and the
 * queue are dropped at once. While one is, a full queue waits for room at the
 * host's pace, as Serial waits for the wire (the user's choice, 2026-12-01).
 * Bytes dropped set D (bit 6) on the next data frame, so the host can tell a
 * line was cut.
 */
#pragma once

#include <Arduino.h>

#include "internal/ch32rv_printf.h"
#include "api/HardwareSerial.h"

#include <stdint.h>

/* A host is present while its last answer is at most this old. Measured, not
 * waited for: past it the queue and later writes are dropped until a host
 * answers again. The host has to answer well within it while it reads. */
#ifndef CH32RV_DMSEQ_PRESENT_MS
#define CH32RV_DMSEQ_PRESENT_MS 100u
#endif

/* After begin() and after the target itself was away (a sleep, a halt), a host
 * is not known either way until it answers or this passes: writes are queued,
 * never waited for, and dropped once it runs out. An OEP probe needed 150-200 ms
 * to answer again after a stop-mode sleep (V203, 2026-12-01). */
#ifndef CH32RV_DMSEQ_GRACE_MS
#define CH32RV_DMSEQ_GRACE_MS 1000u
#endif

/* The send queue: what write() leaves for the next frames. Full while a host is
 * present, write() waits for room at its pace; with no host, nothing waits. */
#ifndef CH32RV_DMSEQ_TX_BUFFER_SIZE
#define CH32RV_DMSEQ_TX_BUFFER_SIZE 64u
#endif

/* Room to park what the host has sent. A frame carries two bytes; the host is
 * held off (its frame is not taken, so it sends it again) while there is no
 * room for one. */
#ifndef CH32RV_DMSEQ_RX_BUFFER_SIZE
#define CH32RV_DMSEQ_RX_BUFFER_SIZE 16u
#endif

static_assert(CH32RV_DMSEQ_RX_BUFFER_SIZE >= 4u && CH32RV_DMSEQ_RX_BUFFER_SIZE <= 255u,
              "CH32RV_DMSEQ_RX_BUFFER_SIZE must be between 4 and 255");
static_assert(CH32RV_DMSEQ_TX_BUFFER_SIZE >= 8u && CH32RV_DMSEQ_TX_BUFFER_SIZE <= 255u,
              "CH32RV_DMSEQ_TX_BUFFER_SIZE must be between 8 and 255");

namespace arduino {

class CH32RVSerialDMSeq : public HardwareSerial {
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
     * a host is listening; alive() does. */
    operator bool() override { return _started; }

    /* Room in the send queue (0 while no host: writes would be dropped). */
    int availableForWrite(void) override;

    /* True while a host answers (its last answer within
     * CH32RV_DMSEQ_PRESENT_MS). Re-read it; it changes by itself. */
    bool alive(void) { return _state == HOST_PRESENT; }

    /* The SysTick hook's entry: one look at the mailbox. Public for the hook. */
    void tick(void) { if (!_busy) { _busy = true; pump(); _busy = false; } }

private:
    uint8_t _rx[CH32RV_DMSEQ_RX_BUFFER_SIZE];
    uint8_t _tx[CH32RV_DMSEQ_TX_BUFFER_SIZE];
    volatile uint8_t _rx_head = 0;   /* read() takes from here */
    volatile uint8_t _rx_tail = 0;   /* the pump puts here */
    volatile uint8_t _tx_head = 0;   /* write() puts here */
    volatile uint8_t _tx_tail = 0;   /* the pump takes from here */
    uint8_t _s = 0;                  /* sequence bit of the frame posted */
    uint8_t _last_h = 1;             /* sequence bit of the last host payload taken */
    bool _started = false;
    bool _posted = false;            /* a frame is in data0, not answered yet */
    bool _syn = true;                /* no valid answer since begin() */
    bool _long = false;              /* the posted frame reaches data1 */
    volatile bool _data_posted = false; /* the posted frame carries data (flush() waits for it) */
    enum : uint8_t { HOST_ABSENT, HOST_PRESENT, HOST_UNSURE };
    volatile uint8_t _state = HOST_ABSENT; /* present: answered within CH32RV_DMSEQ_PRESENT_MS */
    uint32_t _unsure_until = 0;      /* HOST_UNSURE until then */
    volatile bool _busy = false;     /* a call is pumping: the interrupt keeps off */
    uint32_t _seen_ms = 0;           /* when the mailbox was last looked at */
    uint8_t _gap = 0;                /* queue index where bytes were dropped ... */
    volatile bool _gap_pending = false; /* ... not told yet: D on the frame from there */
    uint32_t _w0 = 0, _w1 = 0;       /* the posted frame, to post again */
    uint32_t _answer_ms = 0;         /* when the last valid answer came */
    uint32_t _repost_ms = 0;         /* when the frame last went up again */

    uint8_t rx_used(void) const;
    uint8_t tx_used(void) const;
    void post(const uint8_t *p, uint8_t n, bool dropped);
    void repost(void);
    void pump(void);
    void pump_call(void);
    void drop(void);
};

}  // namespace arduino

extern arduino::CH32RVSerialDMSeq SerialDMSeq;
