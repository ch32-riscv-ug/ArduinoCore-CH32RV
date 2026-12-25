/* CH32RVAdcInjected: an ADC's injected group (CH32RVAdcInjected.h): ADC1's, on X305 / X315 any of the four
 * (`_adc`, a constant 0 elsewhere). */
#include "CH32RVAdcInjected.h"

#include "ch32rv_priority.h"
#include "internal/ch32rv_adc_run.h"
#include "internal/ch32rv_irq.h"
#include "internal/ch32rv_registers.h"
#include "internal/ch32rv_sltim.h"

#if defined(CH32RV_ADC_JEXTSEL_SHIFT) && defined(CH32RV_ADC_IRQ_HANDLER)
#define INJECTED_READY 1
#endif

namespace {

#define ADC_JSQR  CH32RV_REG32(CH32RV_ADC_UNIT(_adc) + 0x38u)
#define ADC_JDR(i) CH32RV_REG32(CH32RV_ADC_UNIT(_adc) + 0x3Cu + 4u * (i))
#define ADC_CTLR1 CH32RV_ADC_CTLR1_AT(CH32RV_ADC_UNIT(_adc))
#define ADC_CTLR2 CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(_adc))
#define ADC_STATR CH32RV_ADC_STATR_AT(CH32RV_ADC_UNIT(_adc))
#if defined(CH32RV_ADC_DUAL_INJECTED_SIMULTANEOUS)
#define ADC2_JSQR  CH32RV_REG32(CH32RV_ADC2_BASE + 0x38u)
#define ADC2_JDR(i) CH32RV_REG32(CH32RV_ADC2_BASE + 0x3Cu + 4u * (i))
#endif
constexpr uint32_t STATR_JEOC = 1u << 2;
constexpr uint32_t CTLR1_JEOCIE = 1u << 7, CTLR1_SCAN = 1u << 8, CTLR1_JAUTO = 1u << 10;
constexpr uint32_t CTLR2_JEXTTRIG = 1u << 15, CTLR2_JSWSTART = 1u << 21;

CH32RVAdcInjected *active[CH32RV_ADC_COUNT];   /* by their ADC */

#if defined(INJECTED_READY)
void source(uint8_t _adc, uint32_t value)
{
    const uint32_t mask = ((1u << CH32RV_ADC_JEXTSEL_BITS) - 1u) << CH32RV_ADC_JEXTSEL_SHIFT;
    ADC_CTLR2 = (ADC_CTLR2 & ~mask) | value << CH32RV_ADC_JEXTSEL_SHIFT | CTLR2_JEXTTRIG;
}
#endif

}  // namespace

struct CH32RVAdcInjectedIrq {
    static void run(void *adc) { ((CH32RVAdcInjected *)adc)->service(); }
};

extern "C" void ch32rv_adc_injected_irq(void)
{
    if (active[0]) {
        CH32RVAdcInjectedIrq::run(active[0]);
    }
}

void CH32RVAdcInjected::service()
{
#if defined(CH32RV_ADC_DUAL_ALTERNATE_TRIGGER)
    if (_dual == 2 && (CH32RV_ADC_STATR_AT(CH32RV_ADC2_BASE) & STATR_JEOC)) {
        /* ADC2's turn */
        for (uint8_t i = 0; i < _count; i++) {
            _values[_count + i] = (uint16_t)ADC2_JDR(i);
        }
        CH32RV_ADC_STATR_AT(CH32RV_ADC2_BASE) = ~STATR_JEOC;
        _rounds = _rounds + 1u;
        if (_callback) {
            uint16_t v[4];
            for (uint8_t i = 0; i < _count; i++) {
                v[i] = _values[_count + i];
            }
            _callback(v, _count);
        }
    }
#endif
    if (!(ADC_STATR & STATR_JEOC)) {
        return;
    }
    uint16_t v[8];
    for (uint8_t i = 0; i < _count; i++) {
        v[i] = (uint16_t)ADC_JDR(i);
        _values[i] = v[i];
    }
#if defined(CH32RV_ADC_DUAL_INJECTED_SIMULTANEOUS)
    if (_dual == 1) {
        /* ADC2 converted at the same moment and ends with ADC1 (the groups are the same length) */
        for (uint8_t i = 0; i < _count; i++) {
            v[_count + i] = (uint16_t)ADC2_JDR(i);
            _values[_count + i] = v[_count + i];
        }
        CH32RV_ADC_STATR_AT(CH32RV_ADC2_BASE) = ~STATR_JEOC;
    }
#endif
    ADC_STATR = ~STATR_JEOC;
    _rounds = _rounds + 1u;
    if (_callback) {
        _callback(v, (uint8_t)(_dual == 1 ? 2u * _count : _count));
    }
}

bool CH32RVAdcInjected::begin(const pin_size_t *pins, uint8_t count)
{
#if defined(INJECTED_READY)
    end();
#if defined(CH32RV_ADC_MULTI)
    _adc = pins && count ? (uint8_t)(CH32RV_PIN_TO_ADC_INSTANCE(CH32RV_PIN_RESOLVE(pins[0])) - 1u) : 0u;
#endif
    if (!pins || count == 0 || count > 4 || active[_adc]) {
        log_e("CH32RVAdcInjected: begin() takes 1..4 pins, and one injected group at a time on an ADC");
        return false;
    }
    for (uint8_t i = 0; i < count; i++) {
        const pin_size_t pad = CH32RV_PIN_RESOLVE(pins[i]);
        const unsigned channel = CH32RV_PIN_TO_ADC_CHANNEL(pad);
        if (channel == NOT_AN_ANALOG_PIN) {
            log_e("CH32RVAdcInjected: %s is no ADC input", digitalPinToName(pins[i]));
            return false;
        }
#if defined(CH32RV_ADC_MULTI)
        if (CH32RV_PIN_TO_ADC_INSTANCE(pad) - 1u != _adc) {
            log_e("CH32RVAdcInjected: %s is on ADC%u, the pins before it on ADC%u: a group takes one ADC's pins",
                  digitalPinToName(pins[i]), (unsigned)CH32RV_PIN_TO_ADC_INSTANCE(pad), _adc + 1u);
            return false;
        }
#endif
        _channels[i] = (uint8_t)channel;
        /* analogRead() starts and calibrates the ADC, puts the pad in analog mode and sets the sample times. */
        (void)analogRead(pins[i]);
    }
    _count = count;
    /* JL = count - 1; the round is the last `count` of JSQ1..JSQ4, its results JDR1.. in order. */
    uint32_t jsqr = (uint32_t)(count - 1u) << 20;
    for (uint8_t i = 0; i < count; i++) {
        jsqr |= (uint32_t)_channels[i] << (5u * (4u - count + i));
    }
    ADC_JSQR = jsqr;
    ADC_CTLR1 |= CTLR1_SCAN | CTLR1_JEOCIE;   /* SCAN: every channel of the round */
    ADC_STATR = ~STATR_JEOC;
    source(_adc, CH32RV_ADC_JSWSTART_VALUE);
    _rounds = 0;
#if defined(CH32RV_ADC_MULTI)
    if (_adc) {
        if (!ch32rv_irq_attach(ch32rv_adc_units[_adc].irqn, CH32RVAdcInjectedIrq::run, this)) {
            log_e("CH32RVAdcInjected: no interrupt slot is free for ADC%u", _adc + 1u);
            return false;
        }
    } else
#endif
    {
        ch32rv_adc_irq_link();
        ch32rv_irq_enable(CH32RV_ADC_IRQN);
    }
    active[_adc] = this;
    _begun = true;
    return true;
#else
    (void)pins;
    (void)count;
    log_e("CH32RVAdcInjected: this series' ADC has no injected group here");
    return false;
#endif
}

bool CH32RVAdcInjected::simultaneous(const pin_size_t *pins2, uint8_t count)
{
#if defined(INJECTED_READY) && defined(CH32RV_ADC_DUAL_INJECTED_SIMULTANEOUS)
    return pair(pins2, count, 1);
#else
    (void)pins2;
    (void)count;
    return false;
#endif
}

bool CH32RVAdcInjected::alternate(const pin_size_t *pins2, uint8_t count)
{
#if defined(INJECTED_READY) && defined(CH32RV_ADC_DUAL_ALTERNATE_TRIGGER) && defined(CH32RV_IRQN_ADC1_2)
    return pair(pins2, count, 2);
#else
    (void)pins2;
    (void)count;
    return false;
#endif
}

bool CH32RVAdcInjected::pair(const pin_size_t *pins2, uint8_t count, uint8_t how)
{
#if defined(INJECTED_READY) && defined(CH32RV_ADC_DUAL_INJECTED_SIMULTANEOUS)
    if (!_begun || _dual || _auto || !pins2 || count != _count || ch32rv_timer_lease_valid(&_lease)) {
        return false;
    }
#if defined(CH32RV_ADC_MULTI)
    if (_adc != 0 || _front || active[1]) {
        log_e("CH32RVAdcInjected: simultaneous() is ADC1's group with ADC2; follow() joins any of the four");
        return false;
    }
#endif
    uint8_t channels[4];
    for (uint8_t i = 0; i < count; i++) {
        const pin_size_t pad = CH32RV_PIN_RESOLVE(pins2[i]);
        const unsigned channel = CH32RV_PIN_TO_ADC_CHANNEL(pad);
        if (channel == NOT_AN_ANALOG_PIN) {
            return false;
        }
#ifdef CH32RV_PIN_TO_ADC_INSTANCE
        if (CH32RV_PIN_TO_ADC_INSTANCE(pad) != 2) {
            return false;                    /* X305 / X315: ADC2's own pads */
        }
#else
        if (channel == _channels[i]) {
            return false;                    /* one channel on both at once: the manual forbids it */
        }
#endif
        channels[i] = (uint8_t)channel;
        (void)analogRead(pins2[i]);          /* the pad in analog mode, ADC1's regular group only */
    }
    ch32rv_adc2_begin();
    /* ADC2: the same round on its channels, software-started (the manual's slave), the longest sample time
     * as analogRead() left both */
    uint32_t jsqr = (uint32_t)(count - 1u) << 20;
    for (uint8_t i = 0; i < count; i++) {
        jsqr |= (uint32_t)channels[i] << (5u * (4u - count + i));
    }
    ADC2_JSQR = jsqr;
    CH32RV_ADC_CTLR1_AT(CH32RV_ADC2_BASE) |= CTLR1_SCAN;
    const uint32_t mask = ((1u << CH32RV_ADC_JEXTSEL_BITS) - 1u) << CH32RV_ADC_JEXTSEL_SHIFT;
    CH32RV_ADC_CTLR2_AT(CH32RV_ADC2_BASE) = (CH32RV_ADC_CTLR2_AT(CH32RV_ADC2_BASE) & ~mask) |
                                            (uint32_t)CH32RV_ADC_JSWSTART_VALUE << CH32RV_ADC_JEXTSEL_SHIFT |
                                            CTLR2_JEXTTRIG;
    CH32RV_ADC_STATR_AT(CH32RV_ADC2_BASE) = ~STATR_JEOC;
    uint32_t mode = CH32RV_ADC_DUAL_INJECTED_SIMULTANEOUS;
#if defined(CH32RV_ADC_DUAL_ALTERNATE_TRIGGER)
    if (how == 2) {
        /* ADC2's rounds end on its own JEOC: its interrupt on (the shared ADC1_2 vector) */
        CH32RV_ADC_CTLR1_AT(CH32RV_ADC2_BASE) |= CTLR1_JEOCIE;
        mode = CH32RV_ADC_DUAL_ALTERNATE_TRIGGER;
    }
#endif
    ADC_CTLR1 = (ADC_CTLR1 & ~(0xFu << CH32RV_ADC_DUALMOD_SHIFT)) | (mode << CH32RV_ADC_DUALMOD_SHIFT);
    _dual = how;
    return true;
#else
    (void)pins2;
    (void)count;
    (void)how;
    return false;
#endif
}

void CH32RVAdcInjected::end()
{
    if (!_begun) {
        return;
    }
    stop();
#if defined(INJECTED_READY) && defined(CH32RV_ADC_DUAL_INJECTED_SIMULTANEOUS)
    if (_dual) {
        ADC_CTLR1 &= ~(0xFu << CH32RV_ADC_DUALMOD_SHIFT);
        CH32RV_ADC_CTLR1_AT(CH32RV_ADC2_BASE) &= ~(CTLR1_SCAN | CTLR1_JEOCIE);
        CH32RV_ADC_CTLR2_AT(CH32RV_ADC2_BASE) &= ~CTLR2_JEXTTRIG;
        _dual = 0;
    }
#endif
#if defined(INJECTED_READY)
    ADC_CTLR1 &= ~(CTLR1_JEOCIE | CTLR1_SCAN | CTLR1_JAUTO);
    _auto = false;
#if defined(CH32RV_ADC_MULTI)
    joinEnd();
    if (_adc) {
        ch32rv_irq_detach(ch32rv_adc_units[_adc].irqn);
    } else
#endif
    {
        ch32rv_irq_disable(CH32RV_ADC_IRQN);
    }
    ADC_CTLR2 &= ~CTLR2_JEXTTRIG;
#endif
    active[_adc] = nullptr;
    _begun = false;
}

bool CH32RVAdcInjected::setAutoInjection(bool on)
{
#if defined(INJECTED_READY)
    if (!_begun || ch32rv_timer_lease_valid(&_lease)) {
        return false;
    }
#if defined(CH32RV_ADC_MULTI)
    if (_front || joined()) {
        return false;                        /* the starts are the front's */
    }
#endif
    /* The manual's auto-injection: the injected group's own trigger off
     * (JEXTTRIG 0) while JAUTO starts it. */
    if (on) {
        ADC_CTLR2 &= ~CTLR2_JEXTTRIG;
        ADC_CTLR1 |= CTLR1_JAUTO;
    } else {
        ADC_CTLR1 &= ~CTLR1_JAUTO;
        source(_adc, CH32RV_ADC_JSWSTART_VALUE);
    }
    _auto = on;
    return true;
#else
    (void)on;
    return false;
#endif
}

bool CH32RVAdcInjected::convert(uint16_t *out)
{
#if defined(INJECTED_READY)
    if (!_begun || _auto || ch32rv_timer_lease_valid(&_lease)) {
        return false;
    }
#if defined(CH32RV_ADC_MULTI)
    if (_front) {
        return false;                        /* the front starts it */
    }
    const uint8_t starts = joined();
    if (starts) {
        if (!convertJoined(starts)) {
            return false;
        }
    } else
#endif
    /* alternate(): two starts, ADC1's round and ADC2's */
    for (uint8_t start = 0; start < (_dual == 2 ? 2u : 1u); start++) {
        const uint32_t before = _rounds;
        ADC_CTLR2 |= CTLR2_JSWSTART;
        const uint32_t t0 = micros();
        while (_rounds == before) {
            if (micros() - t0 > 10000u) {
                return false;
            }
        }
    }
    for (uint8_t i = 0; out && i < (_dual ? 2u * _count : _count); i++) {
        out[i] = _values[i];
    }
    return true;
#else
    (void)out;
    return false;
#endif
}

bool CH32RVAdcInjected::startTimer(uint32_t hz)
{
#if defined(INJECTED_READY) && defined(CH32RV_ADC_JTRIGGERS)
    if (!_begun || _auto || hz == 0u) {
        log_e("CH32RVAdcInjected: startTimer() needs begin(), a rate above 0 and auto-injection off");
        return false;
    }
#if defined(CH32RV_ADC_MULTI)
    if (_front) {
        log_e("CH32RVAdcInjected: startTimer() on the group this one follows");
        return false;
    }
#endif
    stop();
#if defined(CH32RV_SLTIM_BASE)
    /* The streamlined timer first: TIM1 / TIM2 stay free for PWM. HCLK straight into a 16-bit counter: from
     * HCLK / 65536 (732 Hz at 48 MHz) up. */
    static const uint8_t compares[][2] = CH32RV_ADC_JSLTIM;   /* compare, JEXTSEL value */
    const uint32_t sl = CH32RV_HCLK_HZ / hz;
    if (ch32rv_sltim_take(sl, compares[0][0])) {
        source(_adc, compares[0][1]);
        _sltim = true;
        _rate = CH32RV_HCLK_HZ / sl;
        CH32RV_SLTIM_CTLR = 1u;                                         /* CEN */
        return true;
    }
#endif
    static const uint8_t sources[][3] = CH32RV_ADC_JTRIGGERS;   /* timer, event (0 TRGO, n CCn), value */
    for (const auto &s : sources) {
        const CH32RVTimerCapability *cap = ch32rv_timer_capability_for(s[0]);
        if (!cap || s[1] > cap->channels) {
            continue;
        }
        const uint64_t cycles = ch32rv_timer_clock_hz(s[0]) / hz;
        const uint64_t span = cap->counter_bits == 32u ? 0x100000000ull : 0x10000ull;
        uint64_t prescale = (cycles + span - 1u) / span;
        if (prescale == 0u) {
            prescale = 1u;
        }
        if (prescale > 65536u || cycles < 2u) {
            continue;
        }
        const uint32_t steps = (uint32_t)(cycles / prescale);
        const CH32RVTimerRequest request = {s[0], CH32RV_TIMER_WHOLE,
                                            {(uint16_t)(prescale - 1u), steps - 1u, CH32RV_TIM_CTLR1_ARPE}};
        _lease = ch32rv_timer_try_acquire(&request, &_owner);
        if (!ch32rv_timer_lease_valid(&_lease) || !ch32rv_timer_apply_base(&_lease)) {
            ch32rv_timer_release(&_lease);
            continue;
        }
        const uint32_t base = cap->register_base;
        if (s[1] == 0u) {
            /* TRGO on each update */
            CH32RV_REG16(base + 0x04u) = (uint16_t)((CH32RV_REG16(base + 0x04u) & ~(7u << 4)) | 2u << 4);
        } else {
            /* the channel's compare halfway through each period (PWM 1, its output left off the pads) */
            const uint8_t ch = s[1];
            volatile uint16_t &mode = ch <= 2 ? CH32RV_TIM_CHCTLR1(base) : CH32RV_TIM_CHCTLR2(base);
            const unsigned shift = ((ch - 1u) & 1u) * 8u;
            mode = (uint16_t)((mode & ~(0xFFu << shift)) | (0x68u << shift));
            CH32RV_TIM_CHCVR(base, ch) = (uint16_t)(steps / 2u);
            CH32RV_TIM_CCER(base) |= (uint16_t)(1u << ((ch - 1u) * 4u));
            if (cap->kind == CH32RV_TIMER_KIND_ADVANCED) {
                CH32RV_TIM_BDTR(base) |= CH32RV_TIM_BDTR_MOE;
            }
        }
        source(_adc, s[2]);
        _rate = (uint32_t)(ch32rv_timer_clock_hz(s[0]) / (prescale * steps));
        ch32rv_timer_start(&_lease);
        return true;
    }
    log_e("CH32RVAdcInjected: no free timer of the injected triggers makes %lu Hz", (unsigned long)hz);
#else
    (void)hz;
    log_e("CH32RVAdcInjected: no timer trigger for injected conversions on this series");
#endif
    return false;
}

void CH32RVAdcInjected::stop()
{
#if defined(CH32RV_SLTIM_BASE)
    if (_sltim) {
        ch32rv_sltim_give();
        _sltim = false;
    }
#endif
    if (ch32rv_timer_lease_valid(&_lease)) {
        const CH32RVTimerCapability *cap = ch32rv_timer_capability_for(_lease.timer);
        ch32rv_timer_stop(&_lease);
        CH32RV_TIM_CCER(cap->register_base) = 0;
        CH32RV_REG16(cap->register_base + 0x04u) &= (uint16_t)~(7u << 4);
    }
    ch32rv_timer_release(&_lease);
    _rate = 0;
#if defined(INJECTED_READY)
    if (_begun && !_auto) {
        source(_adc, CH32RV_ADC_JSWSTART_VALUE);
    }
#endif
}

void CH32RVAdcInjected::onRound(Callback callback)
{
    noInterrupts();
    _callback = callback;
    interrupts();
}

#if defined(CH32RV_ADC_MULTI)
/* CH32RVAdcInjectedFollow.cpp's, linked with follow() and alternate(front). */
__attribute__((weak)) uint8_t CH32RVAdcInjected::joined()
{
    return 0;
}

__attribute__((weak)) bool CH32RVAdcInjected::convertJoined(uint8_t)
{
    return false;
}

__attribute__((weak)) void CH32RVAdcInjected::joinEnd()
{
}
#endif

uint16_t CH32RVAdcInjected::value(uint8_t i) const
{
    return i < (_dual ? 2u * _count : _count) ? _values[i] : 0;
}

uint8_t CH32RVAdcInjected::bits() const
{
    return CH32RV_ADC_BITS;
}
