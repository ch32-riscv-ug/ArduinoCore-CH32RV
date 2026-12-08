# SpiDisplayTinyGFX

[日本語](README.ja.md)

Text, the seconds since start and colour bars on an ST7789 display (240x240, 16-bit colour), drawn with the
[TinyGFX](https://github.com/tanakamasayuki/TinyGFX) library. The count and the bars are drawn again every second and
the time it took goes to `Serial`. The example that sends by DMA with no display library is
[SpiAsyncDisplay](../SpiAsyncDisplay/README.md).

## Wiring and preparation

As in [SpiAsyncDisplay](../SpiAsyncDisplay/README.md): wire the display's SCK and MOSI to SPI1's default pins, CS to
`PA4`, DC to `PA3` and RST to `PA2`, with power and a common GND (MISO is not used). The constants at the top of the
sketch change the pins. Check the display's voltage (mostly 3.3 V) and how its backlight is wired in that board's
documents.

TinyGFX is not bundled with the core: install "TinyGFX" from the Library Manager (the example uses 0.4.0; a build through the
sketch.yaml's profile installs that version).

## What you should see

`CH32RV + TINYGFX` at the top, `UPTIME` and the seconds in large digits under it, and eight colour bars at the bottom
that move one place each second. `Serial` (115200 baud, 8N1) shows how long each redraw took (`draw us:`).

## API and flow

- **The bus:** SPI is the sketch's. The sketch calls `SPI.begin()`; TinyGFX only drives DC, CS and RST. An SD card or
  anything else on the same SPI shares it through `beginTransaction()` / `endTransaction()`.
- **No frame buffer:** drawing goes straight to the display, so little RAM is used (8.1 KB of flash and 376 B of RAM on
  a V203). Between `startWrite()` and `endWrite()` CS stays low, saving a transaction per shape.
- **Redrawing:** the seconds are written over with text that has a background colour, and what is left of the old number
  to the right is painted black, so there is no erase-then-draw flicker.
- **The font:** TinyGFX has no fonts of its own. `font_silkscreen8.h` is Google Fonts' Silkscreen (SIL Open Font License
  1.1) made into a CellFont with the [LGFX Font Tool](https://github.com/tanakamasayuki/LGFXFontToolJs), drawn larger
  with `setTextSize()`. The command that rebuilds it is at the top of the file. Keep the license notice there.

## Changing it

- Colours inverted: add `panel.invertDisplay(false)` after `lcd.begin()`; red and blue swapped: `panel.setRgbOrder(true)`
  before `lcd.begin()` (both are in the sketch as comments).
- Another size of ST7789: another panel from `TinyGFX/panels/` (`ST7789_240x320.h`, `ST7789_135x240.h`, ...).
- 24 MHz asked may come out slower through the SPI's divider ("Things worth knowing" in [SPI](../../README.md)).

## Before running it

Pick the board and the exact Part Number and check the sketch's pins against the schematic. The generated `sketch.yaml`
has the build profiles; a successful build is not a check of the wiring or of the hardware. See also the
[build rules](../../../../docs/examples-build-rules.ja.md) (Japanese) and the [upload routes](../../../../docs/upload-routes.ja.md) (Japanese).

## Related

- [Sketch](SpiDisplayTinyGFX.ino)
- [SpiAsyncDisplay](../SpiAsyncDisplay/README.md): no display library, drawing while DMA sends
- [The library's API](../../README.md)
