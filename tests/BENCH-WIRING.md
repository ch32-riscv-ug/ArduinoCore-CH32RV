# The preferred OEP wiring (per family)

[日本語](BENCH-WIRING.ja.md)

`tests/bench_wiring.py` writes this page (do not edit it by hand). It matches the conditions under which tests
skip ("no labelled line is ..." and so on) against the labels on the probes now, ch32-device-data's pin table
(the roles and routes of timers, USARTs, SPI, I2C, ADC and DAC), the variant's default pins, and the part's
keep-off pads (crystal, USB, debug and so on).

- Every line can be added as `<port>@<pin>` (a plain line needing no role). Lines with roles (SD, CAN and so on)
  are in the table of [The permanent bench](BENCH.md) §5, and so are the wiring rules (RVSWD, UART and NRST
  near +, never touching a BOOT pin tied to GND).
- "Pads to add" is the smallest candidate per condition; one shared with another condition's candidate meets
  both with one line. "Lines to add" at the top gathers them per stand without repeats.
- Debug (SWDIO and SWCLK on two-wire series, SWIO on V003), reset (NRST) and console lines count as done when
  they carry their role label (`.swdio@<pin>` and so on; NRST also as `.nrst` without a pin). A two-wire series
  also counts as done on one wire (`.swio@`) (V006, V205 and H417 do not attach over two wires from OEP).
- OPA, comparator and CAN loopback are the DUT's self tests and need no lines (they work as long as the pad is
  not a keep-off pad).
- About 16 lines per P4 as a guide ([The permanent bench](BENCH.md) §5). When short, take rows from the top
  (conditions most tests use).

## Lines to add (pin order)

The "pads to add" of the per-condition tables gathered per stand without repeats, in pin order, written as
labels (only debug, reset and console lines carry roles; the rest are plain lines).

"Lines to relabel" are lines already run that lack their role label (`.swclk@` and so on).

| Stand | Lines to add | Lines to relabel |
|---|---|---|
| CH32V003F4U6 (v003f4u6-uia) | 0: none | none |
| CH32V003F4P6 (v003f4p6) | 0: none | none |
| CH32V006K8U6 (v006k8u6) | 0: none | none |
| CH32V103R8T6 (v103r8t6-evt) | 0: none | none |
| CH32V203C8T6 (v203c8t6) | 0: none | none |
| CH32V205RCT6 (v205rct6-pico) | 0: none | none |
| CH32V307VCT6 (no port) | 26: `<port>@pa0`, `<port>@pa1`, `<port>@pa2`, `<port>@pa4`, `<port>@pa5`, `<port>@pa6`, `<port>@pa7`, `<port>@pa8`, `<port>.rx@pa9`, `<port>.tx@pa10`, `<port>.swdio@pa13`, `<port>.swclk@pa14`, `<port>@pa15`, `<port>@pb6`, `<port>@pb7`, `<port>@pc0`, `<port>@pc1`, `<port>@pc4`, `<port>@pd1`, `<port>@pd3`, `<port>@pd5`, `<port>@pe2`, `<port>@pe3`, `<port>@pe4`, `<port>@pe5`, `<port>.nrst` | none |
| CH32V407WEU6 (v407weu6-yd-p4) | 4: `v407weu6-yd-p4@pa7`, `v407weu6-yd-p4@pb6`, `v407weu6-yd-p4@pb7`, `v407weu6-yd-p4.nrst` | none |
| CH32L103C8T6 (l103c8t6-pico) | 0: none | none |
| CH32X035C8T6 (x035c8t6-pico) | 0: none | none |
| CH32X315MCU6 (x315mcu6-pico) | 0: none | none |
| CH32H417QEU6 (h417qeu6-pico) | 0: none | none |

## CH32V003F4U6 (v003f4u6-uia)

- Port: `oep://0070070d9394/v003f4u6-uia`
- Lines now: PA1, PA2, PC0, PC1, PC2, PC3, PC4, PC5, PC6, PC7, PD0, PD2
- Console (rx / tx): PD5, PD6
- Keep-off pads: PA1, PA2, PD1, PD3, PD4, PD7
- Lines to add (0, pin order): none

| Condition | Tests | Now | Pads to add |
|---|---|---|---|
| Debug (SWIO) | upload, debugger (run_hardware) | done |  |
| Reset (NRST) | upload, periph (reset reason) | done |  |
| Console UART (rx is the DUT's TX, tx the DUT's RX) | READY and answers of every test | done |  |
| Product board (uiapduino:pro-micro-ch32v003-v1.4): general peripheral tests run on a general stand | runtime, hid, softusb, softusb-upload, softusb-hid, softusb-mouse, softusb-gamepad, softusb-consumer, softusb-system, softusb-custom only | done |  |

## CH32V003F4P6 (v003f4p6)

- Port: `oep://30eda0e34a0e/v003f4p6`
- Lines now: PC0, PC1, PC2, PC3, PC4, PC5, PC6, PC7, PD0, PD2, PD3, PD4
- Console (rx / tx): PD5, PD6
- Keep-off pads: PA1, PA2, PD1, PD7
- Lines to add (0, pin order): none

| Condition | Tests | Now | Pads to add |
|---|---|---|---|
| Debug (SWIO) | upload, debugger (run_hardware) | done |  |
| Reset (NRST) | upload, periph (reset reason) | done |  |
| Console UART (rx is the DUT's TX, tx the DUT's RX) | READY and answers of every test | done |  |
| 2 GPIO lines | gpio, periph (sleep / watchdog), SoftwareSerial | done |  |
| A timer's CH1 or CH2 | signals (PWM, capture, one-pulse trigger, timerPulseIn) | done |  |
| CH1 and CH2 of one timer and route | signals::test_pwm_timer, test_phase_shift | done |  |
| CHx, CHxN, BKIN (same route) | signals::test_complementary (braking with BKIN too) | done |  |
| CH1-CH3 and CH1N-CH3N (same route) | signals::test_six_step | done |  |
| A pad with CHxN only (analogWrite() takes CHxN) | signals::test_pwm_complementary | done |  |
| A timer pad found only on a remap route | signals::test_pwm_route | done |  |
| An ADC channel | periph (analogRead, stream, watchdog), adc | done |  |
| The ADC's external trigger pad and another channel | adc (beginExternal) | done |  |
| A second USART (TX and RX) | uart (Serial2 and so on), IrDA, with RS485's DE | n/a | no pad of this part meets it |
| CTS or RTS of the console's USART | uart::test_uart_flow | done |  |
| CK of the console's USART (same route) | uart-sync::test_uart_synchronous (UsartSPI) | done |  |
| Wire's default SDA and SCL | wire | done |  |
| 2 lines for SoftWire (not Wire's pins, different EXTI numbers) | softwire | done |  |
| SPI's default SCK, MISO, MOSI and a CS (setHwCs too if it is the NSS pad) | spi (transferAsync, setHwCs) | done |  |
| 4 lines for SoftSPI (SCK and CS on different EXTI numbers) | softspi | done |  |

## CH32V006K8U6 (v006k8u6)

- Port: `oep://30eda0e343c6/v006k8u6`
- Lines now: PA0, PA3, PA4, PA5, PA6, PB0, PB1, PB2, PB3, PB4, PB5, PB6, PC0, PC1, PC2, PC3, PC4, PC5, PC6, PC7, PD0, PD2, PD3, PD4, PD7
- Console (rx / tx): PD5, PD6
- Keep-off pads: PA1, PA2, PA7, PB3, PD1
- Lines to add (0, pin order): none

| Condition | Tests | Now | Pads to add |
|---|---|---|---|
| Debug (SWDIO, SWCLK), one wire (SWIO) for now | upload, debugger (run_hardware) | done |  |
| Reset (NRST) | upload, periph (reset reason) | done |  |
| Console UART (rx is the DUT's TX, tx the DUT's RX) | READY and answers of every test | done |  |
| 2 GPIO lines | gpio, periph (sleep / watchdog), SoftwareSerial | done |  |
| A timer's CH1 or CH2 | signals (PWM, capture, one-pulse trigger, timerPulseIn) | done |  |
| CH1 and CH2 of one timer and route | signals::test_pwm_timer, test_phase_shift | done |  |
| CHx, CHxN, BKIN (same route) | signals::test_complementary (braking with BKIN too) | done |  |
| CH1-CH3 and CH1N-CH3N (same route) | signals::test_six_step | done |  |
| A pad with CHxN only (analogWrite() takes CHxN) | signals::test_pwm_complementary | done |  |
| A timer pad found only on a remap route | signals::test_pwm_route | done |  |
| An ADC channel | periph (analogRead, stream, watchdog), adc | done |  |
| The ADC's external trigger pad and another channel | adc (beginExternal) | done |  |
| A second USART (TX and RX) | uart (Serial2 and so on), IrDA, with RS485's DE | done |  |
| CTS or RTS of the console's USART | uart::test_uart_flow | done |  |
| Wire's default SDA and SCL | wire | done |  |
| 2 lines for SoftWire (not Wire's pins, different EXTI numbers) | softwire | done |  |
| SPI's default SCK, MISO, MOSI and a CS (setHwCs too if it is the NSS pad) | spi (transferAsync, setHwCs) | done |  |
| 4 lines for SoftSPI (SCK and CS on different EXTI numbers) | softspi | done |  |

## CH32V103R8T6 (v103r8t6-evt)

- Port: `oep://80f1b2d80a34/v103r8t6-evt`
- Lines now: PA0, PA1, PA2, PA3, PA4, PA5, PA6, PA7, PA8, PB0, PB1, PB6, PB7, PB8, PB9, PB10, PB11, PB12, PB13, PB14, PB15, PC0, PC1, PC2, PC3, PC4, PC5, PC6, PC13
- Console (rx / tx): PA9, PA10
- Keep-off pads: PA11, PA12, PA13, PA14, PB2, PC14, PC15
- Lines to add (0, pin order): none

| Condition | Tests | Now | Pads to add |
|---|---|---|---|
| Debug (SWDIO, SWCLK) | upload, debugger (run_hardware) | done |  |
| Reset (NRST) | upload, periph (reset reason) | done |  |
| Console UART (rx is the DUT's TX, tx the DUT's RX) | READY and answers of every test | done |  |
| 2 GPIO lines | gpio, periph (sleep / watchdog), SoftwareSerial | done |  |
| A timer's CH1 or CH2 | signals (PWM, capture, one-pulse trigger, timerPulseIn) | done |  |
| CH1 and CH2 of one timer and route | signals::test_pwm_timer, test_phase_shift | done |  |
| CHx, CHxN, BKIN (same route) | signals::test_complementary (braking with BKIN too) | done |  |
| CH1-CH3 and CH1N-CH3N (same route) | signals::test_six_step | n/a | the candidates are only keep-off pads or the console: PA10, PA9 |
| A pad with CHxN only (analogWrite() takes CHxN) | signals::test_pwm_complementary | done |  |
| A timer pad found only on a remap route | signals::test_pwm_route | done |  |
| An ADC channel | periph (analogRead, stream, watchdog), adc | done |  |
| The ADC's external trigger pad and another channel | adc (beginExternal) | n/a | no pad of this part meets it |
| A second USART (TX and RX) | uart (Serial2 and so on), IrDA, with RS485's DE | done |  |
| CTS or RTS of the console's USART | uart::test_uart_flow | n/a | the candidates are only keep-off pads or the console: PA11, PA12 |
| CK of the console's USART (same route) | uart-sync::test_uart_synchronous (UsartSPI) | done |  |
| Wire's default SDA and SCL | wire | done |  |
| 2 lines for SoftWire (not Wire's pins, different EXTI numbers) | softwire | done |  |
| SPI's default SCK, MISO, MOSI and a CS (setHwCs too if it is the NSS pad) | spi (transferAsync, setHwCs) | done |  |
| 4 lines for SoftSPI (SCK and CS on different EXTI numbers) | softspi | done |  |

## CH32V203C8T6 (v203c8t6)

- Port: `oep://e8f60ae84e28/v203c8t6`
- Lines now: PA0, PA1, PA2, PA3, PA4, PA5, PA6, PA7, PA8, PA15, PB0, PB1, PB6, PB7, PB13
- Console (rx / tx): PA9, PA10
- Keep-off pads: PA11, PA12, PA13, PA14, PB2, PB6, PB7, PC14, PC15
- Lines to add (0, pin order): none

| Condition | Tests | Now | Pads to add |
|---|---|---|---|
| Debug (SWDIO, SWCLK) | upload, debugger (run_hardware) | done |  |
| Reset (NRST) | upload, periph (reset reason) | done |  |
| Console UART (rx is the DUT's TX, tx the DUT's RX) | READY and answers of every test | done |  |
| 2 GPIO lines | gpio, periph (sleep / watchdog), SoftwareSerial | done |  |
| A timer's CH1 or CH2 | signals (PWM, capture, one-pulse trigger, timerPulseIn) | done |  |
| CH1 and CH2 of one timer and route | signals::test_pwm_timer, test_phase_shift | done |  |
| CHx, CHxN, BKIN (same route) | signals::test_complementary (braking with BKIN too) | done |  |
| CH1-CH3 and CH1N-CH3N (same route) | signals::test_six_step | n/a | the candidates are only keep-off pads or the console: PA10, PA9 |
| A pad with CHxN only (analogWrite() takes CHxN) | signals::test_pwm_complementary | done |  |
| A timer pad found only on a remap route | signals::test_pwm_route | done |  |
| An ADC channel | periph (analogRead, stream, watchdog), adc | done |  |
| The ADC's external trigger pad and another channel | adc (beginExternal) | n/a | no pad of this part meets it |
| A second USART (TX and RX) | uart (Serial2 and so on), IrDA, with RS485's DE | done |  |
| CTS or RTS of the console's USART | uart::test_uart_flow | n/a | the candidates are only keep-off pads or the console: PA11, PA12 |
| CK of the console's USART (same route) | uart-sync::test_uart_synchronous (UsartSPI) | done |  |
| Wire's default SDA and SCL | wire | done |  |
| 2 lines for SoftWire (not Wire's pins, different EXTI numbers) | softwire | done |  |
| SPI's default SCK, MISO, MOSI and a CS (setHwCs too if it is the NSS pad) | spi (transferAsync, setHwCs) | done |  |
| 4 lines for SoftSPI (SCK and CS on different EXTI numbers) | softspi | done |  |

## CH32V205RCT6 (v205rct6-pico)

- Port: `oep://30eda0e31108/v205rct6-pico`
- Lines now: PA2, PA3, PA6, PA7, PA8, PA9, PA10, PA14, PA15, PB2, PB3, PB4, PB5, PB8, PB9, PB10, PB11, PC0, PC3, PC4, PC5, PC6, PC7, PC8
- Console (rx / tx): PB6, PB7
- Keep-off pads: PA0, PA1, PA11, PA12, PA13, PA14, PB6, PB7, PC14, PC15
- Lines to add (0, pin order): none

| Condition | Tests | Now | Pads to add |
|---|---|---|---|
| Debug (SWDIO, SWCLK), one wire (SWIO) for now | upload, debugger (run_hardware) | done |  |
| Reset (NRST) | upload, periph (reset reason) | done |  |
| Console UART (rx is the DUT's TX, tx the DUT's RX) | READY and answers of every test | done |  |
| 2 GPIO lines | gpio, periph (sleep / watchdog), SoftwareSerial | done |  |
| A timer's CH1 or CH2 | signals (PWM, capture, one-pulse trigger, timerPulseIn) | done |  |
| CH1 and CH2 of one timer and route | signals::test_pwm_timer, test_phase_shift | done |  |
| CHx, CHxN, BKIN (same route) | signals::test_complementary (braking with BKIN too) | n/a | no pad of this part meets it |
| CH1-CH3 and CH1N-CH3N (same route) | signals::test_six_step | done |  |
| A pad with CHxN only (analogWrite() takes CHxN) | signals::test_pwm_complementary | done |  |
| A timer pad found only on a remap route | signals::test_pwm_route | done |  |
| An ADC channel | periph (analogRead, stream, watchdog), adc | done |  |
| The ADC's external trigger pad and another channel | adc (beginExternal) | n/a | no pad of this part meets it |
| A second USART (TX and RX) | uart (Serial2 and so on), IrDA, with RS485's DE | done |  |
| CTS or RTS of the console's USART | uart::test_uart_flow | n/a | no pad of this part meets it |
| PIOC's IO0 | pioc::test_pioc_pulses | done |  |
| Wire's default SDA and SCL | wire | done |  |
| 2 lines for SoftWire (not Wire's pins, different EXTI numbers) | softwire | done |  |
| SPI's default SCK, MISO, MOSI and a CS (setHwCs too if it is the NSS pad) | spi (transferAsync, setHwCs) | done |  |
| 4 lines for SoftSPI (SCK and CS on different EXTI numbers) | softspi | done |  |

## CH32V307VCT6 (no port)

- Port: not on OEP (WCH-Link only)
- Lines now: none
- Console (rx / tx): PA9, PA10 (unwired: Serial's default pins)
- Keep-off pads: PA11, PA12, PA13, PA14, PB2, PB6, PB7, PC14, PC15
- Lines to add (26, pin order): `<port>@pa0`, `<port>@pa1`, `<port>@pa2`, `<port>@pa4`, `<port>@pa5`, `<port>@pa6`, `<port>@pa7`, `<port>@pa8`, `<port>.rx@pa9`, `<port>.tx@pa10`, `<port>.swdio@pa13`, `<port>.swclk@pa14`, `<port>@pa15`, `<port>@pb6`, `<port>@pb7`, `<port>@pc0`, `<port>@pc1`, `<port>@pc4`, `<port>@pd1`, `<port>@pd3`, `<port>@pd5`, `<port>@pe2`, `<port>@pe3`, `<port>@pe4`, `<port>@pe5`, `<port>.nrst`

| Condition | Tests | Now | Pads to add |
|---|---|---|---|
| Debug (SWDIO, SWCLK) | upload, debugger (run_hardware) | missing | PA13 (swdio), PA14 (swclk) |
| Reset (NRST) | upload, periph (reset reason) | missing | NRST (nrst) |
| Console UART (rx is the DUT's TX, tx the DUT's RX) | READY and answers of every test | missing | PA9 (rx), PA10 (tx) |
| 2 GPIO lines | gpio, periph (sleep / watchdog), SoftwareSerial | missing | PA0, PA1 |
| A timer's CH1 or CH2 | signals (PWM, capture, one-pulse trigger, timerPulseIn) | missing | PD1 |
| CH1 and CH2 of one timer and route | signals::test_pwm_timer, test_phase_shift | missing | PD1, PD3 |
| CHx, CHxN, BKIN (same route) | signals::test_complementary (braking with BKIN too) | missing | PD1, PE3, PE2 |
| CH1-CH3 and CH1N-CH3N (same route) | signals::test_six_step | missing | PD1, PE3, PD3, PE4, PD5, PE5 |
| A pad with CHxN only (analogWrite() takes CHxN) | signals::test_pwm_complementary | missing | PA5 |
| A timer pad found only on a remap route | signals::test_pwm_route | missing | PA15 |
| An ADC channel | periph (analogRead, stream, watchdog), adc | missing | PA0 |
| The ADC's external trigger pad and another channel | adc (beginExternal) | n/a | no pad of this part meets it |
| A DAC output | periph (analogWrite's DAC) | missing | PA4 |
| A second USART (TX and RX) | uart (Serial2 and so on), IrDA, with RS485's DE | missing | PC0, PC1 |
| CTS or RTS of the console's USART | uart::test_uart_flow | missing | PC4 |
| CK of the console's USART (same route) | uart-sync::test_uart_synchronous (UsartSPI) | missing | PA8 |
| Wire's default SDA and SCL | wire | missing | PB7, PB6 |
| 2 lines for SoftWire (not Wire's pins, different EXTI numbers) | softwire | missing | PA0, PA1 |
| SPI's default SCK, MISO, MOSI and a CS (setHwCs too if it is the NSS pad) | spi (transferAsync, setHwCs) | missing | PA5, PA6, PA7 |
| 4 lines for SoftSPI (SCK and CS on different EXTI numbers) | softspi | missing | PA0, PA1, PA15, PA2 |

## CH32V407WEU6 (v407weu6-yd-p4)

- Port: `oep://30eda0ea068b/v407weu6-yd-p4`
- Lines now: PA0, PA1, PA2, PA4, PA5, PA6, PA8, PA14, PA15, PB1, PB8, PB9, PB13, PC4, PE0, PE1
- Console (rx / tx): PA9, PA10
- Keep-off pads: PA11, PA12, PA13, PA14, PB2, PB6, PB7, PC14, PC15, PE12
- Lines to add (4, pin order): `v407weu6-yd-p4@pa7`, `v407weu6-yd-p4@pb6`, `v407weu6-yd-p4@pb7`, `v407weu6-yd-p4.nrst`

| Condition | Tests | Now | Pads to add |
|---|---|---|---|
| Debug (SWDIO, SWCLK), one wire (SWIO) for now | upload, debugger (run_hardware) | done |  |
| Reset (NRST) | upload, periph (reset reason) | missing | NRST (nrst) |
| Console UART (rx is the DUT's TX, tx the DUT's RX) | READY and answers of every test | done |  |
| 2 GPIO lines | gpio, periph (sleep / watchdog), SoftwareSerial | done |  |
| A timer's CH1 or CH2 | signals (PWM, capture, one-pulse trigger, timerPulseIn) | done |  |
| CH1 and CH2 of one timer and route | signals::test_pwm_timer, test_phase_shift | done |  |
| CHx, CHxN, BKIN (same route) | signals::test_complementary (braking with BKIN too) | done |  |
| CH1-CH3 and CH1N-CH3N (same route) | signals::test_six_step | n/a | the candidates are only keep-off pads or the console: PA10, PA13, PA9, PB6, PB7 |
| A pad with CHxN only (analogWrite() takes CHxN) | signals::test_pwm_complementary | done |  |
| A timer pad found only on a remap route | signals::test_pwm_route | done |  |
| An ADC channel | periph (analogRead, stream, watchdog), adc | done |  |
| The ADC's external trigger pad and another channel | adc (beginExternal) | n/a | no pad of this part meets it |
| A DAC output | periph (analogWrite's DAC) | done |  |
| A second USART (TX and RX) | uart (Serial2 and so on), IrDA, with RS485's DE | done |  |
| CTS or RTS of the console's USART | uart::test_uart_flow | done |  |
| CK of the console's USART (same route) | uart-sync::test_uart_synchronous (UsartSPI) | done |  |
| Wire's default SDA and SCL | wire | missing | PB7, PB6 |
| 2 lines for SoftWire (not Wire's pins, different EXTI numbers) | softwire | done |  |
| SPI's default SCK, MISO, MOSI and a CS (setHwCs too if it is the NSS pad) | spi (transferAsync, setHwCs) | missing | PA7 |
| 4 lines for SoftSPI (SCK and CS on different EXTI numbers) | softspi | done |  |
| A WS2812 block (ARGB) pad | signals::test_rgb_led_hardware | done |  |

## CH32L103C8T6 (l103c8t6-pico)

- Port: `oep://e8f60ae84dc6/l103c8t6-pico`
- Lines now: PA0, PA1, PA2, PA3, PA4, PA5, PA6, PA7, PA8, PA15, PB6, PB7, PB13
- Console (rx / tx): PA9, PA10
- Keep-off pads: PA11, PA12, PA13, PA14, PB2, PB6, PB7, PC14, PC15, PD0, PD1
- Lines to add (0, pin order): none

| Condition | Tests | Now | Pads to add |
|---|---|---|---|
| Debug (SWDIO, SWCLK) | upload, debugger (run_hardware) | done |  |
| Reset (NRST) | upload, periph (reset reason) | done |  |
| Console UART (rx is the DUT's TX, tx the DUT's RX) | READY and answers of every test | done |  |
| 2 GPIO lines | gpio, periph (sleep / watchdog), SoftwareSerial | done |  |
| A timer's CH1 or CH2 | signals (PWM, capture, one-pulse trigger, timerPulseIn) | done |  |
| CH1 and CH2 of one timer and route | signals::test_pwm_timer, test_phase_shift | done |  |
| CHx, CHxN, BKIN (same route) | signals::test_complementary (braking with BKIN too) | done |  |
| CH1-CH3 and CH1N-CH3N (same route) | signals::test_six_step | n/a | the candidates are only keep-off pads or the console: PA10, PA14, PA9 |
| A pad with CHxN only (analogWrite() takes CHxN) | signals::test_pwm_complementary | done |  |
| A timer pad found only on a remap route | signals::test_pwm_route | done |  |
| An ADC channel | periph (analogRead, stream, watchdog), adc | done |  |
| The ADC's external trigger pad and another channel | adc (beginExternal) | n/a | no pad of this part meets it |
| A second USART (TX and RX) | uart (Serial2 and so on), IrDA, with RS485's DE | done |  |
| CTS or RTS of the console's USART | uart::test_uart_flow | done |  |
| CK of the console's USART (same route) | uart-sync::test_uart_synchronous (UsartSPI) | done |  |
| Wire's default SDA and SCL | wire | done |  |
| 2 lines for SoftWire (not Wire's pins, different EXTI numbers) | softwire | done |  |
| SPI's default SCK, MISO, MOSI and a CS (setHwCs too if it is the NSS pad) | spi (transferAsync, setHwCs) | done |  |
| 4 lines for SoftSPI (SCK and CS on different EXTI numbers) | softspi | done |  |

## CH32X035C8T6 (x035c8t6-pico)

- Port: `oep://80f1b2d835d6/x035c8t6-pico`
- Lines now: PA1, PA2, PA3, PA4, PA5, PA6, PA7, PA10, PA11, PA13, PB0, PB1, PB2, PB3, PB4, PB5, PB6, PB7, PB8, PB9, PC6, PC7
- Console (rx / tx): PB10, PB11
- Keep-off pads: PA21, PC14, PC15, PC16, PC17, PC18, PC19
- Lines to add (0, pin order): none

| Condition | Tests | Now | Pads to add |
|---|---|---|---|
| Debug (SWDIO, SWCLK) | upload, debugger (run_hardware) | done |  |
| Reset (NRST) | upload, periph (reset reason) | done |  |
| Console UART (rx is the DUT's TX, tx the DUT's RX) | READY and answers of every test | done |  |
| 2 GPIO lines | gpio, periph (sleep / watchdog), SoftwareSerial | done |  |
| A timer's CH1 or CH2 | signals (PWM, capture, one-pulse trigger, timerPulseIn) | done |  |
| CH1 and CH2 of one timer and route | signals::test_pwm_timer, test_phase_shift | done |  |
| CHx, CHxN, BKIN (same route) | signals::test_complementary (braking with BKIN too) | done |  |
| CH1-CH3 and CH1N-CH3N (same route) | signals::test_six_step | n/a | the candidates are only keep-off pads or the console: PA21, PB10, PB11, PC14, PC15, PC18, PC19 |
| A pad with CHxN only (analogWrite() takes CHxN) | signals::test_pwm_complementary | done |  |
| A timer pad found only on a remap route | signals::test_pwm_route | done |  |
| An ADC channel | periph (analogRead, stream, watchdog), adc | done |  |
| The ADC's external trigger pad and another channel | adc (beginExternal) | n/a | no pad of this part meets it |
| A second USART (TX and RX) | uart (Serial2 and so on), IrDA, with RS485's DE | done |  |
| CTS or RTS of the console's USART | uart::test_uart_flow | done |  |
| CK of the console's USART (same route) | uart-sync::test_uart_synchronous (UsartSPI) | done |  |
| PIOC's IO0 | pioc::test_pioc_pulses | done |  |
| Wire's default SDA and SCL | wire | done |  |
| 2 lines for SoftWire (not Wire's pins, different EXTI numbers) | softwire | done |  |
| SPI's default SCK, MISO, MOSI and a CS (setHwCs too if it is the NSS pad) | spi (transferAsync, setHwCs) | done |  |
| 4 lines for SoftSPI (SCK and CS on different EXTI numbers) | softspi | done |  |

## CH32X315MCU6 (x315mcu6-pico)

- Port: `oep://80f1b2d80946/x315mcu6-pico`
- Lines now: PA0, PA1, PA2, PA5, PA6, PA10, PA11, PA14, PA15, PC4, PC5, PC6, PD3
- Console (rx / tx): PD4, PD5
- Keep-off pads: PA13, PA14, PD2, PD4, PD5, PD6, PD7
- Lines to add (0, pin order): none

| Condition | Tests | Now | Pads to add |
|---|---|---|---|
| Debug (SWDIO, SWCLK), one wire (SWIO) for now | upload, debugger (run_hardware) | done |  |
| Reset (NRST) | upload, periph (reset reason) | done |  |
| Console UART (rx is the DUT's TX, tx the DUT's RX) | READY and answers of every test | done |  |
| 2 GPIO lines | gpio, periph (sleep / watchdog), SoftwareSerial | done |  |
| A timer's CH1 or CH2 | signals (PWM, capture, one-pulse trigger, timerPulseIn) | done |  |
| CH1 and CH2 of one timer and route | signals::test_pwm_timer, test_phase_shift | done |  |
| CHx, CHxN, BKIN (same route) | signals::test_complementary (braking with BKIN too) | done |  |
| CH1-CH3 and CH1N-CH3N (same route) | signals::test_six_step | done |  |
| A pad with CHxN only (analogWrite() takes CHxN) | signals::test_pwm_complementary | done |  |
| A timer pad found only on a remap route | signals::test_pwm_route | done |  |
| An ADC channel | periph (analogRead, stream, watchdog), adc | done |  |
| The ADC's external trigger pad and another channel | adc (beginExternal) | n/a | no pad of this part meets it |
| A second USART (TX and RX) | uart (Serial2 and so on), IrDA, with RS485's DE | done |  |
| CTS or RTS of the console's USART | uart::test_uart_flow | n/a | no pad of this part meets it |
| Wire's default SDA and SCL | wire | n/a | the candidates are only keep-off pads or the console: PD4, PD5 |
| 2 lines for SoftWire (not Wire's pins, different EXTI numbers) | softwire | done |  |
| SPI's default SCK, MISO, MOSI and a CS (setHwCs too if it is the NSS pad) | spi (transferAsync, setHwCs) | done |  |
| 4 lines for SoftSPI (SCK and CS on different EXTI numbers) | softspi | done |  |
| A WS2812 block (ARGB) pad | signals::test_rgb_led_hardware | done |  |

## CH32H417QEU6 (h417qeu6-pico)

- Port: `oep://e8f60ae84dc2/h417qeu6-pico`
- Lines now: PA0, PA1, PA4, PA5, PA6, PA7, PA13, PA14, PB0, PB1, PB8, PB10, PB11, PC0, PD4, PD5, PD6, PD7, PD15, PE9, PE11, PE13, PF3, PF5, PF8
- Console (rx / tx): PB14, PB15
- Keep-off pads: PA11, PA12, PB3, PB4, PB8, PB9, PC14, PC15
- Lines to add (0, pin order): none

| Condition | Tests | Now | Pads to add |
|---|---|---|---|
| Debug (SWDIO, SWCLK), one wire (SWIO) for now | upload, debugger (run_hardware) | done |  |
| Reset (NRST) | upload, periph (reset reason) | done |  |
| Console UART (rx is the DUT's TX, tx the DUT's RX) | READY and answers of every test | done |  |
| 2 GPIO lines | gpio, periph (sleep / watchdog), SoftwareSerial | done |  |
| A timer's CH1 or CH2 | signals (PWM, capture, one-pulse trigger, timerPulseIn) | done |  |
| CH1 and CH2 of one timer and route | signals::test_pwm_timer, test_phase_shift | done |  |
| CHx, CHxN, BKIN (same route) | signals::test_complementary (braking with BKIN too) | done |  |
| CH1-CH3 and CH1N-CH3N (same route) | signals::test_six_step | done |  |
| A pad with CHxN only (analogWrite() takes CHxN) | signals::test_pwm_complementary | done |  |
| A timer pad found only on a remap route | signals::test_pwm_route | done |  |
| An ADC channel | periph (analogRead, stream, watchdog), adc | done |  |
| The ADC's external trigger pad and another channel | adc (beginExternal) | n/a | no pad of this part meets it |
| A DAC output | periph (analogWrite's DAC) | done |  |
| A second USART (TX and RX) | uart (Serial2 and so on), IrDA, with RS485's DE | done |  |
| CTS or RTS of the console's USART | uart::test_uart_flow | done |  |
| PIOC's IO0 | pioc::test_pioc_pulses | done |  |
| Wire's default SDA and SCL | wire | done |  |
| 2 lines for SoftWire (not Wire's pins, different EXTI numbers) | softwire | done |  |
| SPI's default SCK, MISO, MOSI and a CS (setHwCs too if it is the NSS pad) | spi (transferAsync, setHwCs) | done |  |
| 4 lines for SoftSPI (SCK and CS on different EXTI numbers) | softspi | done |  |
| An HSADC input (PF8-PF10, VDDIO) | hsadc | done |  |

## M030

The CH32M030G8R7 board is a motor board, and its pins are never made outputs (defect m030-motor-stage). No
wiring is done for tests that drive GPIOs.

