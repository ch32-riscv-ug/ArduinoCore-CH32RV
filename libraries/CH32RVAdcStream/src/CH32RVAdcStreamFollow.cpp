/* CH32RVAdcStream::follow() (X305 / X315): one ADC's rounds started by
 * another's. The regular group of an ADC with CTLR2.REGUCON takes the start
 * of the ADC in CTLR2.CONTS, its pre-stage, as many ADC clocks later as the
 * pre-stage's CONCFG.REGUDLY says; any ADC may have any other as its
 * pre-stage, several the same one, and a follower may be one itself (the
 * delays then add up). Measured: in the same ADC clock with a delay of 0.
 *
 * A free-running pre-stage gives that start once, with its own first round,
 * not at every round: a follower runs in continuous mode beside it, in step
 * as long as both rounds take the same time - so follow() takes the pin count
 * and the sample times of the front. Linked only with follow(). */
#include "CH32RVAdcStream.h"

#include "internal/ch32rv_adc_run.h"

#if defined(CH32RV_ADC_MULTI)

static CH32RVAdcStream *followers[CH32RV_ADC_COUNT];   /* by their ADC */

bool CH32RVAdcStream::follow(CH32RVAdcStream &front, uint8_t delay)
{
    if (!_begun || _running || _trigger || _dual || !front._begun || front._running || front._dual ||
        front._adc == _adc || front._count != _count || delay > 63u) {
        log_e("CH32RVAdcStream: follow() needs two stopped streams of different ADCs with as many pins, this one from "
              "begin(), and a delay up to 63 ADC clocks");
        return false;
    }
    for (const CH32RVAdcStream *s = &front; s; s = s->_front) {
        if (s == this) {
            log_e("CH32RVAdcStream: follow() goes round in a circle");
            return false;
        }
    }
    for (const CH32RVAdcStream *s : followers) {
        if (s && s != this && s->_front == &front && s->_delay != delay) {
            log_e("CH32RVAdcStream: the followers of one stream share its delay; follow the last follower instead");
            return false;
        }
    }
    _front = &front;
    _delay = delay;
    _step = front._step;
    _rate = front._rate;
    followers[_adc] = this;
    return true;
}

bool CH32RVAdcStream::followControl(uint8_t op)
{
    switch (op) {
    case FOLLOW_CHECK:
        if (_front->_dual) {
            log_e("CH32RVAdcStream: the stream this one follows is simultaneous()");
            return false;
        }
        /* The pre-stage is the ADC's, not the group's: CH32RVAdcInjected may have set it. */
        if ((CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(_adc)) & CH32RV_ADC_CTLR2_INJECON) &&
            (CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(_adc)) & CH32RV_ADC_CTLR2_CONTS_MASK) !=
                CH32RV_ADC_CTLR2_CONTS(_front->_adc)) {
            log_e("CH32RVAdcStream: this ADC's injected group follows another ADC");
            return false;
        }
        /* Before the front: a free-running one gives its start only once. */
        for (const CH32RVAdcStream *s = _front; s; s = s->_front) {
            if (s->_running) {
                log_e("CH32RVAdcStream: startContinuous() on the followers first, the stream they follow last");
                return false;
            }
        }
        _disc = _front->_disc;
        break;
    case FOLLOW_START: {
        const CH32RVAdcStream *first = _front;
        while (first->_front) {
            first = first->_front;
        }
        const uint32_t concfg = CH32RV_ADC_CONCFG_AT(CH32RV_ADC_UNIT(_front->_adc));
        CH32RV_ADC_CONCFG_AT(CH32RV_ADC_UNIT(_front->_adc)) = (concfg & ~0x3Fu) | _delay;
        uint32_t mode = ch32rv_adc_arm(_adc) & ~CH32RV_ADC_CTLR2_CONTS_MASK;
        if (first->_trigger) {
            mode &= ~CH32RV_ADC_CTLR2_CONT;  /* a round per trigger */
        }
        CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(_adc)) = mode | CH32RV_ADC_CTLR2_ADON | CH32RV_ADC_CTLR2_REGUCON |
                                                    CH32RV_ADC_CTLR2_CONTS(_front->_adc);
        break;
    }
    case FOLLOW_STOP:
        /* Every buffer ends here, this one's too: a halt takes long enough for the next follower to run on over half
         * a buffer. The ADCs are powered down, not their DMA channels turned off: a channel turned off with a transfer
         * on its way still makes it, to the start of its buffer (measured: 1 stop in 100). */
        for (const CH32RVAdcStream *s : followers) {
            const CH32RVAdcStream *first = s;
            while (first && first != this) {
                first = first->_front;
            }
            if (first && s->_running) {
                CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(s->_adc)) &= ~CH32RV_ADC_CTLR2_ADON;
            }
        }
        CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(_adc)) &= ~CH32RV_ADC_CTLR2_ADON;
        for (CH32RVAdcStream *s : followers) {
            if (s && s->_front == this) {
                s->stop();
            }
        }
        break;
    case FOLLOW_END:
        for (CH32RVAdcStream *&s : followers) {
            if (s == this || (s && s->_front == this)) {
                s->stop();                   /* armed, its front not started */
                s->_front = nullptr;
                s = nullptr;
            }
        }
        break;
    }
    return true;
}

#else

bool CH32RVAdcStream::follow(CH32RVAdcStream &front, uint8_t delay)
{
    (void)front;
    (void)delay;
    log_e("CH32RVAdcStream: follow() needs the four ADCs of X305 / X315");
    return false;
}

#endif
