/* WeAct Studio CH32V003F4U6 CoreBoard (WeActStudio.CH32V00xCoreBoard, V1.0 schematic) product-board variant. */
#pragma once

/* Board facts must precede the L0 header because its standard names are
 * intentionally guarded for product-board overrides. */
#define LED_BUILTIN PC4         /* LED1 through 10 kohm to GND: High lights it */
#define PIN_LED     PC4

#include "../CH32V003/pins_arduino.h"

/* The headers are printed with the pad names (PC1, PD3 ...): no numbers of the board's own. */

/* USB-C: D+ on PD3 and D- on PD4 through 33 ohm (SB2 / SB3), D-'s 1.5 kohm pull-up from PD5 (SB4) - the wiring
 * rv003usb's bootloader uses (bootloaders/rv003usb). CH32RVSoftUsbDevice takes all three. */
#define PIN_USB_DP  PD3
#define PIN_USB_DM  PD4
#define PIN_USB_DPU PD5

/* The KEY button pulls PD7 (NRST) to GND: the reset button while the option bytes keep the reset pin on (the
 * board's bootloader stays about 5 s after any reset, so it enters it too); a GPIO a sketch can read once the reset
 * pin is off. */
#define PIN_BUTTON  PD7

/* The debug pin (SWIO). */
#define PIN_WEACT_SWIO PD1
