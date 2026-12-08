# WeActCH32X035Peripherals

[日本語](README.ja.md)

Combine USB, PD, two UARTs, SPI, ADC and PWM on the WeAct CH32X035 Core Board, with explicit pin names. To start, try the small [WeActCH32X035](../../WeActCH32X035/WeActCH32X035Basic/README.md) first.

## Hardware and connections

Use the target board and match UART/SPI wiring to the sketch pin table. USB CDC requires a data connection; PD tests require a suitable supply.

## Uploading

- **The first time (by hand):** pick the port `ch32rv-bootloader://WAIT_FOR_BOOT`, press Upload, and once it waits, plug
  the USB in while holding the DOWNLOAD key (the factory USB ISP returns to the app after about 10 s without an upload,
  so enter it after pressing Upload).
- **From then on (automatic):** this sketch keeps `SerialUSB` up, so picking its `ch32rv-app://...` port or the same
  USB's serial port and pressing Upload is enough: no DOWNLOAD key.
- **After a sketch that does not drive the USB:** the next upload takes the first-time steps again (the DOWNLOAD key).
  To keep uploading automatically, have the sketch keep a `CH32RVUsbDevice` USB device up (`SerialUSB.begin()` or the like).

See [WeActCH32X035](../../WeActCH32X035/WeActCH32X035Basic/README.md) and [upload routes](../../../../../../docs/upload-routes.ja.md) (Japanese).

## Steps and expected results

Observe LED/PWM changes and ADC/PD status on `Serial` and connected `SerialUSB`. Remove unused features one at a time.

## API and processing flow

UART and SPI initialization specify pins. Read USB communication state and PD contract separately. `status(Print &out)` shares one output routine between UART and CDC.

## Adapting the example

Check the comments for pin conflicts. Enabling I2C requires removing the USB or debug-pin function it replaces. Compare schematics before using this on another X035 board.

### Board connections and shared pins

This template targets the WeAct CH32X035 Core Board with CH32X035F8U6. Use the schematic for your board revision.

| Function | Sketch pins | Notes |
|---|---|---|
| LED | PB12 | High turns it on |
| `Serial` | TX PA2, RX PA3 | USART2 |
| `Serial1` | TX PB0, RX PB1 | USART4 |
| SPI | SCK PA5, MISO PA6, MOSI PA7, CS PA4 | CS is an ordinary GPIO |
| ADC | A0 / PA0, A1 / PA1 | Match input voltage to the analog supply |
| PWM | PB11 | Keeps the UART, SPI and ADC pins free |
| USB data | D− PC16, D+ PC17 | Separate from the CC pins |
| USB PD | CC1 PC14, CC2 PC15 | Contract status is independent of CDC communication |
| Debug | PC18 / PC19 | Shared with one optional I2C route |

Only one optional I2C pair can be enabled: SDA PC18 / SCL PC19 replaces debug-pin use, or SDA PC17 / SCL PC16 replaces USB data. For PC18 / PC19, call `CH32RV.releaseDebugPins()` before `Wire.begin()` (without it `Wire.begin()` returns false; after it no WCH-Link or OEP probe can attach until the next reset, so upload over USB). Uncomment `<Wire.h>`, the chosen pair and `Wire.begin()` together, after disabling the conflicting function. The package does not expose every USART route, so do not assume `Serial` must use USART1.

The DOWNLOAD key participates in the board's factory-upload entry. Follow the [upload routes](../../../../../../docs/upload-routes.ja.md) (Japanese) rather than treating it as an ordinary application button.

## Related documentation

- [Sketch](WeActCH32X035Peripherals.ino)
- [Basic example setup and index](../../../README.md)
- [Example guide](../../../../../../docs/examples.md)
- [Sketch composition guide](../../../../../../docs/sketch-guide.ja.md) (Japanese)
