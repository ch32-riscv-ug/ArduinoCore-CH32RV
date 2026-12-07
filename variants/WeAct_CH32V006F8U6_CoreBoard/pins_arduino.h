/* WeAct Studio CH32V006F8U6 CoreBoard (WeActStudio.CH32V00xCoreBoard, V1.0 schematic) product-board variant. */
#pragma once

/* Board facts must precede the L0 header because its standard names are
 * intentionally guarded for product-board overrides. */
#define LED_BUILTIN PC4         /* LED1 through 10 kohm to GND: High lights it */

/* The chip is a CH32V006F8U6; the build's part (CH32RV_PART_ID) is the device data's CH32V006F8U7 line, the same
 * die, until F8U6 is added there. The USB product name the software USB shows by default: */
#define CH32RV_USB_DEVICE_PRODUCT "CH32V006F8U6"
#define PIN_LED     PC4

#include "../CH32V006/pins_arduino.h"

/* The headers are printed with the pad names (PC1, PD3 ...): no numbers of the board's own. */

/* USB-C: D+ on PD3 and D- on PD4 through 33 ohm (SB2 / SB3), D-'s 1.5 kohm pull-up from PD5 (SB4) - the wiring
 * rv003usb's bootloader uses (bootloaders/rv003usb). CH32RVSoftUsbDevice takes all three. */
#define PIN_USB_DP  PD3
#define PIN_USB_DM  PD4
#define PIN_USB_DPU PD5

/* The KEY button pulls PD7 (NRST) to GND. With the reset pin off in the option bytes (as the board's bootloader
 * wants it), PD7 is a GPIO: held at a reset it enters the bootloader, read in a sketch it is a button. */
#define PIN_BUTTON  PD7

/* The debug pin (SWIO). */
#define PIN_WEACT_SWIO PD1
