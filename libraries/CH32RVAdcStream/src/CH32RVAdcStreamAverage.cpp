/* The moving average of CH32RVAdcStream (setMovingAverage(), M030): linked
 * only with it. The core's ch32rv_adc_run.h names the registers where the
 * series has them (CH32RV_ADC_AVERAGE); the thresholds' flags come through
 * ADC1's vector (ch32rv_adc_irq.c). */
#include "CH32RVAdcStream.h"

#include "internal/ch32rv_adc_run.h"
#include "internal/ch32rv_irq.h"
#include "internal/ch32rv_registers.h"

#if defined(CH32RV_ADC_AVERAGE) && defined(CH32RV_ADC_IRQ_HANDLER)
namespace {
constexpr uint32_t K_MASK = 7u << CH32RV_ADC_AVG_K_SHIFT;
constexpr uint32_t FLAGS = CH32RV_ADC_AVG_OVIF | CH32RV_ADC_AVG_DNIF;
constexpr uint32_t ENABLES = CH32RV_ADC_AVG_OVIE | CH32RV_ADC_AVG_DNIE;
void (*volatile outside)(bool above);
}  // namespace

extern "C" void ch32rv_adc_average_irq(void)
{
    const uint32_t c3 = CH32RV_ADC_CTLR3;
    /* OVIE sits 8 above OVIF, DNIE 8 above DNIF */
    const uint32_t hit = c3 & FLAGS & ((c3 & ENABLES) >> 8);
    if (!hit) {
        return;
    }
    /* Both flags: the other side's may be left from before it was armed. */
    CH32RV_ADC_STATR = ~FLAGS;
    /* The side that fired waits for the other: a flag set again at every
     * conversion outside would otherwise call back without end. */
    const bool above = (hit & CH32RV_ADC_AVG_OVIF) != 0u;
    const uint32_t keep = CH32RV_ADC_CTLR3 & ~(ENABLES | FLAGS);
    CH32RV_ADC_CTLR3 = keep | (above ? CH32RV_ADC_AVG_DNIE : CH32RV_ADC_AVG_OVIE);
    void (*cb)(bool) = outside;
    if (cb) {
        cb(above);
    }
}
#endif

bool CH32RVAdcStream::setMovingAverage(uint16_t window)
{
#if defined(CH32RV_ADC_AVERAGE) && defined(CH32RV_ADC_IRQ_HANDLER)
    if (!_begun) {
        return false;
    }
    if (window == 0u) {
        averageEnd();
        return true;
    }
    uint8_t k = 0;
    while (k < 6u && (32u << k) != window) {
        k++;
    }
    if (k == 6u) {
        return false;
    }
    /* AVG_EN off and on again: the average starts over from 0 with the new window. */
    const uint32_t c3 = CH32RV_ADC_CTLR3 & ~(CH32RV_ADC_AVG_EN | K_MASK | FLAGS);
    CH32RV_ADC_CTLR3 = c3;
    CH32RV_ADC_CTLR3 = c3 | (uint32_t)k << CH32RV_ADC_AVG_K_SHIFT | CH32RV_ADC_AVG_EN;
    return true;
#else
    (void)window;
    return false;
#endif
}

uint16_t CH32RVAdcStream::movingAverage() const
{
#if defined(CH32RV_ADC_AVERAGE) && defined(CH32RV_ADC_IRQ_HANDLER)
    return (CH32RV_ADC_CTLR3 & CH32RV_ADC_AVG_EN) ? (uint16_t)(CH32RV_ADC_AVGDR & 0xFFFu) : 0u;
#else
    return 0;
#endif
}

bool CH32RVAdcStream::onAverageOutside(uint16_t low, uint16_t high, void (*callback)(bool above))
{
#if defined(CH32RV_ADC_AVERAGE) && defined(CH32RV_ADC_IRQ_HANDLER)
    if (!callback) {
        CH32RV_ADC_CTLR3 &= ~(ENABLES | FLAGS);
        outside = nullptr;
        return true;
    }
    if (!(CH32RV_ADC_CTLR3 & CH32RV_ADC_AVG_EN) || low > high || high > 0xFFFu) {
        return false;
    }
    CH32RV_ADC_CTLR3 &= ~(ENABLES | FLAGS);
    CH32RV_ADC_STATR = ~FLAGS;
    CH32RV_ADC_AVGTR = (uint32_t)high << 16 | low;
    outside = callback;
    ch32rv_adc_irq_link();
    ch32rv_irq_enable(CH32RV_ADC_IRQN);
    CH32RV_ADC_CTLR3 = (CH32RV_ADC_CTLR3 & ~FLAGS) | ENABLES;
    return true;
#else
    (void)low;
    (void)high;
    (void)callback;
    return false;
#endif
}

void CH32RVAdcStream::averageEnd()
{
#if defined(CH32RV_ADC_AVERAGE) && defined(CH32RV_ADC_IRQ_HANDLER)
    CH32RV_ADC_CTLR3 &= ~(CH32RV_ADC_AVG_EN | K_MASK | ENABLES | FLAGS);
    CH32RV_ADC_STATR = ~FLAGS;
    outside = nullptr;
#endif
}
