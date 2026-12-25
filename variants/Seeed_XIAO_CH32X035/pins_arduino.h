/* Seeed Studio XIAO CH32X035 (V1.00 schematic, CH32X035G8U6) product-board variant. */
#pragma once

/* Board facts must precede the L0 header because its standard names are
 * intentionally guarded for product-board overrides. */
#define LED_BUILTIN PA4         /* the green LED, from 3.3 V: LOW lights it */
#define PIN_LED     PA4

/* No USB PD on this board: CC1 / CC2 reach the chip, but the parts behind VBUS stand 5.5 V (the load switch
 * GLF72101 and the TVS), and the 5V pin is VBUS itself. A profile above 5 V would destroy the board and what is
 * wired to it. 5 V comes without PD, from the board's own 5.1 kohm on CC1 and CC2. CH32RVUsbPd stops the build. */
#define CH32RV_BOARD_NO_USB_PD 1

#define PIN_WIRE_SDA PC19       /* D4, also SWCLK */
#define PIN_WIRE_SCL PC18       /* D5, also SWDIO */
/* The board's only I2C is on the chip's debug pads. Wire.begin() on them takes them from the debugger, without
 * CH32RV.releaseDebugPins(): the board is written over USB, and holding B while plugging in always gives the chip's
 * bootloader, whatever the sketch did. */
#define CH32RV_BOARD_WIRE_TAKES_DEBUG_PINS 1
#define PIN_SPI_SS   PB3        /* D13 */
#define CH32RV_BOARD_ANALOG_NAMES 1   /* A0..A6 as the board names them, below */

#include "../CH32X035/pins_arduino.h"

/* Wire's default route: SCL on PC18, SDA on PC19 (CH32RV_I2C1_ROUTES, 5). */
#undef CH32RV_I2C1_SCL
#undef CH32RV_I2C1_SDA
#undef CH32RV_I2C1_REMAP_VAL
#define CH32RV_I2C1_SCL PC18
#define CH32RV_I2C1_SDA PC19
#define CH32RV_I2C1_REMAP_VAL 0x00000014u

/* The board's numbers 0..17. A number below CH32RV_BOARD_PIN_COUNT is looked up in this list at the core's entry
 * points (ADR-0010, Arduino.h CH32RV_PIN_RESOLVE), so digitalWrite(6, ...), digitalWrite(D6, ...) and
 * digitalWrite(PB10, ...) all reach PB10. D11..D17 are the test points on the back. D15 is PB1 here, as on Seeed's
 * page: the chip joins PB1 and PB5 (the schematic's name) on that lead, and PB1 has the ADC. */
#define CH32RV_BOARD_PIN_COUNT 18
#define CH32RV_BOARD_PINS { \
    PA0, PA1, PA2, PA3, PC19, PC18, PB10, PB11, PA5, PA6, \
    PA7, PC3, PB0, PB3, PB4, PB1, PB6, PB7, \
}
#undef NUM_DIGITAL_PINS
#undef PINS_COUNT
#define NUM_DIGITAL_PINS CH32RV_BOARD_PIN_COUNT
#define PINS_COUNT       NUM_DIGITAL_PINS

#define D0  PA0
#define D1  PA1
#define D2  PA2
#define D3  PA3
#define D4  PC19
#define D5  PC18
#define D6  PB10
#define D7  PB11
#define D8  PA5
#define D9  PA6
#define D10 PA7
#define D11 PC3
#define D12 PB0
#define D13 PB3
#define D14 PB4
#define D15 PB1
#define D16 PB6
#define D17 PB7

#define PIN_A0 PA0
#define PIN_A1 PA1
#define PIN_A2 PA2
#define PIN_A3 PA3
#define PIN_A4 PC3              /* D11 */
#define PIN_A5 PB0              /* D12 */
#define PIN_A6 PC0              /* half the battery's voltage, while BAT_EN is HIGH */
static const uint8_t A0 = PIN_A0;
static const uint8_t A1 = PIN_A1;
static const uint8_t A2 = PIN_A2;
static const uint8_t A3 = PIN_A3;
static const uint8_t A4 = PIN_A4;
static const uint8_t A5 = PIN_A5;
static const uint8_t A6 = PIN_A6;

#define PIN_NEOPIXEL PB8        /* the WS2812B: rgbLedWrite(PIN_NEOPIXEL, r, g, b) */
#define USER_BTN     PB12       /* R (RESET): LOW while held; a GPIO, this package has no reset pin */
#define BAT_EN       PB9        /* HIGH connects the battery to A6's divider */
