/* Continuous ADC capture into two buffers by DMA. ADC1 on every family: its
 * request is DMA1 channel 1 (ch32-device-data index/dma.csv), channel 12 on
 * V407 / V467, and on H415 / H416 / H417 the DMAMUX routes it to channel 1. On
 * X305 / X315, whose four ADCs have pads of their own, a stream for each: the
 * pins choose the ADC. The shape is CH32RVHsAdc's:
 *
 *     CH32RVAdcStream adc;
 *     adc.begin(A0, 100000);                // pin, conversions per second
 *     static uint16_t buf[2 * 512];
 *     adc.startContinuous(buf, 512);        // DMA fills the first half, then the second, ...
 *     if (const uint16_t *full = adc.readBuffer()) { ... }   // from loop()
 *
 * The rate: the ADC converts back to back (continuous mode, no timer used),
 * so the rate is the ADC clock over the sample time plus the conversion, in
 * eight steps. Which step gives what differs between families, and the tables
 * do not say, so begin() measures every step once and takes the fastest one at
 * or below the rate asked for; sampleRate() says what it got. It is what the
 * ADC does on this part, not a promise: a free-running ADC drifts with its
 * clock like everything else.
 *
 * Free-running also sets a floor: the slowest step is the ADC clock over its
 * longest sample time, and nothing slower is possible this way - about 47,600
 * conversions per second on a CH32V307 at 96 MHz, 250,000 on a CH32X035,
 * 99,000 on a CH32V407 at 200 MHz, 198,000 on a CH32H417 (measured).
 * Ask for less and the slowest step is what you get.
 *
 * Triggered instead, a round waits for an event:
 *   - beginTimer(): a timer of the family's ADC trigger sources (TIM3's TRGO,
 *     TIM2's, a channel's compare - ch32rv_adc_trigger.h; taken through the
 *     timer manager, so false when none is free) ticks at the rate asked for,
 *     exact within its divisions of its clock and down to fractions of a
 *     hertz; the sample time is the longest that converts a round in 80 % of
 *     a tick.
 *   - beginExternal(): each edge (RISING, FALLING or CHANGE) of a pad that is
 *     the family's external trigger - any pad of bit 11 (bit 12 on X305 /
 *     X315) on most families, PD3 or PC2 on V00x, PA14 or PB6 on M030
 *     (isExternalTriggerPin()).
 * conversions() counts the rounds done since startContinuous(), so a sketch
 * can see each one land without waiting for a half to fill.
 *
 * Several pins (up to six) are converted in turn, one round per sample:
 * the buffer then holds pin 0, pin 1, ... pin 0, pin 1, ..., and
 * sampleRate() counts rounds.
 *
 * Values are the converter's own (0 .. 4095, or 0 .. 1023 on 10-bit parts),
 * without analogRead()'s scaling or calibration offset.
 *
 * Two ADCs together (dual mode; V30x, V4x7, X305 / X315, H41x - where the
 * variant has CH32RV_ADC_DUALMOD_SHIFT; CH32RVAdcStreamDual.cpp):
 *   - simultaneous(pins2, count) after a begin*(): ADC2 converts pins2[i] at
 *     the same moment ADC1 converts the begun pin i, on the same trigger. A
 *     round then holds ADC1's pin 0, ADC2's pin 0, ADC1's pin 1, ADC2's
 *     pin 1, ...; sampleRate() still counts rounds.
 *   - beginInterleaved(pin): ADC2 and ADC1 take turns on one pin, half a
 *     conversion apart, free-running at the shortest sample time: twice the
 *     fastest rate begin() reaches. readBuffer()'s half is in time order.
 *
 * Four ADCs (X305 / X315): a stream object per ADC, all at once if wanted,
 * each with its own buffer (CH32RVAdcStreamFollow.cpp):
 *   - follow(front, delay): this stream's rounds start with the other's, or
 *     `delay` ADC clocks after them. Four pins at one instant; or one signal
 *     wired to a pin of each ADC, 4 clocks apart (16 a conversion at the
 *     fastest step): four times one ADC's rate.
 *   - setScanOutput(lines): the count of rounds on PA10, PA11 and PA12, for
 *     an external analog switch (CH32RVAdcStreamScan.cpp).
 *
 * Continuous capture: the two halves alternate. A half is the sketch's from
 * readBuffer() until the next readBuffer() call; when the DMA comes back to a
 * half the sketch has not taken, it is counted in overruns() and its data is
 * lost. While the capture runs, analogRead() must not be used on its ADC;
 * end() gives the ADC back. */
#pragma once

#include <Arduino.h>
#include "internal/ch32rv_adc_trigger.h"

class CH32RVAdcStream {
public:
    static constexpr uint8_t MAX_PINS = 6;

    /* False when a pin is no ADC1 input (X305 / X315: when they are not all
     * one ADC's, or that ADC has a stream already). `rate`: conversions (rounds, with
     * several pins) per second wanted; the nearest step at or below is used.
     * Re-callable to change pins or rate. */
    bool begin(pin_size_t pin, uint32_t rate);
    bool begin(const pin_size_t *pins, uint8_t count, uint32_t rate);
    /* One round per tick of a timer at `rate` rounds per second. False when a
     * pin is no ADC1 input, no trigger timer is free, or none reaches the
     * rate (0, or faster than its clock). (CH32RVAdcStreamTrigger.cpp: linked
     * only by a sketch calling it or beginExternal().) */
    bool beginTimer(pin_size_t pin, uint32_t rate);
    bool beginTimer(const pin_size_t *pins, uint8_t count, uint32_t rate);
    /* One round per edge of `triggerPin` (`edge` RISING, FALLING or CHANGE).
     * `maxRate`: the most edges a second expected, for the sample time (the
     * longest that converts a round in 80 % of their period); 0 takes the
     * longest. False when a pin is no ADC1 input, `triggerPin` no trigger
     * pad, or `edge` one it cannot give (isExternalTriggerPin()). */
    bool beginExternal(pin_size_t pin, pin_size_t triggerPin, PinStatus edge, uint32_t maxRate = 0);
    bool beginExternal(const pin_size_t *pins, uint8_t count, pin_size_t triggerPin, PinStatus edge,
                       uint32_t maxRate = 0);
    /* Whether `pin` can be beginExternal()'s trigger on this part, for
     * `edge` (CHANGE is refused where the pad gives one edge only: V00x). */
    static bool isExternalTriggerPin(pin_size_t pin, PinStatus edge = RISING)
    {
        return ch32rv_adc_pin_trigger_valid(pin) && ch32rv_adc_pin_trigger_mode_ok((uint8_t)edge);
    }
    /* Each trigger converts the next `n` of the begun pins instead of all of
     * them (the ADC's discontinuous mode), 1 .. the pin count; 0 turns it
     * off. After beginTimer() or beginExternal(), before startContinuous();
     * false for a free-running begin() (no triggers to step by) or with
     * ADC2. The buffer holds the pins in the same order; a round takes the
     * pin count / n triggers, rounded up, and sampleRate() stays the
     * triggers'. */
    bool setDiscontinuous(uint8_t n);
    /* ADC2 alongside ADC1 (dual mode): pins2[i] at the same moment as the
     * begun pin i, `count` the begun pin count. After begin(), beginTimer()
     * or beginExternal(); before startContinuous(). False without a second
     * ADC, when a pin is no ADC2 input, or when pins2[i] is the begun pin i's
     * channel (the two may not sample one channel at once). */
    bool simultaneous(const pin_size_t *pins2, uint8_t count);
    bool simultaneous(pin_size_t pin2) { return simultaneous(&pin2, 1); }
    /* beginInterleaved()'s two forms (the ADC's fast and slow interleaved
     * modes). */
    enum Interleave : uint8_t { Fast, Slow };
    /* ADC2 and ADC1 in turn on `pin`, free-running. Fast: at the shortest
     * sample time, twice begin()'s fastest rate. Slow: a sample every 14 ADC
     * clocks - begin()'s fastest rate - each sampled for 13.5 clocks instead
     * of 1.5, for a source that charges the ADC slowly. sampleRate() says
     * which. False without a second ADC, when the pin is no input of both,
     * or (Slow) where the series has no slow interleaved mode. */
    bool beginInterleaved(pin_size_t pin, Interleave speed = Fast);
    /* X305 / X315: this stream's rounds start with `front`'s, a stream of
     * another ADC, or `delay` (0 .. 63) ADC clocks after them. After this
     * one's begin() and any begin*() of `front`; the pin counts are the same,
     * and this one takes the front's sample times and sampleRate(). `front`
     * may follow another itself: the delays add up. Several may follow one,
     * with one delay between them. Then startContinuous() on the followers
     * first, on the front last: its start starts them all, and its stop()
     * stops them all. False otherwise, and on other series. */
    bool follow(CH32RVAdcStream &front, uint8_t delay = 0);
    /* X305 / X315: the count of rounds since startContinuous(), its lowest
     * `lines` (1 .. 3) bits on PA10, PA11 and PA12: 0 during the first round,
     * up by one at the end of each. For an analog switch before the pins -
     * with 3 lines each pin reads eight signals, round n of the buffer
     * switch position n % 8. After beginTimer() or beginExternal(), whose
     * triggers leave the switch time to settle; 0 gives the pads back, as
     * end() does. One stream at a time. False otherwise, and on other
     * series. */
    bool setScanOutput(uint8_t lines);
    /* Stops a capture, frees the timer or the trigger pad, and gives the ADC
     * back to analogRead(). */
    void end();

    /* `buffer` holds 2 * `samples` values (with several pins, a multiple of
     * the pin count); the DMA fills one half, then the other. False if not
     * begun or the arguments are wrong. */
    bool startContinuous(uint16_t *buffer, uint16_t samples);
    /* CH32RVHsAdc's form: buf1 has to follow buf0 directly (the two halves of
     * one array) - this DMA has one circular buffer, not two. */
    bool startContinuous(uint16_t *buf0, uint16_t *buf1, uint16_t samples);
    void stop();
    /* The half filled since the last call, or nullptr when none is. */
    const uint16_t *readBuffer();
    /* Halves filled before the sketch took the one before them. */
    uint32_t overruns() const { return _overruns; }
    /* Halves filled since startContinuous(). */
    uint32_t buffersFilled() const { return _filled; }
    /* Rounds converted since startContinuous(): round n is at
     * buffer[(n * pins) % (2 * samples)]. */
    uint32_t conversions() const;

    /* Rounds per second: at the step begin() chose (measured), or the
     * timer's (its clock over its divisions, rounded); 0 before, and with an
     * external trigger. */
    uint32_t sampleRate() const { return _rate; }
    /* The sample-time step 0 (fastest) .. 7 chosen. */
    uint8_t sampleTimeStep() const { return _step; }
    /* The timer beginTimer() took (its number), 0 otherwise. */
    uint8_t triggerTimer() const;

    /* The ADC's analog watchdog over the stream: a converted value outside
     * low .. high (the converter's own units, as in the buffer) sets a flag
     * that watchdogTripped() returns and clears. `pinIndex` is one of the
     * begun pins (0 ..), or -1 for all of them. In hardware, at every
     * conversion: nothing to do per sample. Before or after
     * startContinuous(); false when not begun or out of range. */
    bool setWatchdog(uint16_t low, uint16_t high, int8_t pinIndex = -1);
    bool watchdogTripped();
    /* No more watching: the range is off and the flag down. */
    void clearWatchdog();

    /* M030's moving average, in hardware over every conversion of the
     * stream (all its pins together: give it one pin). `window` 32, 64 ..
     * 1024 conversions, 0 off. It is a first-order average, avg += (x - avg)
     * / window, not a box: it starts from 0 when turned on, a step settles
     * to about 37 % left after `window` conversions, and the 12-bit result
     * truncates, so a rising input settles up to window - 1 counts low (a
     * falling one reaches its value). After a begin*(); false elsewhere, or
     * for another window. (CH32RVAdcStreamAverage.cpp) */
    bool setMovingAverage(uint16_t window);
    /* The average now (the converter's units), 0 when off. */
    uint16_t movingAverage() const;
    /* `callback(above)` from the ADC's interrupt when the average is past
     * `high` (above true) or under `low` (false) - at once if it already is
     * (after setMovingAverage() it starts from 0); nullptr stops it. While
     * the average stays outside it is not called again: the side that
     * fired waits until the other one has. False when the average is off or
     * low > high. */
    bool onAverageOutside(uint16_t low, uint16_t high, void (*callback)(bool above));

private:
    friend struct CH32RVAdcStreamIrq;   /* the DMA's interrupt, CH32RVAdcStream.cpp */
    void isr();
    /* The DMA channel and, on X305 / X315, its interrupt let go. */
    void giveChannel();
    enum : uint8_t { TRIGGER_STOP, TRIGGER_START, TRIGGER_END };
    bool configure(uint8_t step);
    uint32_t measure(uint8_t step);
    uint8_t longestStep(uint32_t rate);
    /* The trigger's part of stop(), startContinuous() and end(): true when it
     * did it. A weak default returning false in CH32RVAdcStream.cpp; the real
     * one is CH32RVAdcStreamTrigger.cpp's, linked with beginTimer() /
     * beginExternal() - so a free-running stream carries none of it. */
    bool triggerControl(uint8_t op);
    /* The watchdog's settings back into CTLR1 after configure() rewrote it:
     * a weak no-op unless CH32RVAdcStreamWatchdog.cpp is linked (setWatchdog()). */
    void watchdogApply();
    /* The moving average off at end(): a weak no-op unless
     * CH32RVAdcStreamAverage.cpp is linked. */
    void averageEnd();
    /* ADC2's part of configure(), startContinuous(), stop() and end(): a weak
     * no-op unless CH32RVAdcStreamDual.cpp is linked (simultaneous() /
     * beginInterleaved()). */
    enum : uint8_t { DUAL_CONFIGURE, DUAL_START, DUAL_STOP, DUAL_END };
    void dualControl(uint8_t op);
    /* readBuffer()'s half put in time order where interleaving needs it:
     * CH32RVAdcStreamDual.cpp's, a weak no-op otherwise. */
    void dualTake(uint16_t *half);
    enum : uint8_t { DUAL_OFF, DUAL_SIMULTANEOUS, DUAL_INTERLEAVED };
#ifdef CH32RV_ADC_DUALMOD_SHIFT
    uint8_t _dual = DUAL_OFF;
    bool _slow = false;                 /* DUAL_INTERLEAVED in the slow mode */
    uint8_t _channels2[MAX_PINS] = {};
#else
    static constexpr uint8_t _dual = DUAL_OFF;   /* one ADC: every dual branch folds away */
#endif
#if defined(CH32RV_ADC_UNITS)
    uint8_t _adc = 0;                   /* 0 ADC1 .. 3 ADC4 */
    CH32RVAdcStream *_front = nullptr;  /* follow()'s */
    uint8_t _delay = 0;
    enum : uint8_t { FOLLOW_CHECK, FOLLOW_START, FOLLOW_STOP, FOLLOW_END };
    bool followControl(uint8_t op);     /* a weak no-op without CH32RVAdcStreamFollow.cpp */
    void scanEnd();                     /* CH32RVAdcStreamScan.cpp's */
#else
    static constexpr uint8_t _adc = 0;
#endif
    /* Values in the buffer per round: the pin count, twice it simultaneous,
     * one interleaved (a round is then one sample). */
    uint8_t valuesPerRound() const
    {
        return _dual == DUAL_SIMULTANEOUS ? (uint8_t)(_count * 2u) : _dual == DUAL_INTERLEAVED ? 1u : _count;
    }
    int8_t _wdIndex = -2;               /* -2 off, -1 all pins, else a pin */
    uint16_t _wdLow = 0, _wdHigh = 0;

    uint8_t _channels[MAX_PINS] = {};
    uint8_t _count = 0, _step = 0;
    uint32_t _rate = 0;
    bool _begun = false, _running = false;
    uint8_t _trigger = 0;               /* 0 free-running, 1 a timer, 2 a pad */
    uint8_t _disc = 0;                  /* setDiscontinuous()'s CTLR1 bits 11.. (DISCEN, DISCNUM) >> 11, 0 off */
    pin_size_t _triggerPin = 0;
    uint16_t *_buf = nullptr;
    uint16_t _samples = 0;
    volatile uint8_t _ready = 0;        /* bit n: half n full and not yet taken */
    volatile uint8_t _last = 0;         /* the half filled most recently */
    volatile uint32_t _overruns = 0, _filled = 0;
};
