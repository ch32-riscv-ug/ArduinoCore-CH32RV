/* Patterns out on the pins of one GPIO port by DMA, paced by a timer - the
 * output side of CH32RVLogicCapture, on the same timer and DMA channel
 * (internal/ch32rv_logic_dma.h), so one of the two at a time. Every family.
 *
 *     CH32RVLogicOutput out;
 *     out.begin(CH32RVLogicPort::C, 100000, 0x00FF);   // port, samples per second, the pins it drives
 *     static uint32_t buf[256];
 *     for (int i = 0; i < 256; i++) buf[i] = out.sample(i);   // PC0-PC7 count up
 *     out.play(buf, 256);                       // once; busy() / wait()
 *     out.startContinuous(buf, 256);            // round and round; refill with writeBuffer()
 *     uint32_t rate = out.playBurst(buf, 256);  // once, as fast as the DMA goes
 *
 * Each sample is a word for the port's set / reset register (BSHR): the pins
 * given to begin() follow it and nothing else on the port moves - another
 * output there, a pull on an input, an alternate function. sample(value)
 * makes the word from a value whose bit n is Pxn. begin() makes those pins
 * push-pull outputs.
 *
 * The timer comes from the core's timer manager (CH32RVTimer.h), as for the
 * capture: on the small parts, whose TIM2 also drives analogWrite() and
 * tone(), begin() fails while they hold it. The channel's interrupt is
 * attached at run time (ch32rv_irq_attach()): begin() fails in a sketch that
 * links CH32RVLogicCapture, whose handler owns that vector. The buffer must
 * be in RAM (globals and statics). */
#pragma once
#include <Arduino.h>
#include "CH32RVTimer.h"
#include "internal/ch32rv_logic_dma.h"

class CH32RVLogicOutput {
public:
    /* begin()'s ceiling: F_CPU / 11, as the capture's (the DMA moves one
     * word a timer update). */
    static constexpr uint32_t maxRate() { return CH32RV_HCLK_HZ / 11u; }
    /* `pins`: a mask of the port's pins (bit n = Pxn) made push-pull outputs
     * and driven by the samples. `sampleRate` is clamped to maxRate() and
     * rounded to what the timer reaches; sampleRate() says what it got. False
     * when the port or a pin does not exist, or the timer, the channel or its
     * interrupt is held by someone else. */
    bool begin(CH32RVLogicPort port, uint32_t sampleRate, uint16_t pins);
    void end();
    uint32_t sampleRate() const { return _rate; }
    uint16_t pins() const { return _pins; }
    /* The timer it paces with (TIM6, TIM4, TIM3 or TIM2 by family). */
    static uint8_t timer();
    /* The word that puts `value` on the pins (bit n = Pxn; the other bits are
     * ignored). */
    uint32_t sample(uint16_t value) const
    {
        return (uint32_t)(value & _pins) | ((uint32_t)(uint16_t)(~value & _pins) << 16);
    }

    /* Once: `count` samples (1..65535), one a timer update; returns at once.
     * The pins keep the last sample. */
    bool play(const uint32_t *samples, uint32_t count);
    bool busy() const { return _running; }
    void wait() const;
    /* Round and round: `count` samples (even, 2..65534). writeBuffer() hands
     * over the half that has just gone out (count / 2 words) to be refilled
     * before the DMA comes back to it, or nullptr. */
    bool startContinuous(uint32_t *buffer, uint32_t count);
    uint32_t *writeBuffer();
    /* Halves that went out again before the sketch took them (the old
     * samples went out once more). */
    uint32_t underruns() const { return _underruns; }
    uint32_t halvesSent() const { return _sent; }
    /* Once, back to back at the DMA's own speed, no timer, interrupts off
     * while it runs: `count` samples (1..65535); returns the rate it ran at
     * (samples per second, from the time taken), 0 on bad arguments or when
     * the DMA did not finish. */
    uint32_t playBurst(const uint32_t *samples, uint16_t count);
    void stop();

private:
    friend struct CH32RVLogicOutputIrq;
    void isr();
    static void quiesce(void *context, uint8_t timer, uint8_t channel);
    void startPaced(const uint32_t *samples, uint32_t count, uint32_t extra);
    void stopTimer();
    void releaseTimer();
    uint32_t _bshr = 0;
    uint32_t _rate = 0;
    const CH32RVTimerOwner _owner = {this, quiesce, this};   /* the manager keeps a pointer */
    CH32RVTimerLease _lease = {};
    uint16_t _pins = 0;
    bool _begun = false;
#if CH32RV_LOGIC_SLTIM
    bool _sltim = false;          /* begin() took TIM3 (internal/ch32rv_sltim.h), not TIM2 */
#endif
    volatile bool _running = false;
    bool _circular = false;
    uint32_t *_buf = nullptr;
    uint32_t _half = 0;
    volatile uint8_t _free = 0, _last = 0;
    volatile uint32_t _underruns = 0, _sent = 0;
};
