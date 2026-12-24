/* The timer and DMA channel that pace a whole GPIO port with RAM, one sample
 * per timer update: CH32RVLogicCapture reads the port's input register with
 * it, CH32RVLogicOutput writes the port's set / reset register. The two use
 * the same channel, so one of them at a time.
 *
 * Which timer and which channel (ch32-device-data index/dma.csv: the fixed
 * request table of each family; on CH32H41x, DMAMUX request 122 = TIM6_UP):
 *
 *   CH32H415-H417               TIM6 -> DMA2 channel 8 through DMAMUX channel 16
 *   CH32V303/V305/V307/V317,
 *   CH32V407/V467               TIM6 -> DMA2 channel 3
 *   CH32V103, V203/V208, V205,
 *   CH32L103/M103, X305/X315    TIM4 -> DMA1 channel 7
 *   CH32V002-V007, M007, V003,
 *   CH32X033/X035               TIM2 -> DMA1 channel 2
 *   CH32M030                    TIM3 -> DMA1 channel 3
 *   CH32V006, V007, M007        TIM3's compare 4 -> DMA1 channel 4 first (ch32rv_sltim.h; no prescaler:
 *                               not below HCLK / 65536), so TIM2 stays free, and both libraries at once
 *
 * A basic timer where there is one; elsewhere the general-purpose timer whose
 * request lands on a channel below 9 (the flags of channels 9 and up are in
 * another register on V30x's DMA2 and X3x5's DMA1). CH32RV_LOGIC_DMA_HANDLER
 * is the channel's vector, for a library that links its handler. */
#pragma once

#if defined(CH32RV_SERIES_CH32H417) || defined(CH32RV_SERIES_CH32H416) || defined(CH32RV_SERIES_CH32H415)
#define CH32RV_LOGIC_DMAMUX 1
#define CH32RV_LOGIC_TIMER 6u
#define CH32RV_LOGIC_DMA_BASE 0x40020400u
#define CH32RV_LOGIC_DMA_CH 8u
#define CH32RV_LOGIC_DMA_IRQN CH32RV_IRQN_DMA2_Channel8
#define CH32RV_LOGIC_DMA_HANDLER DMA2_Channel8_IRQHandler
#define CH32RV_LOGIC_DMAMUX_REG 0x4002080Cu   /* mux channels 13..16, a byte each */
#define CH32RV_LOGIC_DMAMUX_SHIFT 24u         /* channel 16 -> DMA2 channel 8 */
#define CH32RV_LOGIC_DMAMUX_REQ 122u          /* TIM6_UP */
#elif defined(CH32RV_SERIES_CH32V303) || defined(CH32RV_SERIES_CH32V305) || defined(CH32RV_SERIES_CH32V307) || \
    defined(CH32RV_SERIES_CH32V317) || defined(CH32RV_SERIES_CH32V407) || defined(CH32RV_SERIES_CH32V467)
#define CH32RV_LOGIC_DMAMUX 0
#define CH32RV_LOGIC_TIMER 6u
#define CH32RV_LOGIC_DMA_BASE 0x40020400u
#define CH32RV_LOGIC_DMA_CH 3u
#define CH32RV_LOGIC_DMA_IRQN CH32RV_IRQN_DMA2_Channel3
#define CH32RV_LOGIC_DMA_HANDLER DMA2_Channel3_IRQHandler
#elif defined(CH32RV_SERIES_CH32V103) || defined(CH32RV_SERIES_CH32V203) || defined(CH32RV_SERIES_CH32V208) || \
    defined(CH32RV_SERIES_CH32V205) || defined(CH32RV_SERIES_CH32L103) || defined(CH32RV_SERIES_CH32M103) || \
    defined(CH32RV_SERIES_CH32X305) || defined(CH32RV_SERIES_CH32X315)
#define CH32RV_LOGIC_DMAMUX 0
#define CH32RV_LOGIC_TIMER 4u
#define CH32RV_LOGIC_DMA_BASE 0x40020000u
#define CH32RV_LOGIC_DMA_CH 7u
#define CH32RV_LOGIC_DMA_IRQN CH32RV_IRQN_DMA1_Channel7
#define CH32RV_LOGIC_DMA_HANDLER DMA1_Channel7_IRQHandler
#elif defined(CH32RV_SERIES_CH32M030)
#define CH32RV_LOGIC_DMAMUX 0
#define CH32RV_LOGIC_TIMER 3u
#define CH32RV_LOGIC_DMA_BASE 0x40020000u
#define CH32RV_LOGIC_DMA_CH 3u
#define CH32RV_LOGIC_DMA_IRQN CH32RV_IRQN_DMA1_Channel3
#define CH32RV_LOGIC_DMA_HANDLER DMA1_Channel3_IRQHandler
#else   /* V002-V007, M007, V003, X033/X035 */
#define CH32RV_LOGIC_DMAMUX 0
#define CH32RV_LOGIC_TIMER 2u
#define CH32RV_LOGIC_DMA_BASE 0x40020000u
#define CH32RV_LOGIC_DMA_CH 2u
#define CH32RV_LOGIC_DMA_IRQN CH32RV_IRQN_DMA1_Channel2
#define CH32RV_LOGIC_DMA_HANDLER DMA1_Channel2_IRQHandler
#endif

#if defined(CH32RV_SLTIM_BASE)
#define CH32RV_LOGIC_SLTIM 1
#define CH32RV_LOGIC_SLTIM_CH 4u
#define CH32RV_LOGIC_SLTIM_IRQN CH32RV_IRQN_DMA1_Channel4
#else
#define CH32RV_LOGIC_SLTIM 0
#endif

/* 1 or 2, for ch32rv_dma_claim(). */
#define CH32RV_LOGIC_DMA_NUM (CH32RV_LOGIC_DMA_BASE == 0x40020400u ? 2u : 1u)
/* GPIOx's registers, the same address on every family. */
#define CH32RV_LOGIC_GPIO_BASE(port) (0x40010800u + 0x400u * (uint32_t)(port))

#ifdef __cplusplus
/* A GPIO port by letter; a part has only some of them (CH32RV_PORT_MASK_x). */
enum class CH32RVLogicPort : uint8_t { A = 0, B, C, D, E, F };
#endif
