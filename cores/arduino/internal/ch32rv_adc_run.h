/* An ADC's runs moved by DMA: the parts CH32RVAdcStream and analogContinuous()
 * share. One run at a time per ADC - each has one DMA channel its requests
 * reach - and analogRead() on it must wait until it ends.
 *
 * Every helper takes the ADC's index, 0 for ADC1. Only CH32X305 / X315, whose
 * four ADCs have pads of their own, use the others (CH32RV_ADC_MULTI: the
 * variant's CH32RV_ADC_UNITS, ch32rv_adc_units.c); elsewhere the index is
 * dropped and every register is ADC1's constant.
 *
 * The DMA channel differs between families and is this file's to know, not
 * its users': DMA1 channel 1 everywhere (ch32-device-data dma.csv), channel
 * 12 on V407 / V467 (EVT ADC_DMA; its flags are in DMA1_EXTEN at 0xF0, four
 * bits per channel from channel 8 - ch32v4x7_dma.h DMA1_FLAG_GL8 0x40000001,
 * so channel 12's from bit 16), and on H41x DMAMUX
 * channel 1, which feeds DMA1 channel 1, set to ADC1's request 120 (EVT
 * ADC_DMA writes 0x78; the register holds the number minus one).
 *
 * The helpers are static, compiled into each user: a sketch with
 * CH32RVAdcStream alone gets the same code it had when they were the
 * library's own. The DMA's interrupt is ch32rv_adc_run.c's, linked by
 * ch32rv_adc_run_link(); it calls each user's hook, a weak empty default
 * where that user is not linked. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "internal/ch32rv_adc_trigger.h"
#include "internal/ch32rv_dma.h"
#include "internal/ch32rv_registers.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CH32RV_ADC_DMA1_BASE   0x40020000u
#if defined(CH32RV_ADC_UNITS)
#define CH32RV_ADC_MULTI 1
#define CH32RV_ADC_COUNT CH32RV_ADC_INSTANCE_COUNT
typedef struct {
    uint32_t base;
    ch32rv_dma_line_t dma;
    uint8_t dma_irqn, irqn;            /* its DMA channel's interrupt, its own */
} ch32rv_adc_unit_t;
extern const ch32rv_adc_unit_t ch32rv_adc_units[CH32RV_ADC_COUNT];
#define CH32RV_ADC_UNIT(i)     (ch32rv_adc_units[i].base)
#else
#define CH32RV_ADC_COUNT 1
#define CH32RV_ADC_UNIT(i)     ((void)(i), CH32RV_ADC1_BASE)
#endif
#if defined(CH32RV_SERIES_CH32V407) || defined(CH32RV_SERIES_CH32V467)
#define CH32RV_ADC_DMA_INTFR_ADDR (CH32RV_ADC_DMA1_BASE + 0xF0u)   /* INTFCR is the next word */
#define CH32RV_ADC_DMA_CH_BASE (CH32RV_ADC_DMA1_BASE + 0xD0u)
#define CH32RV_ADC_DMA_SHIFT   16u
#define CH32RV_ADC_DMA_CHANNEL 12u
#define CH32RV_ADC_DMA_IRQN    CH32RV_IRQN_DMA1_Channel12
#define CH32RV_ADC_DMA_HANDLER DMA1_Channel12_IRQHandler
#else   /* every other family, and H41x through the DMAMUX */
#define CH32RV_ADC_DMA_INTFR_ADDR (CH32RV_ADC_DMA1_BASE + 0x00u)
#define CH32RV_ADC_DMA_CH_BASE (CH32RV_ADC_DMA1_BASE + 0x08u)
#define CH32RV_ADC_DMA_SHIFT   0u
#define CH32RV_ADC_DMA_CHANNEL 1u
#define CH32RV_ADC_DMA_IRQN    CH32RV_IRQN_DMA1_Channel1
#define CH32RV_ADC_DMA_HANDLER DMA1_Channel1_IRQHandler
#endif
#if defined(CH32RV_SERIES_CH32H415) || defined(CH32RV_SERIES_CH32H416) || defined(CH32RV_SERIES_CH32H417)
#define CH32RV_ADC_DMAMUX_C0_3 CH32RV_REG32(0x40020800u)   /* mux channels 1..4, a byte each */
#define CH32RV_ADC_DMA_MUX()   (CH32RV_ADC_DMAMUX_C0_3 = (CH32RV_ADC_DMAMUX_C0_3 & ~0x7Fu) | (120u - 1u))
#else
#define CH32RV_ADC_DMA_MUX()   ((void)0)
#endif
/* ADC1's own interrupt (end of an injected round, ...): its vector's name differs between families. The
 * handler is ch32rv_adc_irq.c's, linked by ch32rv_adc_irq_link(); it calls ch32rv_adc_injected_irq(), a weak
 * empty default where CH32RVAdcInjected is not linked. */
#if defined(CH32RV_IRQN_ADC1_2)
#define CH32RV_ADC_IRQN        CH32RV_IRQN_ADC1_2
#define CH32RV_ADC_IRQ_HANDLER ADC1_2_IRQHandler
#elif defined(CH32RV_IRQN_ADC1)
#define CH32RV_ADC_IRQN        CH32RV_IRQN_ADC1
#define CH32RV_ADC_IRQ_HANDLER ADC1_IRQHandler
#elif defined(CH32RV_IRQN_ADC)
#define CH32RV_ADC_IRQN        CH32RV_IRQN_ADC
#define CH32RV_ADC_IRQ_HANDLER ADC_IRQHandler
#endif
void ch32rv_adc_irq_link(void);
void ch32rv_adc_injected_irq(void);
/* The moving average's thresholds (CH32RVAdcStream::onAverageOutside()): called from the same vector, a weak
 * empty default where it is not linked. */
void ch32rv_adc_average_irq(void);

/* M030's moving average over the regular conversions (CTLR3's AVG_EN / AVG_K, AVGTR's two thresholds and the
 * flags they set, AVGDR the average): CH32RVAdcStream::setMovingAverage(). Measured: AVGDR starts from 0 and
 * follows avg += (x - avg) >> (5 + AVG_K), truncated to 12 bits; OVIF / DNIF (CTLR3 16 / 17) clear by writing
 * STATR with their bits 0, as the EVT's ADC_ClearFlag does. */
#if defined(CH32RV_SERIES_CH32M030)
#define CH32RV_ADC_AVERAGE 1
#define CH32RV_ADC_CTLR3       CH32RV_REG32(CH32RV_ADC1_BASE + 0x50u)
#define CH32RV_ADC_AVGTR       CH32RV_REG32(CH32RV_ADC1_BASE + 0x5Cu)
#define CH32RV_ADC_AVGDR       CH32RV_REG32(CH32RV_ADC1_BASE + 0x64u)
#define CH32RV_ADC_AVG_OVIF    (1u << 16)
#define CH32RV_ADC_AVG_DNIF    (1u << 17)
#define CH32RV_ADC_AVG_K_SHIFT 20u
#define CH32RV_ADC_AVG_EN      (1u << 23)
#define CH32RV_ADC_AVG_OVIE    (1u << 24)
#define CH32RV_ADC_AVG_DNIE    (1u << 25)
#endif

/* The channel of the ADC `i`: its registers, its flags' register and their
 * place there. */
#if defined(CH32RV_ADC_MULTI)
#define CH32RV_ADC_DMA_CH(i)     (ch32rv_adc_units[i].dma.ch)
#define CH32RV_ADC_DMA_FLAGS(i)  (ch32rv_adc_units[i].dma.flags)
#define CH32RV_ADC_DMA_AT(i)     (ch32rv_adc_units[i].dma.shift)
#define CH32RV_ADC_DMA_IRQ(i)    (ch32rv_adc_units[i].dma_irqn)
#else
#define CH32RV_ADC_DMA_CH(i)     ((void)(i), CH32RV_ADC_DMA_CH_BASE)
#define CH32RV_ADC_DMA_FLAGS(i)  ((void)(i), CH32RV_ADC_DMA_INTFR_ADDR)
#define CH32RV_ADC_DMA_AT(i)     ((void)(i), CH32RV_ADC_DMA_SHIFT)
#define CH32RV_ADC_DMA_IRQ(i)    ((void)(i), CH32RV_ADC_DMA_IRQN)
#endif
#define CH32RV_ADC_DMA_CFGR(i)   CH32RV_REG32(CH32RV_ADC_DMA_CH(i) + 0x00u)
#define CH32RV_ADC_DMA_CNTR(i)   CH32RV_REG32(CH32RV_ADC_DMA_CH(i) + 0x04u)
#define CH32RV_ADC_DMA_PADDR(i)  CH32RV_REG32(CH32RV_ADC_DMA_CH(i) + 0x08u)
#define CH32RV_ADC_DMA_MADDR(i)  CH32RV_REG32(CH32RV_ADC_DMA_CH(i) + 0x0Cu)
#define CH32RV_ADC_DMA_INTFR(i)  CH32RV_REG32(CH32RV_ADC_DMA_FLAGS(i))
#define CH32RV_ADC_DMA_INTFCR(i) CH32RV_REG32(CH32RV_ADC_DMA_FLAGS(i) + 0x04u)

/* INTFR / INTFCR, the channel's four bits. */
#define CH32RV_ADC_DMA_TCIF(i)  (1u << (CH32RV_ADC_DMA_AT(i) + 1u))
#define CH32RV_ADC_DMA_HTIF(i)  (1u << (CH32RV_ADC_DMA_AT(i) + 2u))
#define CH32RV_ADC_DMA_ALL(i)   (0xFu << CH32RV_ADC_DMA_AT(i))

/* CFGR */
#define CH32RV_ADC_DMA_EN     (1u << 0)
#define CH32RV_ADC_DMA_TCIE   (1u << 1)
#define CH32RV_ADC_DMA_HTIE   (1u << 2)
#define CH32RV_ADC_DMA_CIRC   (1u << 5)
#define CH32RV_ADC_DMA_MINC   (1u << 7)
#define CH32RV_ADC_DMA_16BIT  ((1u << 8) | (1u << 10))   /* PSIZE and MSIZE 16 bits */
#define CH32RV_ADC_DMA_PL_HI  (2u << 12)

#define CH32RV_ADC_CTLR1_SCAN  (1u << 8)
#define CH32RV_ADC_CTLR2_CONT  (1u << 1)
#define CH32RV_ADC_CTLR2_DMA   (1u << 8)
#define CH32RV_ADC_RSQR2_AT(base) CH32RV_REG32((base) + 0x30u)

/* CH32X305 / X315: an ADC started by another one (its pre-stage), and the
 * count of rounds on three pads. The delay is written in the pre-stage's
 * CONCFG and holds for every ADC that has it as theirs, in ADC clocks. */
#if defined(CH32RV_ADC_MULTI)
#define CH32RV_ADC_CTLR2_REGUCON  (1u << 26)   /* the regular group follows the pre-stage's */
#define CH32RV_ADC_CTLR2_INJECON  (1u << 27)   /* the injected group does */
#define CH32RV_ADC_CTLR2_CONTS(i) ((uint32_t)(i) << 28)   /* the pre-stage: one for both groups */
#define CH32RV_ADC_CTLR2_CONTS_MASK (3u << 28)
#define CH32RV_ADC_CONCFG_AT(base)  CH32RV_REG32((base) + 0x58u)
#define CH32RV_ADC_SCANCNT_AT(base) CH32RV_REG32((base) + 0x5Cu)
#define CH32RV_ADC_CTLR2_CASCADE  (CH32RV_ADC_CTLR2_INJECON | CH32RV_ADC_CTLR2_CONTS_MASK)
#else
#define CH32RV_ADC_CTLR2_REGUCON  0u
#define CH32RV_ADC_CTLR2_CASCADE  0u
#endif

#define CH32RV_ADC_DMA_DONE() __asm__ volatile("fence rw, rw" ::: "memory")

/* What CH32RVAdcInjected sets in ADC1 and the regular group's set-ups below
 * keep: CTLR1's JEOCIE (its round's interrupt) and JAUTO (auto-injection),
 * and while it runs (JEOCIE on) SCAN - its round of several channels needs it
 * - and DUALMOD (its simultaneous() ADC2), which a dual stream sets again
 * after; CTLR2's JEXTSEL and JEXTTRIG (its start: software or a timer). The
 * stream's configure() and its end wrote both registers whole and stopped a
 * group begun before it. */
#define CH32RV_ADC_CTLR1_JEOCIE (1u << 7)
#define CH32RV_ADC_CTLR1_JAUTO  (1u << 10)
#if defined(CH32RV_ADC_DUALMOD_SHIFT)
#define CH32RV_ADC_CTLR1_DUALMOD (0xFu << CH32RV_ADC_DUALMOD_SHIFT)
#else
#define CH32RV_ADC_CTLR1_DUALMOD 0u
#endif
#if defined(CH32RV_ADC_JEXTSEL_SHIFT)
#define CH32RV_ADC_CTLR2_INJECTED                                                                          \
    ((1u << 15) | (((1u << CH32RV_ADC_JEXTSEL_BITS) - 1u) << CH32RV_ADC_JEXTSEL_SHIFT) | CH32RV_ADC_CTLR2_CASCADE)
#else
#define CH32RV_ADC_CTLR2_INJECTED 0u
#endif
/* CTLR1 of the ADC at `base` for the regular group: `bits` and the injected
 * group's (wiring_analog.c). */
uint32_t ch32rv_adc_ctlr1_with(uint32_t base, uint32_t bits);

#define CH32RV_ADC_RUN_STATIC static __attribute__((unused))

/* RCC's ADC divider (2, 4, 6 or 8): the smallest that keeps ADCCLK under the
 * family's ceiling, 8 where none does. */
#define CH32RV_ADC_RCC_DIVIDER                                                                        \
    ((CH32RV_PCLK2_HZ / 2u) <= CH32RV_ADC_MAX_HZ   ? 2u                                               \
     : (CH32RV_PCLK2_HZ / 4u) <= CH32RV_ADC_MAX_HZ ? 4u                                               \
     : (CH32RV_PCLK2_HZ / 6u) <= CH32RV_ADC_MAX_HZ ? 6u                                               \
                                                   : 8u)

/* CH32L103 / M103: the converter runs in a low-power mode, for up to 1 MS/s,
 * unless ADC_CFG.ADC_LP is set - then for more, with sample times of its own
 * (reference manual 12.2.2: 7.5 cycles at the least instead of 1.5). In the
 * low-power mode the shortest step converts at 3.4 MS/s (the chip's limit is
 * 2.4) and read a pin held at VDD, beside one at 0 V, as 3500 of 4095. So the
 * steps that would pass 1 MS/s in it run in the other: at 48 MHz 2400, 2000,
 * 1600 and 1200 kS/s, then 888 and down as before. (V00x has the same bit the
 * other way round, for supplies over 4.5 V only: at 3.3 V it reads 35 low
 * there and right without. Left alone.) */
#if defined(CH32RV_SERIES_CH32L103) || defined(CH32RV_SERIES_CH32M103)
#define CH32RV_ADC_CFG         CH32RV_REG32(CH32RV_ADC1_BASE + 0x50u)
#define CH32RV_ADC_CFG_LP      (1u << 5)
#define CH32RV_ADC_CLOCK_HZ    (CH32RV_PCLK2_HZ / CH32RV_ADC_RCC_DIVIDER)
#define CH32RV_ADC_FAST_STEPS  /* a conversion there: 14, 20, 26, 41 ADC clocks */                     \
    (CH32RV_ADC_CLOCK_HZ > 41000000u   ? 4u                                                             \
     : CH32RV_ADC_CLOCK_HZ > 26000000u ? 3u                                                             \
     : CH32RV_ADC_CLOCK_HZ > 20000000u ? 2u                                                             \
     : CH32RV_ADC_CLOCK_HZ > 14000000u ? 1u                                                             \
                                       : 0u)
#define CH32RV_ADC_STEP_MODE(step)                                                                      \
    (CH32RV_ADC_CFG = (CH32RV_ADC_CFG & ~CH32RV_ADC_CFG_LP) |                                           \
                      ((step) < CH32RV_ADC_FAST_STEPS ? CH32RV_ADC_CFG_LP : 0u))
#else
#define CH32RV_ADC_STEP_MODE(step) ((void)0)
#endif

/* The DMA channel for this run's user alone, clocked and, on H41x, given
 * ADC1's request. False, nothing touched, while another holds it. The claim
 * goes through ch32rv_dma_claims (internal/ch32rv_dma.h): without another
 * user of DMA channels in the sketch nothing can hold this one, and the ADC's
 * users pay nothing for it. */
CH32RV_ADC_RUN_STATIC bool ch32rv_adc_dma_take(uint8_t i)
{
#if defined(CH32RV_ADC_MULTI)
    /* ADC2..4's channels are SPI3's and USART4's too: claimed by name. */
    if (!ch32rv_dma_claim(1, ch32rv_adc_units[i].dma.channel)) {
        return false;
    }
#else
    (void)i;
    if (ch32rv_dma_claims && !ch32rv_dma_claims->claim(1, CH32RV_ADC_DMA_CHANNEL)) {
        return false;
    }
#endif
    ch32rv_clock_enable(DMA1);
    CH32RV_ADC_DMA_MUX();
    return true;
}

/* The channel let go (the run stopped already). */
CH32RV_ADC_RUN_STATIC void ch32rv_adc_dma_give(uint8_t i)
{
#if defined(CH32RV_ADC_MULTI)
    ch32rv_dma_release(1, ch32rv_adc_units[i].dma.channel);
#else
    (void)i;
    if (ch32rv_dma_claims) {
        ch32rv_dma_claims->release(1, CH32RV_ADC_DMA_CHANNEL);
    }
#endif
}

/* Stopping by clearing CONT lets the conversion in flight, and with several
 * pins the rest of the sequence, finish after the stop: a result left behind,
 * its EOC set, which analogRead() after end() returned at once instead of its
 * own pin (the stream's last pin read; CH32X035, 2026-11-05). So a stop powers
 * the ADC down (ADON 0 drops whatever is converting) and up again (ADON 0 to 1
 * starts nothing: measured, no conversion follows without SWSTART), the mode
 * is set while it waits, and a start is the one write that sets SWSTART. */
CH32RV_ADC_RUN_STATIC void ch32rv_adc_restart(uint8_t i, uint32_t mode)
{
    CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(i)) = mode;
#if defined(CH32RV_ADC_MULTI)
    /* X305 / X315: off and on in one ADC clock the ADC may not see it - the count of rounds (setScanOutput()) went on
     * from where it was in 122 of 200 tries, and in none with this. */
    for (volatile int off = 0; off < 4; off++) {
    }
#endif
    CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(i)) = mode | CH32RV_ADC_CTLR2_ADON;
    for (volatile int settle = 0; settle < 1000; settle++) {   /* as analogRead()'s power-up */
    }
    (void)CH32RV_ADC_RDATAR_AT(CH32RV_ADC_UNIT(i));
}

/* What CTLR2 holds besides the bits a run sets (analogRead()'s trigger
 * selection, the injected group's). REGUCON is a running follower's:
 * a stopped one takes no starts from its pre-stage. */
CH32RV_ADC_RUN_STATIC uint32_t ch32rv_adc_mode(uint8_t i)
{
    return CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(i)) & ~(CH32RV_ADC_CTLR2_ADON | CH32RV_ADC_CTLR2_CONT | CH32RV_ADC_CTLR2_DMA |
                                CH32RV_ADC_CTLR2_SWSTART | CH32RV_ADC_CTLR2_REGUCON);
}

/* Stopped, powered down and up (ch32rv_adc_restart), with no DMA request
 * left over. A conversion the DMA never took - the ADC still converting when
 * a counted transfer (a measurement) ran out - leaves a request that
 * outlives the power-down and a read of RDATAR: the next channel enable moved
 * one stale value at once, before the ADC started, and every pin after it sat
 * one place late (pin 0's place holding the last pin's - X A B C A B C,
 * CH32X035 / V003 with two or three pins, 2026-11-07). It is taken here into
 * a dummy, with the ADC's DMA bit set so the ADC sees it answered; with none
 * pending nothing moves. */
CH32RV_ADC_RUN_STATIC void ch32rv_adc_halt(uint8_t i)
{
    const uint32_t mode = ch32rv_adc_mode(i);
    ch32rv_adc_restart(i, mode);
    static volatile uint16_t dummy;
    CH32RV_ADC_DMA_CFGR(i) = 0;
    CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(i)) = mode | CH32RV_ADC_CTLR2_ADON | CH32RV_ADC_CTLR2_DMA;
    CH32RV_ADC_DMA_PADDR(i) = (uint32_t)(uintptr_t)&CH32RV_ADC_RDATAR_AT(CH32RV_ADC_UNIT(i));
    CH32RV_ADC_DMA_MADDR(i) = (uint32_t)(uintptr_t)&dummy;
    CH32RV_ADC_DMA_CNTR(i) = 1;
    CH32RV_ADC_DMA_CFGR(i) = CH32RV_ADC_DMA_16BIT | CH32RV_ADC_DMA_PL_HI | CH32RV_ADC_DMA_EN;
    for (volatile int settle = 0; settle < 100 && CH32RV_ADC_DMA_CNTR(i); settle++) {
    }
    CH32RV_ADC_DMA_CFGR(i) = 0;
    CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(i)) = mode | CH32RV_ADC_CTLR2_ADON;
    CH32RV_ADC_DMA_INTFCR(i) = CH32RV_ADC_DMA_ALL(i);
}

/* Continuous with DMA, the ADC up and waiting (the DMA channel set up
 * already): the mode for ch32rv_adc_go(). */
CH32RV_ADC_RUN_STATIC uint32_t ch32rv_adc_arm(uint8_t i)
{
    const uint32_t mode = ch32rv_adc_mode(i);
    ch32rv_adc_restart(i, mode);
    return mode | CH32RV_ADC_CTLR2_CONT | CH32RV_ADC_CTLR2_DMA;
}

/* The start: from the first pin of the sequence. */
CH32RV_ADC_RUN_STATIC void ch32rv_adc_go(uint8_t i, uint32_t mode)
{
    CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(i)) = mode | CH32RV_ADC_CTLR2_ADON | CH32RV_ADC_CTLR2_SWSTART;
}

/* One round per trigger of the source `extsel` (the EXTSEL value of the
 * family's regular-group trigger, ch32rv_adc_trigger.h), the DMA channel set
 * up already: armed now, converting from the first trigger. The source is
 * switched with EXTTRIG on (analogRead() leaves it on): the caller starts its
 * timer, or its pad's EXTI line sees an edge, only after this. */
CH32RV_ADC_RUN_STATIC void ch32rv_adc_arm_triggered(uint8_t i, uint8_t extsel)
{
    const uint32_t mode = ch32rv_adc_mode(i);
    ch32rv_adc_restart(i, mode);
    CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(i)) = (mode & ~CH32RV_ADC_EXTSEL_MASK) | CH32RV_ADC_EXTSEL(extsel) | CH32RV_ADC_CTLR2_DMA |
                       CH32RV_ADC_CTLR2_ADON;
}

/* A triggered run stopped: the trigger selection back to analogRead()'s
 * software start first (a pad's edge starts nothing more), then halted. */
CH32RV_ADC_RUN_STATIC void ch32rv_adc_halt_triggered(uint8_t i)
{
    CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(i)) = (CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(i)) & ~(CH32RV_ADC_EXTSEL_MASK | CH32RV_ADC_CTLR2_DMA)) |
                       CH32RV_ADC_CTLR2_EXTSEL_SWSTART;
    ch32rv_adc_halt(i);
}

/* The DMA channel round `buffer` (`values` long, circular), its half and
 * full interrupts on. */
CH32RV_ADC_RUN_STATIC void ch32rv_adc_dma_ring(uint8_t i, uint16_t *buffer, uint32_t values)
{
    CH32RV_ADC_DMA_MUX();
    CH32RV_ADC_DMA_PADDR(i) = (uint32_t)(uintptr_t)&CH32RV_ADC_RDATAR_AT(CH32RV_ADC_UNIT(i));
    CH32RV_ADC_DMA_MADDR(i) = (uint32_t)(uintptr_t)buffer;
    CH32RV_ADC_DMA_CNTR(i) = values;
    CH32RV_ADC_DMA_CFGR(i) = CH32RV_ADC_DMA_MINC | CH32RV_ADC_DMA_CIRC | CH32RV_ADC_DMA_16BIT | CH32RV_ADC_DMA_PL_HI |
                          CH32RV_ADC_DMA_HTIE | CH32RV_ADC_DMA_TCIE | CH32RV_ADC_DMA_EN;
}

/* Microseconds from the start to the end of n conversions, each moved by DMA
 * into the same place (no memory increment, so n is not bounded by a buffer).
 * 0 if the DMA never finished. */
CH32RV_ADC_RUN_STATIC uint32_t ch32rv_adc_timed_run(uint8_t i, uint16_t n)
{
    static volatile uint16_t sink;
    ch32rv_adc_halt(i);
    CH32RV_ADC_DMA_PADDR(i) = (uint32_t)(uintptr_t)&CH32RV_ADC_RDATAR_AT(CH32RV_ADC_UNIT(i));
    CH32RV_ADC_DMA_MADDR(i) = (uint32_t)(uintptr_t)&sink;
    CH32RV_ADC_DMA_CNTR(i) = n;
    CH32RV_ADC_DMA_CFGR(i) = CH32RV_ADC_DMA_16BIT | CH32RV_ADC_DMA_PL_HI | CH32RV_ADC_DMA_EN;
    const uint32_t mode = ch32rv_adc_arm(i);
    const uint32_t t0 = micros();
    ch32rv_adc_go(i, mode);
    while ((CH32RV_ADC_DMA_INTFR(i) & CH32RV_ADC_DMA_TCIF(i)) == 0u) {
        if ((uint32_t)(micros() - t0) > 200000u) {
            ch32rv_adc_halt(i);
            return 0;
        }
    }
    const uint32_t dt = (uint32_t)(micros() - t0);
    ch32rv_adc_halt(i);
    CH32RV_ADC_DMA_DONE();
    return dt ? dt : 1u;
}

/* Give the ADC back to analogRead(): its single-conversion, software-started
 * set-up and longest sample times, the injected group's kept (wiring_analog.c). */
CH32RV_ADC_RUN_STATIC void ch32rv_adc_restore(uint8_t i)
{
    CH32RV_ADC_CTLR1_AT(CH32RV_ADC_UNIT(i)) = ch32rv_adc_ctlr1_with(CH32RV_ADC_UNIT(i), 0u);
    ch32rv_adc_restart(i, CH32RV_ADC_CTLR2_EXTSEL_SWSTART | CH32RV_ADC_CTLR2_EXTTRIG |
                       (CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(i)) & CH32RV_ADC_CTLR2_INJECTED));
    CH32RV_ADC_STEP_MODE(7u);
    CH32RV_ADC_SAMPTR1_AT(CH32RV_ADC_UNIT(i)) = 0x00FFFFFFu;
    CH32RV_ADC_SAMPTR2_AT(CH32RV_ADC_UNIT(i)) = 0x3FFFFFFFu;
    CH32RV_ADC_RSQR1_AT(CH32RV_ADC_UNIT(i)) = 0;
    CH32RV_ADC_RSQR2_AT(CH32RV_ADC_UNIT(i)) = 0;
}

#ifdef CH32RV_ADC_DUALMOD_SHIFT
/* ADC2 up for a dual-mode run (wiring_analog.c). */
void ch32rv_adc2_begin(void);
#endif

/* Links ch32rv_adc_run.c, whose vector calls the hooks below (an empty call:
 * it costs nothing once linked). */
void ch32rv_adc_run_link(void);
/* The DMA interrupt's hooks: CH32RVAdcStream's and analogContinuous()'s,
 * each a weak empty default in ch32rv_adc_run.c until its user is linked.
 * Each reads and clears the channel's flags itself, and does nothing while
 * its user is not running. */
void ch32rv_adc_stream_irq(void);
void ch32rv_adc_continuous_irq(void);

#ifdef __cplusplus
}
#endif
