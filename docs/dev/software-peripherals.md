# Peripherals implemented in software

[日本語](software-peripherals.ja.md)

## Criteria

A library that replaces a hardware peripheral with GPIO is bundled only when:

- It can be used as the same Arduino API type as the hardware version
- It does not depend on the core's private APIs
- Its supported speeds and CPU use can be stated in its README
- It is of practical value on small packages without the silicon peripheral
- When timing cannot be kept it does not communicate silently, and the API can report the failure

## What is implemented

| Library | Implemented | Limits |
|---|---|---|
| `SoftSPI` | Controller, peripheral (`SPI_PERIPHERAL`) | Polling. Uses more CPU than hardware SPI. The peripheral follows SCK by polling |
| `SoftSPISlave` | Slave (framed by CS) | Pin-change interrupts. One per bit, handled within half a period of the edge. SCK and CS on different EXTI lines |
| `SoftWire` | Controller, target | Open-drain GPIO. Handles clock stretching and timeouts. The target follows by pin-change interrupts and holds SCL while it works. SDA and SCL on different EXTI lines |
| `SoftwareSerial` | Transmit and receive (Arduino's SoftwareSerial API; `begin(speed, config)` for 5-8 bits, parity, 2 stop bits) | Receiving reads a frame from the pin-change interrupt of the start bit (SysTick puts each bit's sample at its centre; `listen()` measures the interrupt latency and subtracts it). Transmitting masks interrupts for one frame. Half duplex like AVR, one port listening at a time. RX coexists with EXTI of other bit numbers (not checked on the bench) |
| `rgbLedWrite()` (a core function, arduino-esp32's name) and `ch32rv_rgb_led_write()` (chains) | 24 bits for one WS2812 / SK6812-type LED (GRB, other orders with `rgbLedWriteOrdered()`), or a byte string in one frame | Interrupts are masked for the frame (about 30 µs per LED). At 72 MHz and above SysTick times the edges; below that, instruction counts in RAM do (1.625 µs per bit at 8 MHz). It does not wait for the latch. Separate calls in a chain stretch the gap (13 µs on V006 at 24 MHz), so chains use the byte-string function. On the ARGB pins of V4x7 and X3x5 (PA15 and others) the same function sends with the ARGB block and DMA, without masking interrupts (build only) |
| `SoftPWM` (the SoftPWM library) | The same API as the classic AVR SoftPWM (`SoftPWMBegin()`, `SoftPWMSet()`, `SoftPWMSetFadeTime()` and others). 60 Hz, 256 steps, up to 16 pins | Pins are driven from the interrupt of one `timerBegin()` timer (15.4 kHz for 60 Hz). The timer is taken by `SoftPWMBegin()` and returned by `SoftPWMEnd(ALL)`. signals::test_soft_pwm (V203, X035) |

`SoftSPI` derives from `SPIClass` (the SPI library), `SoftWire` from `TwoWire` (the Wire library) and `SoftwareSerial`
(the SoftwareSerial library) from `Stream`, so they can be passed to libraries that take the corresponding Arduino API.
Each library's README is the source of truth for its own API, pin order and supported modes.

## What is not implemented

A software implementation is kept out of the core when it hides hardware capabilities, masks interrupts for long, or
fights another bundled library for resources. Protocols that a library outside the core covers completely are left to
that ecosystem.
