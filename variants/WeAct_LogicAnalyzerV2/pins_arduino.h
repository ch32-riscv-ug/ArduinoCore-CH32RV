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
/* One WS2812 behind an inverting stage: the LED's data line is high while PC2 is low. rgbLedWrite(PIN_RGB_LED, r, g, b)
 * sends it upside down (CH32RV_RGB_LED_INVERTED). No plain LED: no LED_BUILTIN. */
#define PIN_RGB_LED PC2
#define CH32RV_RGB_LED_INVERTED(pin) ((pin) == PC2)
/* VIO18 - the supply of the D terminals, KEY and the LED's data line among the chip's high-speed pins - comes from
 * the board's own regulator, not the chip's LDO: DAC channel 2 on PA5 sets its voltage, 0 for 3.3 V and higher codes
 * for lower (WeAct's firmware: 1.0-3.3 V). The VIO18 Supply menu and CH32RV.setVio18Millivolts() set it through the
 * DAC and switch the LDO off (ch32rv_vio18.c). */
#define PIN_LEVEL_DAC PA5
#define CH32RV_BOARD_VIO18_DAC_PIN PA5
#define CH32RV_BOARD_VIO18_MIN_MV 1000u
#define CH32RV_BOARD_VIO18_MAX_MV 3300u
#define CH32RV_BOARD_VIO18_DAC_CODE(mv) (4095u - (uint32_t)(mv) * 4095u / 3300u)

/* WeAct's IAP (24 KB at 0x08000000) starts the slot the App Start menu links for. It stays in its upgrade mode
 * (USB 1a86:fe17) after a reset when this word is at the top of the RAM: what CH32RVUsbDevice::enterBootloader()
 * (a 1200 bps touch) writes before it resets. DFU_DETACH does not come here: the sketch comes back in DFU mode. */
#define CH32RV_WEACT_IAP_FLAG_ADDR 0x2017FFF0u
#define CH32RV_WEACT_IAP_FLAG      0x69617021u
#define CH32RV_BOARD_BOOTLOADER_ENTRY() \
    (*(volatile uint32_t *)CH32RV_WEACT_IAP_FLAG_ADDR = CH32RV_WEACT_IAP_FLAG)

/* The same word asks the IAP to start another slot: CH32RV_WEACT_SLOT_FLAG | slot (0-2), then a reset. The IAP
 * records it as the boot slot. */
#define CH32RV_WEACT_SLOT_FLAG     0x736C7400u
#define CH32RV_WEACT_SLOT_COUNT    3u
/* WeAct's settings (read only for sketches): two erase pages of 16-byte records from here, [0xE2A5 << 16 | sequence,
 * key, value, ~crc16 << 16 | crc16] (CRC-16/CCITT-FALSE over the first 12 bytes); the record with the highest
 * sequence wins. Keys: 0xFF000001 the boot slot (IAP), 0x01000001 the IO level in 0.1 V (the USB-serial app). */
#define CH32RV_WEACT_CONFIG_ADDR   0x080EA000u
