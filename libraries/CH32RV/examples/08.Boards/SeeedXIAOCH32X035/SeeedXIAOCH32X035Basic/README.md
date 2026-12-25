# SeeedXIAOCH32X035Basic

[日本語](README.ja.md)

The smallest start for the Seeed Studio XIAO CH32X035: blink the LED, step the RGB LED's colour once a second, and print
the battery's voltage on the USB-C serial port (`SerialUSB`). One USB cable uploads it and shows the output.

## Hardware and connections

A XIAO CH32X035 and a USB-C cable. Select the board "Seeed Studio XIAO CH32X035". It runs without a battery (the voltage
printed then means nothing).

## Uploading

The upload uses the USB bootloader inside the chip (the factory USB ISP). **It erases the TinyUF2 the board comes with**, and
a sketch has the whole 62 KB. To get the UF2 drive back, write it again with Seeed's "XIAO CH32X035 Bootloader Recovery
Kit".

- **The first time:** pick the port `ch32rv-bootloader://WAIT_FOR_BOOT`, press Upload, and once it waits, plug the USB in
  while holding the B (BOOT) button. Take a battery off first (the chip enters it only from a power-up).
- **From then on:** while this sketch runs, pick the `ch32rv-app://...` port or the USB serial port and press Upload.
- **After a sketch that does not drive the USB:** the next upload takes the first-time steps again (the B button).

See [upload routes](../../../../../../docs/guide/upload-routes.md).

## Steps and expected results

The LED turns on and off once a second, and the RGB LED goes red, green, blue. Open the serial monitor on the USB serial
port: lines like `hello from XIAO CH32X035, battery 4012 mV` arrive once a second. Pressing and releasing the R button
starts the sketch again.

R is on a GPIO (PB12), not on a reset pin of the chip. A sketch that should restart on it reads it, as this one does.

## Board pins

| Function | Name | Pads | Notes |
|---|---|---|---|
| Numbers 0-10 | D0-D10 | PA0, PA1, PA2, PA3, PC19, PC18, PB10, PB11, PA5, PA6, PA7 | the board's edge |
| Numbers 11-17 | D11-D17 | PC3, PB0, PB3, PB4, PB1, PB6, PB7 | test points on the back |
| Analog | A0-A5 | PA0-PA3, PC3 (D11), PB0 (D12) | `analogRead()` reads D8, D9, D10 and D15 too |
| UART (`Serial`) | TX, RX | D6 / PB10, D7 / PB11 | USART1 |
| I2C (`Wire`) | SDA, SCL | D4 / PC19, D5 / PC18 | also the debug pins: `Wire.begin()` switches them to I2C by itself; a debugger cannot attach from then until the next reset |
| SPI | SCK, MISO, MOSI, SS | D8 / PA5, D9 / PA6, D10 / PA7, D13 / PB3 | SS is a plain GPIO |
| LED | `LED_BUILTIN` | PA4 | LOW lights it |
| RGB LED | `PIN_NEOPIXEL` | PB8 | WS2812B, `rgbLedWrite()` |
| R button | `USER_BTN` | PB12 | LOW while pressed |
| Battery voltage | `A6`, `BAT_EN` | PC0, PB9 | `BAT_EN` HIGH puts half the battery's voltage on A6 |
| USB data | | D- PC16, D+ PC17 | used by `SerialUSB`; the B button is on D+ |

## No USB PD

The parts on VBUS stand 5.5 V, and the 5V pin is VBUS itself. Asking a charger for more than 5 V over PD would destroy the
board and what is wired to it. So with this board selected, a sketch that uses
[CH32RVUsbPd](../../../../../CH32RVUsbPd/README.md) does not build. 5 V comes from the USB-C without PD.

**"Generic CH32X035" has no such check.** Always select "Seeed Studio XIAO CH32X035" for this board.

## Related documentation

- [Sketch](SeeedXIAOCH32X035Basic.ino)
- [Basic example setup and index](../../../README.md)
- [USB serial examples (CH32RVUsbDevice)](../../../../../CH32RVUsbDevice/examples/README.md)
- [Seeed Studio's page](https://wiki.seeedstudio.com/xiao-ch32x035-getting-started/)
