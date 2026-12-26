# Choosing a chip

[日本語](choosing-a-chip.ja.md)

For anyone about to buy or design a board: tables that narrow the CH32 series down from what you want to do.
If you already have a chip, go on to [Getting started](getting-started.md).

## At a glance

| What you want | Series |
|---|---|
| As cheap and small as possible: LEDs, buttons, sensors, servos | CH32V003, V002, V004 to V007 |
| The same size with more room (62 KB of flash, 8 KB of RAM) | CH32V006, V007 |
| Upload and talk over one USB-C cable, or use USB PD | CH32X035 |
| Run from 5 V | CH32V00x, V103, X033 / X035 |
| General purpose, many peripherals, much written about it | CH32V203 |
| Run from a battery (sleep, a low-power timer, a 32.768 kHz crystal) | CH32L103 |
| Much calculation (FPU), more memory, a DAC or an SD card over SDIO | CH32V303 / V305 / V307 / V317 |
| Ethernet | CH32V208, V307 / V317, V407 / V467, H417 |
| Ethernet and HTTPS | CH32V407 / V467, H417 (V307 / V317 too, with more of the memory given to RAM) |
| USB High Speed (480 Mbit/s) | CH32V305 / V307 / V317, V205, V407 / V467, X305 / X315, H41x |
| USB SuperSpeed (5 Gbit/s), a camera, a display, the fastest CPU | CH32H417 |

There is no Wi-Fi and no Bluetooth. CH32V208 has the circuit for Bluetooth LE, but this core does not support it.

## The series

Flash and RAM are what a sketch can use, in KB, as the chip leaves the factory. On the series marked * Tools > Flash / RAM Split changes the division.
The clock is this core's default.

| Series | Clock | Flash | RAM | Supply | USB | Also |
|---|---|---|---|---|---|---|
| V002 | 48 MHz | 16 | 4 | 2.0-5.5 V | - | |
| V003 | 48 MHz | 16 | 2 | 2.7-5.5 V | - | 10-bit ADC |
| V004, V005 | 48 MHz | 32 | 6 | V004: 2.7-5.5 V, V005: 2.0-5.5 V | - | |
| V006 | 48 MHz | 62 (F4U6: 16) | 8 (F4U6: 4) | 2.0-5.5 V | - | |
| V007, M007 | 48 MHz | 62 | 8 | 2.0-5.5 V | - | M007 is for motors |
| V103 | 72 MHz | 32 / 64 | 10 / 20 | 2.7-5.5 V | FS | |
| V203 | 144 MHz | 32 / 64, RB 128 * | 10 / 20, RB 64 * | 1.8-3.6 V | FS | CAN. Ethernet on RB |
| V205 | 160 MHz | 256 | 32 | 1.8-3.6 V | HS, FS | CAN, USB PD |
| V208 | 144 MHz | 128 * | 64 * | 2.4-3.6 V | FS | Ethernet, CAN |
| V303 | 144 MHz | 128, RC / VC 256 * | 32, RC / VC 64 * | 2.4-3.6 V | FS | FPU, DAC, SDIO, CAN |
| V305 | 144 MHz | 128, CC 256 | 32, CC 64 | 2.4-3.6 V | HS, FS | FPU, DAC, CAN |
| V307, V317 | 144 MHz | 256 * | 64 * | 2.4-3.6 V | HS, FS | FPU, Ethernet, DAC, SDIO, CAN |
| V407, V467 | 200 MHz | 512 * (KE: 480) | 200 * | 2.9-3.6 V | HS (two on the larger packages) | Vector instructions, Ethernet, DAC, SDIO, CAN, LCD |
| X033, X035 | 48 MHz | 62 | 20 | 2.0-5.5 V | FS | USB PD on X035 |
| X305, X315 | 240 MHz | 192 | 64 | 2.8-3.6 V | HS; X315 also SS (device) | FPU, USB PD |
| L103, M103 | 96 MHz | 64 | 20 | 1.8-3.6 V | FS | CAN, USB PD, low-power timer |
| M030 | 72 MHz | 64 | 12 | See the datasheet | FS | For motors (gate drivers inside) |
| H415, H417 | 400 MHz + 100 MHz | 512 | 512 | See the datasheet | HS, FS; H417 also SS | Two cores, FPU, CAN, DAC, SDIO, USB PD, high-speed ADC, camera, LCD. Ethernet on H417 |
| H416 | 400 MHz + 100 MHz | 480 | 512 | See the datasheet | SS, HS, FS | Two cores, FPU, CAN, USB PD |

FS is 12 Mbit/s, HS 480 Mbit/s and SS 5 Gbit/s. Within a series, the parts with few pins lack some of the peripherals.
What this core supports, and the limits, are in [Support and limits by series](../reference/support-status.md) and the [peripheral support table](../reference/peripheral-support.md).

## How much room things take

On any series these come on top of your own code (flash / RAM, roughly).

| What you use | Flash | RAM |
|---|---|---|
| An empty sketch | Under 1 KB | 16 bytes |
| `Serial` | 1-2 KB | About 200 bytes |
| USB serial (`SerialUSB`) | About 14 KB | About 3 KB |
| An SD card with files | About 17 KB (about 28 KB on chips with more than 64 KB of flash) | About 2 KB (5 KB there) |
| Ethernet, TCP, a web server | About 40-50 KB | About 33-37 KB |
| HTTPS | About 145-200 KB | 40 KB, and 35 KB more while connected |

How to write for V003 (16 KB / 2 KB) is in [Writing for a small chip](small-sketch.md).

## Reading a part number

Example: CH32V203**C8T6**

| Character | Meaning | Values |
|---|---|---|
| 1st | Number of pins | J = 8, D = 12, A = 16, F = 20, E = 24, G = 28, K = 32, C = 48, R = 64, W = 68, V = 100, Q = 128 |
| 2nd | Flash size | 4 = 16 KB, 6 = 32 KB, 8 = 64 KB, B = 128 KB, C = 256 KB, E = 512 KB |
| 3rd | Package | T = LQFP, U = QFN, P = TSSOP, M = SOP, R = QSOP |
| 4th | Temperature range | 6 = −40 to 85 °C, 7 = −40 to 105 °C |

There are exceptions; the datasheet has the exact values. If you solder by hand, T, P, M and R are the easy ones.

## What to check on a board

- **How it is uploaded to.** Over USB-C alone (X035 and others), or with a probe (WCH-LinkE)? V00x needs a probe, except on boards with a USB bootloader such as the UIAPduino ([Getting started](getting-started.md)).
- **The crystals.** Ethernet and USB High Speed need an external crystal. For keeping time, a 32.768 kHz one is good to have too.
- **Which controller the USB connector goes to.** On chips with two, it differs from board to board.
- **The 5.1 kΩ on USB-C.** A board without the CC resistors gets no power over a C-to-C cable.

The product boards with an entry of their own in the board list come with their pin numbers and upload method set up; [README](../../README.md) lists them. For any other board choose the "Generic" entry of the chip's series.
