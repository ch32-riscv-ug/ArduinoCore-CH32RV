/* CH32H41x VIO18 (ch32rv_vio18.h). PWR_CTLR: VIO_SW_CR (bit 9) hands the LDO
 * to software, VSEL_VIO18 [12:10] = 0 1.2 V, 1 1.8 V, 2 2.5 V, 3 3.3 V
 * (CH32H417RM 3.4.1). Measured on the evaluation board (2026-10-21): PC0 /
 * PB0 highs of 1.36, 1.83, 2.54 and 3.31 V. */
#include "internal/ch32rv_vio18.h"

#ifdef CH32RV_HAS_VIO18

#include "pins_arduino.h"        /* CH32RV_CLKEN_PWR */
#include "internal/ch32rv_registers.h"

#define PWR_CTLR       CH32RV_REG32(0x40007000u)
#define VIO_SW_CR      (1u << 9)
#define VSEL_SHIFT     10u
#define VSEL_MASK      (7u << VSEL_SHIFT)

#if defined(CH32RV_BOARD_VIO18_DAC_PIN)
/* A board that feeds VIO18 from its own regulator, whose voltage a DAC
 * channel sets (the variant's CH32RV_BOARD_VIO18_DAC_PIN, _DAC_CODE(mv) and
 * _MIN_MV / _MAX_MV): the chip's LDO is switched off (VSEL_VIO18 111b, what
 * CH32H417RM 3.4.1 asks for when VIO18 comes from outside) and the DAC set.
 * Any millivolts in the board's range, not only the LDO's four. */
#include "internal/ch32rv_gpio.h"

static uint32_t board_mv;

bool ch32rv_vio18_set_mv(uint32_t mv)
{
    if (mv < CH32RV_BOARD_VIO18_MIN_MV || mv > CH32RV_BOARD_VIO18_MAX_MV) {
        return false;
    }
    const uint32_t pin = CH32RV_BOARD_VIO18_DAC_PIN;
    const uint8_t port = (uint8_t)CH32RV_PIN_PORT(pin);
    ch32rv_gpio_clock_enable(port);
    ch32rv_gpio_set_config(port, (uint8_t)CH32RV_PIN_BIT(pin), CH32RV_GPIO_CFG_IN_ANALOG);
    ch32rv_clock_enable(DAC);
#if CH32RV_BOARD_VIO18_DAC_PIN == CH32RV_DAC2_PIN
    CH32RV_DAC_R12BDHR2 = CH32RV_BOARD_VIO18_DAC_CODE(mv) & 0x0FFFu;
    CH32RV_DAC_CTLR |= CH32RV_DAC_CTLR_EN2;
#else
    CH32RV_DAC_R12BDHR1 = CH32RV_BOARD_VIO18_DAC_CODE(mv) & 0x0FFFu;
    CH32RV_DAC_CTLR |= CH32RV_DAC_CTLR_EN1;
#endif
    ch32rv_clock_enable(PWR);
    PWR_CTLR = (PWR_CTLR & ~VSEL_MASK) | (7u << VSEL_SHIFT) | VIO_SW_CR;
    board_mv = mv;
    return true;
}

uint32_t ch32rv_vio18_mv(void)
{
    return board_mv;
}

#else
static const uint16_t vio18_mv[4] = {1200, 1800, 2500, 3300};

bool ch32rv_vio18_set_mv(uint32_t mv)
{
    for (uint32_t sel = 0; sel < 4u; sel++) {
        if (vio18_mv[sel] == mv) {
            ch32rv_clock_enable(PWR);
            PWR_CTLR = (PWR_CTLR & ~VSEL_MASK) | (sel << VSEL_SHIFT) | VIO_SW_CR;
            return true;
        }
    }
    return false;
}

uint32_t ch32rv_vio18_mv(void)
{
    ch32rv_clock_enable(PWR);
    const uint32_t c = PWR_CTLR;
    if (!(c & VIO_SW_CR)) {
        return 0;
    }
    const uint32_t sel = (c & VSEL_MASK) >> VSEL_SHIFT;
    return sel < 4u ? vio18_mv[sel] : 0;   /* 4..7: powered down */
}
#endif

#endif
