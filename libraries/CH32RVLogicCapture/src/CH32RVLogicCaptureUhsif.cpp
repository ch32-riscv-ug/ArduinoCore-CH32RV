/* CH32RVLogicCapture on the CH32H41x UHSIF (CH32RVUhsif): its own file, so a
 * sketch that samples a GPIO port links none of it.
 *
 * Every clock the state machine latches the 16 data lines and pushes the
 * sample. Two threads take turns: thread 0 writes the even blocks of the
 * buffer, thread 1 the odd ones (two blocks: the halves), and the data
 * counter switches them after each block. A socket stops after each buffer until CH32RVUhsif's interrupt
 * sends it on, and drops what comes meanwhile; with two threads the other
 * one is writing then. Checked on CH32H417 (2026-11-11) by stopping and
 * reading the whole buffer: a 390.625 kHz PWM kept its period (16 samples
 * at 6.25 MS/s, 512 at 200 MS/s) across every boundary and the wrap, and a
 * marker written before the start was gone everywhere.
 *
 * States (inputs: a = DataCountHit):
 *   0 A0: left -> B0                (thread 0)
 *   1 B0: a ? -> A1 (reset, interrupt) : -> A0
 *   2 A1: left -> B1                (thread 1)
 *   3 B1: a ? -> A0 (reset, interrupt) : -> A1
 *   4 start: -> A0 (reset). A push hands over what was latched before it: the
 *     first latch goes in without one, or sample 0 is from before the start.
 * The A states do not look at the counter: a reset is not seen by the
 * decision of the state it enters. Every transition latches and pushes, so
 * the machine alternates A and B and samples every clock. A thread pushes
 * limit + 2 samples before it switches, so the limit is block - 2. */
#include "CH32RVLogicCapture.h"

#if CH32RV_LOGIC_CAPTURE && CH32RV_LOGIC_DMAMUX

#include <CH32RVUhsif.h>

static CH32RVUhsif uhsif;
static uint8_t uhsifDivider;
static CH32RVUhsifClock uhsifSource;
static uint32_t uhsifBlock;             /* samples in a block */
static uint8_t uhsifHalfBlocks;         /* blocks in half the buffer */
static uint8_t uhsifInHalf, uhsifHalf;  /* blocks filled in the half being written, and which half that is */
static volatile uint32_t uhsifDone;     /* blocks filled since the machine started */
static uint32_t uhsifBefore;            /* samples before that: what a stop lost is in it */
static volatile bool uhsifLate;         /* stopped by an interrupt that came too late */
static volatile uint32_t uhsifAt;       /* micros() at the last switch that came in time */

struct CH32RVLogicUhsifBackend {
    static bool start(CH32RVLogicCapture &lc, uint16_t *buffer, uint32_t samples, uint8_t blocks)
    {
        const uint32_t block = samples / blocks;
        /* An interrupt per block: keep them at least 20 us apart (at 200 MS/s,
         * blocks of 256 samples left the CPU nothing but the handler). */
        if (!buffer || ((uint32_t)(uintptr_t)buffer & 31u) || (blocks & 1u) || block * blocks != samples || block == 0u ||
            (block % (CH32RVUhsif::BufferUnit / 2u)) || block > CH32RVUhsif::MaxBufferBytes / 2u ||
            (uint64_t)block * 50000u < lc._rate) {
            log_e("CH32RVLogicCapture: the UHSIF needs a 32-byte aligned buffer and an even number of blocks (startContinuous(): 2) "
                  "of a multiple of 32 samples, 32736 at most, 20 us or more each");
            return false;
        }
        lc._buf = buffer;
        lc._half = samples / 2u;
        lc._ready = 0;
        lc._overruns = lc._filled = 0;
        uhsifBlock = block;
        uhsifHalfBlocks = blocks / 2u;
        uhsifBefore = 0;
        CH32RVLogicCapture *p = &lc;
        uhsif.onInterrupt([p] { switched(*p); });
        lc._running = run(buffer);
        return lc._running;
    }

    /* From the first block, whatever ran before. */
    static bool run(uint16_t *buffer)
    {
        constexpr CH32RVUhsifInput hit = CH32RVUhsifInput::DataCountHit, one = CH32RVUhsifInput::One;
        constexpr uint8_t S = CH32RVUhsif::SampleData;
        constexpr uint32_t P = CH32RVUhsif::Push, C = CH32RVUhsif::CountData,
                           R = CH32RVUhsif::ResetDataCount | CH32RVUhsif::Interrupt;
        const uint32_t t0 = CH32RVUhsif::thread(0), t1 = CH32RVUhsif::thread(1);
        const CH32RVUhsifState states[5] = {
            {{hit, one, one, one}, 0x0000, {1, S, P | C | t0}, {1, S, P | C | t0}},
            {{hit, one, one, one}, 0xAAAA, {0, S, P | C | t0}, {2, S, P | R | t1}},
            {{hit, one, one, one}, 0x0000, {3, S, P | C | t1}, {3, S, P | C | t1}},
            {{hit, one, one, one}, 0xAAAA, {2, S, P | C | t1}, {0, S, P | R | t0}},
            {{hit, one, one, one}, 0x0000, {0, S, P | CH32RVUhsif::ResetDataCount | t0}, {0, S, P | CH32RVUhsif::ResetDataCount | t0}},
        };
        const CH32RVUhsifTransition first = {4, S, t0};
        const uint32_t block = uhsifBlock;
        uhsifInHalf = uhsifHalf = 0;
        uhsifDone = 0;
        uhsifLate = false;
        uhsifAt = micros();
        return uhsif.begin(uhsifDivider, uhsifSource) && uhsif.setStates(states, 5, first) && uhsif.setDataCounter(block - 2u) &&
               uhsif.setRing(0, buffer, (uint16_t)(block * 2u), uhsifHalfBlocks, block * 4u) &&
               uhsif.setRing(1, buffer + block, (uint16_t)(block * 2u), uhsifHalfBlocks, block * 4u) && uhsif.start();
    }

    static void blockFilled(CH32RVLogicCapture &lc)
    {
        uhsifDone = uhsifDone + 1u;
        if (++uhsifInHalf == uhsifHalfBlocks) {
            uhsifInHalf = 0;
            lc.halfFilled(uhsifHalf);
            uhsifHalf ^= 1u;
        }
    }

    /* The machine has gone on to the other thread (in the interrupt, the
     * finished socket just sent on). Held off for more than a block, it has
     * switched again meanwhile, to a socket that still waited: samples are
     * gone, and from there on the buffers no longer begin where the thread's
     * turns do - every later block has a gap and two may be swapped, for
     * good. Seen by the thread that has the turn now (one switch missed) or
     * by a second buffer finished (more): stop, and let the reader have what
     * is whole; recover() starts again. */
    static void switched(CH32RVLogicCapture &lc)
    {
        blockFilled(lc);
        const uint32_t n = uhsifDone;
        const bool turn = CH32RVUhsif::state() / 2u != (n & 1u);
        const bool more = (int32_t)(uhsif.finished(0) + uhsif.finished(1) - n * uhsifBlock * 2u) > 0;
        if (!turn && !more) {
            uhsifAt = micros();
            return;
        }
        if (!more) {
            delayMicroseconds(1);                       /* the last samples of the block just left are on their way */
        }
        uhsif.stop();
        if (uhsifHalfBlocks == 1u) {                    /* the late socket has written into the block before the last */
            lc._overruns++;
            lc._ready = 0;
        }
        blockFilled(lc);                                /* the block nobody announced, whole */
        uhsifLate = true;
    }

    static uint32_t recover(CH32RVLogicCapture &lc)
    {
        if (!uhsifLate) {
            return 0;
        }
        const uint32_t before = written();
        /* Since the last switch in time two whole blocks were filled; the rest of the time until now is lost. */
        const uint32_t blocks = (uint32_t)((uint64_t)(uint32_t)(micros() - uhsifAt) * lc._rate / 1000000u / uhsifBlock);
        const uint32_t lost = blocks > 2u ? blocks - 2u : 1u;
        lc._overruns += lost;
        lc._running = run(lc._buf);
        uhsifBefore = before + lost * uhsifBlock;
        return lost;
    }

    static uint32_t written()
    {
        return uhsifBefore + uhsifDone * uhsifBlock;
    }

    static void stop(CH32RVLogicCapture &)
    {
        uhsif.stop();
        uhsifLate = false;
    }

    static void end(CH32RVLogicCapture &)
    {
        uhsif.end();
    }

    static const CH32RVLogicCapture::Backend backend;
};

const CH32RVLogicCapture::Backend CH32RVLogicUhsifBackend::backend = {start, written, recover, stop, end};

bool CH32RVLogicCapture::begin(CH32RVLogicUhsif, uint32_t sampleRate)
{
    if (sampleRate == 0) {
        log_e("CH32RVLogicCapture: a rate of 0");
        return false;
    }
    end();
    /* The nearest of SYSCLK / n and the 480 MHz USBHS PLL / n (n = 1..64),
     * up to maxUhsifRate(); SYSCLK when both are as near. */
    const CH32RVUhsifClock sources[2] = {CH32RVUhsifClock::Sysclk, CH32RVUhsifClock::UsbhsPll};
    uint32_t best = 0, bestErr = 0xFFFFFFFFu;
    for (const CH32RVUhsifClock src : sources) {
        const uint32_t hz = CH32RVUhsif::sourceHz(src);
        for (uint32_t n = 1; n <= 64; n++) {
            const uint32_t f = hz / n;
            if (f > maxUhsifRate()) {
                continue;
            }
            const uint32_t err = f > sampleRate ? f - sampleRate : sampleRate - f;
            if (err < bestErr) {
                bestErr = err;
                best = f;
                uhsifDivider = (uint8_t)(n - 1u);
                uhsifSource = src;
            }
        }
    }
    _rate = best;
    setBackend(&CH32RVLogicUhsifBackend::backend);
    _begun = true;
    return true;
}

#endif
