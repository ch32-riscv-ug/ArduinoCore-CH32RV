/* A whole GPIO port (16 inputs) sampled into RAM by DMA - a logic analyzer's
 * front end. Every family: CH32H415-H417 measured, the others built and not
 * yet run (the timer and DMA channel each uses: CH32RVLogicCapture.cpp).
 *
 *     CH32RVLogicCapture logic;
 *     static uint16_t buf[32768];
 *     logic.begin(CH32RVLogicPort::E, 10000000);          // port, samples per second
 *     logic.startContinuous(buf, 32768);      // halves of 16384, in turn
 *     if (const uint16_t *half = logic.readBuffer()) { ... }  // from loop()
 *
 *     uint32_t rate = logic.captureBurst(buf, 32768);   // one burst, fast
 *
 * Each sample is the port's input register (bit n = Pxn), whatever the pins'
 * modes; set them as inputs (or leave them in whatever use they have).
 *
 * Two ways, measured on CH32H417 at HCLK 100 MHz:
 *  - Continuous: TIM6's update requests DMA2 channel 8 (DMAMUX request 122),
 *    which reads the port into a circular buffer. A DMA transfer from a port
 *    takes 8 HCLK clocks and a request that comes while one is in progress is
 *    dropped, so one channel stops at F_CPU / 8 = 12.5 MS/s. With the USB
 *    streaming the buffer at the same time it loses samples below that too:
 *    the USB and this DMA contend whenever they are in the same 128 KB SRAM
 *    bank (a ring in one bank: 151 ppm of a 100 kHz PWM's periods at 9.09
 *    MS/s; the ring's halves on either side of a bank boundary: none at up to
 *    11.1 MS/s). begin() clamps to F_CPU / 11 for now; where the buffer goes
 *    and a two-channel 20 MS/s mode are being worked out - measurements in
 *    docs/dev/h417-capture.ja.md.
 *  - Burst (captureBurst()): the DMA copies the port back to back with no
 *    timer, 5 HCLK clocks a sample = 20 MS/s, for up to 65535 samples. The
 *    interval is the DMA's, not a timer's: when the CPU or another DMA uses
 *    the bus at the same time a sample comes a clock late (16-bit: 6 of ~320
 *    PWM periods were off by a few samples). Interrupts are off while it
 *    runs.
 *
 * The timer (TIM6 where there is a basic one, else TIM2/3/4 - see the .cpp)
 * is taken through the core's timer resource manager (CH32RVTimer.h), so
 * analogWrite() / tone() / Servo leave it alone and the other way round: on
 * the small parts, whose TIM2 also drives PWM and tone(), begin() fails while
 * they hold it - but on CH32V006 / V007 / M007 it takes TIM3, which drives no
 * pad, for rates from F_CPU / 65536 (733 Hz) up while that is free. Only the low 16 pins of the 24-pin ports (X033/X035,
 * X305/X315) are sampled.
 * The buffer must be in RAM the DMA reaches (globals and statics). */
#pragma once

#include <Arduino.h>

#include "internal/ch32rv_logic_dma.h"   /* the timer and DMA channel by family, CH32RVLogicPort */
#define CH32RV_LOGIC_CAPTURE 1

#include "CH32RVTimer.h"


#if CH32RV_LOGIC_DMAMUX
/* CH32H41x: the 16 UHSIF data lines instead of a port (CH32RVUhsif). Sample
 * bit n = DATAn: PD10-PD15, PF0-PF2, PC6-PC9, PA13-PA15. */
enum class CH32RVLogicUhsif : uint8_t { Data = 0 };
#endif

class CH32RVLogicCapture {
public:
    /* The fastest continuous rate that kept every sample: F_CPU / 11. */
    static constexpr uint32_t maxContinuousRate() { return CH32RV_HCLK_HZ / 11u; }

    /* `sampleRate` is clamped to maxContinuousRate() and rounded to what the
     * timer reaches (F_CPU / an integer); sampleRate() says what it got. False
     * when the port does not exist or the timer is held by someone else. */
    bool begin(CH32RVLogicPort port, uint32_t sampleRate);
#if CH32RV_LOGIC_DMAMUX
    /* The UHSIF data lines, at SYSCLK / n or the 480 MHz USBHS PLL / n
     * (200, 160, 133, 120, 100 ... 6.25 MS/s), every sample kept. startContinuous() takes
     * 64..65472 samples, a multiple of 64, 32-byte aligned, and each half
     * must last 20 us or more (8000 samples at 200 MS/s); captureBurst() is
     * not offered (0). No timer is used. startRing() takes more: 2, 4, ...
     * 16 blocks of up to 32736 samples each (a multiple of 32, 20 us or
     * more). */
    static constexpr uint32_t maxUhsifRate() { return CH32RV_CLOCK_SYSCLK_HZ / 2u; }
    bool begin(CH32RVLogicUhsif lines, uint32_t sampleRate);
#endif
    void end();
    uint32_t sampleRate() const { return _rate; }
    /* The timer it paces with (TIM6, TIM4, TIM3 or TIM2 by family). */
    static uint8_t timer();

    /* Fill `buffer` round and round, `samples` 16-bit values (even, up to
     * 65534); each half is handed over when full. */
    bool startContinuous(uint16_t *buffer, uint32_t samples);
    void stop();
    /* The half filled since the last call (samples / 2 values), or nullptr. */
    const uint16_t *readBuffer();
    /* Halves filled again before the sketch took them (their data is lost). */
    uint32_t overruns() const { return _overruns; }
    uint32_t halvesFilled() const { return _filled; }

    /* A deeper ring for streaming (to USB, to a card): `buffer` of `samples`
     * values in `blocks` blocks (2..16; samples a multiple of 2 x blocks, up
     * to 65534 - on CH32RVLogicUhsif::Data see begin()), filled round and
     * round like startContinuous(). readBlock()
     * hands over the next full block in order, or nullptr; it stays as it
     * was until the capture comes round to it again - a block's time at the
     * least, blocks - 1 blocks' while the reader keeps up. A reader that falls
     * blocks - 1 behind skips ahead to the oldest block still whole and the
     * skipped blocks are counted (blockOverruns()). Use readBlock() or
     * readBuffer(), not both. */
    bool startRing(uint16_t *buffer, uint32_t samples, uint8_t blocks);
    const uint16_t *readBlock();
    uint32_t blockSamples() const;
    uint32_t blockOverruns() const;
    /* Samples the DMA has written since the start (startContinuous() or
     * startRing()), from the halves done and the DMA's count; whole blocks
     * (halves) on CH32RVLogicUhsif::Data. Wraps at 2^32; the ring goes on. */
    uint32_t samplesWritten() const;

    /* One burst of `samples` (1..65535) at the DMA's own speed, no timer;
     * returns the rate it ran at (samples per second, from the time taken),
     * 0 on bad arguments or when the DMA did not finish. Stops a continuous
     * capture first. */
    uint32_t captureBurst(uint16_t *buffer, uint16_t samples);

private:
    friend struct CH32RVLogicUhsifBackend;
    friend struct CH32RVLogicCaptureIrq;   /* the DMA's interrupt, CH32RVLogicCapture.cpp */
    void isr();
    struct Backend {
        bool (*start)(CH32RVLogicCapture &, uint16_t *, uint32_t samples, uint8_t blocks);
        uint32_t (*written)();
        uint32_t (*recover)(CH32RVLogicCapture &);   /* blocks lost to a stop, now running again; 0: nothing was wrong */
        void (*stop)(CH32RVLogicCapture &);
        void (*end)(CH32RVLogicCapture &);
    };

    static void quiesce(void *context, uint8_t timer, uint8_t channel);
    void halfFilled(uint8_t k);
    bool opened(CH32RVLogicPort port);

    uint32_t _port = 0;           /* the INDR address */
    uint32_t _rate = 0;
    const CH32RVTimerOwner _owner = {this, quiesce, this};   /* the manager keeps a pointer */
    CH32RVTimerLease _lease = {};
#if CH32RV_LOGIC_DMAMUX
    const Backend *_backend = nullptr;   /* set by begin(CH32RVLogicUhsif::Data, ...) */
    void setBackend(const Backend *b) { _backend = b; }
#else
    /* No UHSIF: no pointer either (CH32V003 has 2 KB of RAM; four more bytes
     * here pushed LogicPulseDecode's .bss into the stack). */
    static constexpr const Backend *_backend = nullptr;
    void setBackend(const Backend *) {}
#endif
    bool _begun = false, _running = false;
#if CH32RV_LOGIC_SLTIM
    bool _sltim = false;          /* begin() took TIM3 (internal/ch32rv_sltim.h), not TIM2 */
#endif
    uint16_t *_buf = nullptr;
    uint32_t _half = 0;
    volatile uint8_t _ready = 0, _last = 0;
    volatile uint32_t _overruns = 0, _filled = 0;
};
