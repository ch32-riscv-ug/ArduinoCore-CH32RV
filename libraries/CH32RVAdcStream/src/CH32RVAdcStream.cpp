/* CH32RVAdcStream: an ADC in continuous (and, with several pins, scan) mode,
 * its results moved by its DMA channel into one circular buffer whose halves
 * the half-transfer and transfer-complete interrupts hand over in turn. ADC1,
 * and on X305 / X315 any of the four, a stream each (`_adc`, a constant 0
 * elsewhere). The
 * DMA channel, its interrupt and the ADC's stops are the core's
 * (internal/ch32rv_adc_run.h); the triggered runs are
 * CH32RVAdcStreamTrigger.cpp's.
 *
 * The ADC is the STM32F1-shaped one every family here has (ch32rv_registers.h).
 * analogRead() brings the ADC up (clock divider, calibration); this file only
 * changes the sequence, the sample time and the mode, and end() puts back
 * what analogRead() expects. */
#include "CH32RVAdcStream.h"

#include "ch32rv_priority.h"
#include "internal/ch32rv_adc_run.h"

static CH32RVAdcStream *active;            /* ADC1's */

#if defined(CH32RV_ADC_MULTI)
struct CH32RVAdcStreamIrq {
    static void run(void *stream) { ((CH32RVAdcStream *)stream)->isr(); }
};
#endif

bool CH32RVAdcStream::begin(pin_size_t pin, uint32_t rate)
{
    return begin(&pin, 1, rate);
}

bool CH32RVAdcStream::begin(const pin_size_t *pins, uint8_t count, uint32_t rate)
{
    if (!pins || count == 0 || count > MAX_PINS || rate == 0) {
        log_e("CH32RVAdcStream: begin() takes 1..%u pins and a rate above 0", (unsigned)MAX_PINS);
        return false;
    }
    end();
    for (uint8_t i = 0; i < count; i++) {
        const pin_size_t pad = CH32RV_PIN_RESOLVE(pins[i]);
        const unsigned channel = CH32RV_PIN_TO_ADC_CHANNEL(pad);
        if (channel == NOT_AN_ANALOG_PIN) {
            log_e("CH32RVAdcStream: %s is no ADC input", digitalPinToName(pins[i]));
            return false;
        }
#if defined(CH32RV_ADC_MULTI)
        const uint8_t adc = (uint8_t)(CH32RV_PIN_TO_ADC_INSTANCE(pad) - 1u);
        if (i == 0) {
            _adc = adc;
        } else if (adc != _adc) {
            log_e("CH32RVAdcStream: %s is on ADC%u, the pins before it on ADC%u: a stream takes one ADC's pins",
                  digitalPinToName(pins[i]), adc + 1u, _adc + 1u);
            return false;
        }
#endif
        _channels[i] = (uint8_t)channel;
#if !defined(CH32RV_ADC_MULTI)
        /* analogRead() starts and calibrates the ADC and puts the pad in analog mode. */
        (void)analogRead(pins[i]);
#endif
    }
    _count = count;
    if (!ch32rv_adc_dma_take(_adc)) {
        log_e("CH32RVAdcStream: the ADC's DMA channel is used by something else");
        return false;
    }
#if defined(CH32RV_ADC_MULTI)
    /* ADC1's vector is the core's (ch32rv_adc_run.c); the others' may be
     * another library's (I2S on SPI3), so they are attached when wanted. */
    if (_adc && !ch32rv_irq_attach(CH32RV_ADC_DMA_IRQ(_adc), CH32RVAdcStreamIrq::run, this)) {
        log_e("CH32RVAdcStream: ADC%u's DMA interrupt is another library's (I2S on SPI3)", _adc + 1u);
        ch32rv_adc_dma_give(_adc);
        return false;
    }
    /* Only now: another stream may have been running on this ADC. */
    for (uint8_t i = 0; i < count; i++) {
        (void)analogRead(pins[i]);
    }
#endif

    /* Fastest first: the first step at or below the rate is the one. */
    _step = 7;
    _rate = 0;
    for (uint8_t step = 0; step < 8; step++) {
        const uint32_t got = measure(step);
        if (got == 0) {
            continue;
        }
        if (got <= rate || step == 7) {
            _step = step;
            _rate = got;
            break;
        }
    }
    if (_rate == 0) {
        log_e("CH32RVAdcStream: the ADC did not convert while measuring its rate");
        giveChannel();
        return false;
    }
    configure(_step);
    _begun = true;
    return true;
}

/* The sequence (the pins in order) and every one of their sample times at
 * `step`; single conversion mode, no DMA yet. */
bool CH32RVAdcStream::configure(uint8_t step)
{
    uint32_t smpr1 = CH32RV_ADC_SAMPTR1_AT(CH32RV_ADC_UNIT(_adc)), smpr2 = CH32RV_ADC_SAMPTR2_AT(CH32RV_ADC_UNIT(_adc));
    uint32_t sq = 0;
    for (uint8_t i = 0; i < _count; i++) {
        const uint8_t c = _channels[i];
        if (c < 10u) {
            smpr2 = (smpr2 & ~(7u << (3u * c))) | ((uint32_t)step << (3u * c));
        } else {
            smpr1 = (smpr1 & ~(7u << (3u * (c - 10u)))) | ((uint32_t)step << (3u * (c - 10u)));
        }
        sq |= (uint32_t)c << (5u * i);
    }
    CH32RV_ADC_STEP_MODE(step);
    CH32RV_ADC_SAMPTR1_AT(CH32RV_ADC_UNIT(_adc)) = smpr1;
    CH32RV_ADC_SAMPTR2_AT(CH32RV_ADC_UNIT(_adc)) = smpr2;
    CH32RV_ADC_RSQR3_AT(CH32RV_ADC_UNIT(_adc)) = sq;
    CH32RV_ADC_RSQR2_AT(CH32RV_ADC_UNIT(_adc)) = 0;
    CH32RV_ADC_RSQR1_AT(CH32RV_ADC_UNIT(_adc)) = (uint32_t)(_count - 1u) << 20;
    CH32RV_ADC_CTLR1_AT(CH32RV_ADC_UNIT(_adc)) = ch32rv_adc_ctlr1_with(CH32RV_ADC_UNIT(_adc), (_count > 1 ? CH32RV_ADC_CTLR1_SCAN : 0u) | (uint32_t)_disc << 11);
    watchdogApply();
    dualControl(DUAL_CONFIGURE);
    return true;
}

/* Rounds per second at `step`, from two runs: the rate is the difference in
 * conversions over the difference in time, so what both runs pay once - the
 * ADC's first conversion after the start, the calls around it - drops out.
 * One run of 64 conversions counted that in and came out 4 % slow on a
 * CH32X035 (960 Hz for a 1 kHz wave, 2026-11-12). 0 if the DMA never finished. */
uint32_t CH32RVAdcStream::measure(uint8_t step)
{
    configure(step);
    const uint16_t n1 = (uint16_t)(32u / _count * _count);
    const uint16_t n2 = (uint16_t)(544u / _count * _count);
    const uint32_t dt1 = ch32rv_adc_timed_run(_adc, n1);
    const uint32_t dt2 = dt1 ? ch32rv_adc_timed_run(_adc, n2) : 0u;
    if (dt2 <= dt1) {
        return 0;
    }
    return (uint32_t)((uint64_t)(n2 - n1) * 1000000u / (dt2 - dt1) / _count);
}

bool CH32RVAdcStream::setDiscontinuous(uint8_t n)
{
    if (!_begun || _running || _trigger == 0 || _dual || n > _count) {
        log_e("CH32RVAdcStream: setDiscontinuous() takes 0 .. the pin count, after beginTimer() or beginExternal()");
        return false;
    }
    _disc = n ? (uint8_t)(1u | (n - 1u) << 2) : 0u;   /* DISCEN (bit 11), DISCNUM n - 1 (13..15) */
    configure(_step);
    return true;
}

void CH32RVAdcStream::giveChannel()
{
#if defined(CH32RV_ADC_MULTI)
    if (_adc) {
        ch32rv_irq_detach(CH32RV_ADC_DMA_IRQ(_adc));
    }
#endif
    ch32rv_adc_dma_give(_adc);
}

void CH32RVAdcStream::end()
{
    stop();
    _disc = 0;
    triggerControl(TRIGGER_END);
    if (!_begun) {
        return;
    }
    dualControl(DUAL_END);
    averageEnd();
#if defined(CH32RV_ADC_MULTI)
    scanEnd();
    followControl(FOLLOW_END);
#endif
    ch32rv_adc_restore(_adc);
    giveChannel();
    _begun = false;
}

bool CH32RVAdcStream::startContinuous(uint16_t *buf0, uint16_t *buf1, uint16_t samples)
{
    if (buf1 != buf0 + samples) {
        log_e("CH32RVAdcStream: the two halves must be one array (buf1 == buf0 + samples)");
        return false;
    }
    return startContinuous(buf0, samples);
}

bool CH32RVAdcStream::startContinuous(uint16_t *buffer, uint16_t samples)
{
    /* Dual: each DMA transfer is a word, ADC1's value and ADC2's. */
    const uint8_t per = valuesPerRound(), each = _dual ? 2u : 1u;
    if (!_begun || !buffer || samples < per || samples % per != 0 || samples % each != 0 || samples > 32767u) {
        log_e("CH32RVAdcStream: %s", !_begun ? "startContinuous() before begin()"
                                             : "the buffer must be a whole number of rounds of the pins, up to 32767 samples");
        return false;
    }
    stop();
#if defined(CH32RV_ADC_MULTI)
    if (_front && !followControl(FOLLOW_CHECK)) {
        return false;
    }
#endif
    _buf = buffer;
    _samples = samples;
    _ready = 0;
    _last = 0;
    _overruns = _filled = 0;
    if (_adc == 0) {
        active = this;
        ch32rv_adc_run_link();
    }
    configure(_step);
    ch32rv_adc_halt(_adc);
    CH32RV_ADC_DMA_MUX();
    CH32RV_ADC_DMA_PADDR(_adc) = (uint32_t)(uintptr_t)&CH32RV_ADC_RDATAR_AT(CH32RV_ADC_UNIT(_adc));
    CH32RV_ADC_DMA_MADDR(_adc) = (uint32_t)(uintptr_t)buffer;
    CH32RV_ADC_DMA_CNTR(_adc) = (uint32_t)samples * 2u / each;
    CH32RV_ADC_DMA_CFGR(_adc) = CH32RV_ADC_DMA_MINC | CH32RV_ADC_DMA_CIRC |
                          (_dual ? CH32RV_ADC_DMA_16BIT * 2u : CH32RV_ADC_DMA_16BIT) | CH32RV_ADC_DMA_PL_HI |
                          CH32RV_ADC_DMA_HTIE | CH32RV_ADC_DMA_TCIE | CH32RV_ADC_DMA_EN;
    _running = true;
    ch32rv_irq_enable(CH32RV_ADC_DMA_IRQ(_adc));
    dualControl(DUAL_START);
#if defined(CH32RV_ADC_MULTI)
    if (_front) {
        followControl(FOLLOW_START);         /* its front starts it */
        return true;
    }
#endif
    if (!triggerControl(TRIGGER_START)) {
        uint32_t mode = ch32rv_adc_arm(_adc);
#ifdef CH32RV_ADC_DUAL_SLOW_INTERLEAVED
        if (_slow) {
            mode &= ~CH32RV_ADC_CTLR2_CONT;  /* the manual: no CONT in slow interleaved, it goes on by itself */
        }
#endif
        ch32rv_adc_go(_adc, mode);
    }
    return true;
}

void CH32RVAdcStream::stop()
{
    if (!_running) {
        return;
    }
#if defined(CH32RV_ADC_MULTI)
    followControl(FOLLOW_STOP);
#endif
    ch32rv_irq_disable(CH32RV_ADC_DMA_IRQ(_adc));
    if (!triggerControl(TRIGGER_STOP)) {
        ch32rv_adc_halt(_adc);
    }
    dualControl(DUAL_STOP);
    _running = false;
}

const uint16_t *CH32RVAdcStream::readBuffer()
{
    noInterrupts();
    const uint8_t r = _ready;
    uint8_t take = 0xFF;
    if (r) {
        /* The older one first when both are waiting (the newer is then
         * being overwritten - already counted). */
        take = (r == 3u) ? (uint8_t)(_last ^ 1u) : (uint8_t)(r == 1u ? 0u : 1u);
        _ready = (uint8_t)(r & ~(1u << take));
    }
    interrupts();
    CH32RV_ADC_DMA_DONE();
    if (take == 0xFF) {
        return nullptr;
    }
    uint16_t *half = _buf + (size_t)take * _samples;
    if (_dual) {
        dualTake(half);
    }
    return half;
}

void CH32RVAdcStream::isr()
{
    const uint32_t f = CH32RV_ADC_DMA_INTFR(_adc);
    CH32RV_ADC_DMA_INTFCR(_adc) = f & CH32RV_ADC_DMA_ALL(_adc);
    /* Half-transfer: the first half is full; transfer-complete: the second.
     * Both at once (an interrupt held off for a whole half) - first, then second. */
    for (uint8_t half = 0; half < 2; half++) {
        if (!(f & (half == 0 ? CH32RV_ADC_DMA_HTIF(_adc) : CH32RV_ADC_DMA_TCIF(_adc)))) {
            continue;
        }
        if (_ready & (1u << half)) {
            _overruns++;                     /* the sketch still had not taken it */
        }
        _ready |= (uint8_t)(1u << half);
        _last = half;
        _filled++;
    }
}

uint32_t CH32RVAdcStream::conversions() const
{
    if (!_running || !_count) {
        return 0;
    }
    const uint32_t total = (uint32_t)_samples * 2u;
    uint32_t laps, remaining, pending;
    /* The counter and the wrap's flag read together: a wrap between them
     * would count its lap twice or not at all. */
    for (;;) {
        noInterrupts();
        pending = CH32RV_ADC_DMA_INTFR(_adc) & CH32RV_ADC_DMA_TCIF(_adc);
        laps = _filled / 2u;             /* halves alternate: every second one ends a lap */
        remaining = CH32RV_ADC_DMA_CNTR(_adc);
        const uint32_t again = CH32RV_ADC_DMA_INTFR(_adc) & CH32RV_ADC_DMA_TCIF(_adc);
        interrupts();
        if (again == pending) {
            break;
        }
    }
    if (pending) {
        laps++;                          /* wrapped, its interrupt still to run */
    }
    const uint32_t each = _dual ? 2u : 1u;
    const uint32_t written = remaining * each >= total ? 0u : total - remaining * each;
    return (laps * total + written) / valuesPerRound();
}

/* No trigger linked: nothing to do (CH32RVAdcStreamTrigger.cpp has the real
 * one; the library is an archive, so it comes only with beginTimer() /
 * beginExternal()). */
__attribute__((weak)) void CH32RVAdcStream::watchdogApply()
{
}

__attribute__((weak)) void CH32RVAdcStream::dualControl(uint8_t op)
{
    (void)op;
}

__attribute__((weak)) void CH32RVAdcStream::dualTake(uint16_t *half)
{
    (void)half;
}

__attribute__((weak)) bool CH32RVAdcStream::triggerControl(uint8_t op)
{
    (void)op;
    return false;
}

#if defined(CH32RV_ADC_MULTI)
/* CH32RVAdcStreamFollow.cpp's and CH32RVAdcStreamScan.cpp's, linked with
 * follow() and setScanOutput(). */
__attribute__((weak)) bool CH32RVAdcStream::followControl(uint8_t op)
{
    (void)op;
    return true;
}

__attribute__((weak)) void CH32RVAdcStream::scanEnd()
{
}
#else
struct CH32RVAdcStreamIrq {
    static void run(CH32RVAdcStream *stream) { stream->isr(); }
};
#endif

extern "C" void ch32rv_adc_stream_irq(void)
{
    if (active) {
        CH32RVAdcStreamIrq::run(active);
    } else {
        CH32RV_ADC_DMA_INTFCR(0) = CH32RV_ADC_DMA_ALL(0);
    }
}

/* No moving average linked (CH32RVAdcStreamAverage.cpp): nothing to turn off. */
__attribute__((weak)) void CH32RVAdcStream::averageEnd()
{
}
