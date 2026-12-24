/* The streamlined timer (SLTM, TIM3) of CH32V006 / V007 / M007 (CH32V00XRM chapter 13): a 16-bit counter on HCLK
 * with no prescaler, no pads, no interrupt and four compares - two of them start the ADC's injected group, compare 4
 * asks for DMA1 channel 4 (dma.csv). Not in the timer manager's table: it cannot do what its users there ask for.
 * One user at a time, the first to take it: its clock, on while it is held, says so - a sketch that starts TIM3
 * itself holds it the same way. CH32RVAdcInjected, CH32RVLogicCapture and CH32RVLogicOutput take it before TIM1 /
 * TIM2, whose pads' PWM stays free then. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "pins_arduino.h"
#include "internal/ch32rv_registers.h"

#if defined(CH32RV_SLTIM_BASE)

#define CH32RV_SLTIM_CTLR       CH32RV_REG16(CH32RV_SLTIM_BASE + 0x00u)
#define CH32RV_SLTIM_DMAINTENR  CH32RV_REG16(CH32RV_SLTIM_BASE + 0x04u)
#define CH32RV_SLTIM_CNT        CH32RV_REG16(CH32RV_SLTIM_BASE + 0x08u)
#define CH32RV_SLTIM_ATRLR      CH32RV_REG16(CH32RV_SLTIM_BASE + 0x0Cu)
#define CH32RV_SLTIM_CVR(n)     CH32RV_REG16(CH32RV_SLTIM_BASE + 0x10u + 4u * ((n) - 1u))   /* n 1 .. 4 */
#define CH32RV_SLTIM_CC4DE      (1u << 12)

/* Taken with a period of `ticks` HCLK clocks (2 .. 65536), stopped, compare `n` half way through; false while
 * someone holds it or for a period it cannot count. */
static inline bool ch32rv_sltim_take(uint32_t ticks, uint32_t n)
{
    if (ticks < 2u || ticks > 0x10000u || (CH32RV_REG32(CH32RV_CLKEN_TIM3_ADDR) & CH32RV_CLKEN_TIM3_MASK)) {
        return false;
    }
    ch32rv_clock_enable(TIM3);
    CH32RV_SLTIM_CTLR = 0;
    CH32RV_SLTIM_DMAINTENR = 0;
    CH32RV_SLTIM_CNT = 0;
    CH32RV_SLTIM_ATRLR = (uint16_t)(ticks - 1u);
    CH32RV_SLTIM_CVR(n) = (uint16_t)(ticks / 2u);
    return true;
}

static inline void ch32rv_sltim_give(void)
{
    CH32RV_SLTIM_CTLR = 0;
    CH32RV_SLTIM_DMAINTENR = 0;
    ch32rv_clock_disable(TIM3);
}

#endif
