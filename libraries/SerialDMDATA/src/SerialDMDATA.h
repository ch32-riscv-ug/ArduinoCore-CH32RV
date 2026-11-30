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
 *   SerialRTT      ch32rv monitor --source rtt     two-way,  364 bytes of RAM
 *
 * The host side here is minichlink's terminal (`minichlink -T`), which this
 * core does not ship - see the README. The protocol is implemented from its
 * documented framing; no ch32fun code is used.
 *
 * Like SerialSDI, this never halts the core and uses no pin. Unlike it, a
 * write that finds no host gives up once and then stays cheap: the timeout is
 * latched into the status word, and a host that attaches later clears it.
 */
#pragma once

#include <Arduino.h>

#include "internal/ch32rv_printf.h"
#include "api/HardwareSerial.h"

#include <stdint.h>

/* How long write() waits for the probe to take the previous frame, in
 * milliseconds. On timeout the frame is dropped and the channel is marked dead
 * until a host clears it, so an unplugged debugger costs this once rather than
 * on every line.
 *
 * Two waits, because "no host" and "a slow host" look the same from here: a
 * short one until a host has taken something, and a long one after, so a host
 * that is merely late - a probe polling over USB/IP next to six others - does
 * not have lines dropped under it. Dropping is silent on the host side (a RUN
 * that never answers, a line with a hole in it), which is why it should only
 * happen when nobody is there. After a timeout the short wait applies again. */
#ifndef CH32RV_DMDATA_WAIT_MS
#define CH32RV_DMDATA_WAIT_MS 20u
#endif
#ifndef CH32RV_DMDATA_HOST_WAIT_MS
#define CH32RV_DMDATA_HOST_WAIT_MS 1000u
#endif

/* The waits are counted in polls of the register, not read off a clock: they
 * must still end with interrupts masked, where millis() stands still. One poll
 * measured about 10 cycles on CH32V003; 8 is assumed, so a wait lasts at least
 * as long as asked. */
#ifndef CH32RV_DMDATA_CYCLES_PER_POLL
#define CH32RV_DMDATA_CYCLES_PER_POLL 8u
#endif

/* Room to park what the host has sent. The register holds one three-byte frame
 * and printing overwrites it, so without somewhere to put those bytes an echo
 * loop loses two frames out of three. Anything from 3 up works; the default
 * covers a typed line. */
#ifndef CH32RV_DMDATA_RX_SIZE
#define CH32RV_DMDATA_RX_SIZE 16u
#endif

/* The offsets are bytes, and a frame has to fit with a slot left over to tell
 * full from empty. */
static_assert(CH32RV_DMDATA_RX_SIZE >= 4u && CH32RV_DMDATA_RX_SIZE <= 255u,
              "CH32RV_DMDATA_RX_SIZE must be between 4 and 255");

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

    /* False once a write has timed out with nobody collecting. It goes back to
     * true by itself when a host attaches and clears the word, so it is worth
     * re-reading rather than latching in the sketch. */
    bool alive(void);

private:
    /* What the host has sent and the sketch has not read yet. The register
     * itself holds one three-byte frame, and our own next write overwrites it,
     * so anything not taken out of it by then is gone. */
    uint8_t _rx[CH32RV_DMDATA_RX_SIZE];
    uint8_t _head = 0;            /* next byte to hand to read() */
    uint8_t _tail = 0;            /* next free slot */
    bool _started = false;
    bool _left = false;           /* we left a word with bit 7 set (a frame or the invitation) */
    bool _host = false;           /* a host has taken something since the last timeout */

    uint32_t waitPolls(void) const;

    void poll(void);
    uint8_t buffered(void) const;
};

}  // namespace arduino

extern arduino::CH32RVSerialDMDATA SerialDMDATA;
