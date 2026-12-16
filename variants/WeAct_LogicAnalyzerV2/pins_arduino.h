/* WeAct Studio Logic Analyzer V2 (WeActStudio.LogicAnalyzerV2) product-board variant: CH32H417WEU6. */
#pragma once

#include "../CH32H417/pins_arduino.h"

/* The terminals D0-D15 as printed on the case. They are the UHSIF's data lines DATA0-DATA15 in that order. */
#define D0  PD10
#define D1  PD11
#define D2  PD12
#define D3  PD13
#define D4  PD14
#define D5  PD15
#define D6  PF0
#define D7  PF1
#define D8  PF2
#define D9  PC6
#define D10 PC7
#define D11 PC8
#define D12 PC9
#define D13 PA13
#define D14 PA14
#define D15 PA15

/* KEY: high while pressed (the firmware takes it with the internal pull-down). */
#define PIN_BUTTON  PE1
/* One WS2812 (the WeAct firmware drives it from TIM5 CH2 with DMA). No plain LED: no LED_BUILTIN. */
#define PIN_RGB_LED PC2
/* DAC channel 2: the terminals' level reference (1.0-3.3 V in WeAct's firmware). */
#define PIN_LEVEL_DAC PA5

/* WeAct's IAP (24 KB at 0x08000000) starts the slot the App Start menu links for. It stays in its upgrade mode
 * (USB 1a86:fe17) after a reset when this word is at the top of the RAM: what CH32RVUsbDevice::enterBootloader()
 * (a 1200 bps touch, DFU_DETACH) writes before it resets. */
#define CH32RV_WEACT_IAP_FLAG_ADDR 0x2017FFF0u
#define CH32RV_WEACT_IAP_FLAG      0x69617021u
#define CH32RV_BOARD_BOOTLOADER_ENTRY() \
    (*(volatile uint32_t *)CH32RV_WEACT_IAP_FLAG_ADDR = CH32RV_WEACT_IAP_FLAG)
