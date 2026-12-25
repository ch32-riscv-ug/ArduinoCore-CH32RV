/* CH32RVAdcStream::setScanOutput() (X305 / X315): the ADC counts its rounds
 * and puts the count's three bits on PA10, PA11 and PA12 (SCANCNT, the ADC
 * chosen in EXTEN_CTR.ADC_SCAN_SEL, alternate function 5). The count moves at
 * the end of a round, and a stream's start - the ADC powered down and up -
 * takes it back to 0. Linked only with setScanOutput(). */
#include "CH32RVAdcStream.h"

#include "internal/ch32rv_adc_run.h"
#include "internal/ch32rv_gpio.h"

#if defined(CH32RV_ADC_MULTI)

#define EXTEN_CTR CH32RV_REG32(0x400220C0u)
constexpr uint32_t SCAN_SEL_SHIFT = 8u, SCAN_SEL_MASK = 3u << SCAN_SEL_SHIFT;
constexpr uint32_t SCAN_AF = 5u;
constexpr uint8_t FIRST_PAD = PA10;

static const CH32RVAdcStream *shown;       /* whose count the pads carry */
static uint8_t shown_lines;

bool CH32RVAdcStream::setScanOutput(uint8_t lines)
{
    if (!_begun || _running || _trigger == 0 || lines > 3u || (shown && shown != this)) {
        log_e("CH32RVAdcStream: setScanOutput() takes 0..3 lines, after beginTimer() or beginExternal(), on one stream");
        return false;
    }
    scanEnd();
    if (lines == 0u) {
        return true;
    }
    EXTEN_CTR = (EXTEN_CTR & ~SCAN_SEL_MASK) | (uint32_t)_adc << SCAN_SEL_SHIFT;
    CH32RV_ADC_SCANCNT_AT(CH32RV_ADC_UNIT(_adc)) = ((1u << lines) - 1u) << 1;   /* SCANOE0.., the regular group's */
    ch32rv_gpio_clock_enable(CH32RV_PIN_PORT(FIRST_PAD));
    for (uint8_t i = 0; i < lines; i++) {
        ch32rv_pin_set_af((uint8_t)(FIRST_PAD + i), SCAN_AF);
        ch32rv_gpio_set_config((uint8_t)CH32RV_PIN_PORT(FIRST_PAD), (uint8_t)(CH32RV_PIN_BIT(FIRST_PAD) + i),
                               CH32RV_GPIO_CFG_AF_PP_50M);
    }
    shown = this;
    shown_lines = lines;
    return true;
}

void CH32RVAdcStream::scanEnd()
{
    if (shown != this) {
        return;
    }
    for (uint8_t i = 0; i < shown_lines; i++) {
        pinMode((pin_size_t)(FIRST_PAD + i), INPUT);
    }
    CH32RV_ADC_SCANCNT_AT(CH32RV_ADC_UNIT(_adc)) = 0;
    shown = nullptr;
}

#else

bool CH32RVAdcStream::setScanOutput(uint8_t lines)
{
    (void)lines;
    log_e("CH32RVAdcStream: setScanOutput() is X305 / X315's");
    return false;
}

#endif
