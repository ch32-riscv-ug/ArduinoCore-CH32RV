# I2COledSH1106TinyGFX

[日本語](README.ja.md)

Draws text and a counter (TinyGFX's built-in text fonts) and a bar (shapes) on an SH1106 (128x64 OLED, I2C) with the
[TinyGFX](https://github.com/tanakamasayuki/TinyGFX) library, small enough for a 2 KB part. The U8g2 version is
[I2COledSH1106U8g2](../I2COledSH1106U8g2/README.md); without a display library, [I2COledSH1106](../I2COledSH1106/README.md).

## What you need and wiring

An SH1106 I2C module: VCC to 3.3 V, GND, SDA and SCL to the sketch's pins (pull-ups and address as in
[I2COledSH1106](../I2COledSH1106/README.md)).

TinyGFX is not bundled with the core: install "TinyGFX" from the Library Manager. This example's sketch.yaml names the
version it uses (1.0.0), so a profile build installs that one.

## Operation and expected result

`Hello, SH1106!`, `CH32RV + TinyGFX`, `uptime` and the seconds in big digits with `S` show, and the bar at the bottom fills in 10
seconds and starts again.

## API and flow

- **The bus is the sketch's**: TinyGFX never calls `Wire.begin()`. The sketch opens it with `Wire.setPins()` and
  `Wire.begin()`, then calls `lcd.begin()`; `text.clear()` then clears the whole screen.
- **Text and drawing on one screen:** the text goes through TinyGFX's text classes (its examples OledText and
  OledText16): `TinyGFXText` (5x8, 25 characters x 8 rows) and `TinyGFXText16` (7x14, a line two rows high, cut to the
  digits with `TINYGFX_TEXT16_FIRST` / `_LAST`). Their fonts are built in and each character goes straight to the panel.
  The bar is ordinary TinyGFX drawing (`drawRect`, `fillRect`) through the panel's buffer. The two split the screen by
  page (8-pixel row): text on rows 0-5, the bar on pages 6-7 (y 48-63). `display()` sends only the pages drawing touched,
  so the text stays. Text and shapes must not share a page: sending the page would wipe the text in it.
- **No flicker:** nothing is cleared. The seconds only gain digits, and a new digit covers the `S` printed after the old
  number, so the number is simply printed again over itself.
- **The bar a page at a time**: the panel gets a 128-byte buffer (one page = 128 x 8 pixels).
  `panel.render(lcd, draw, 6, 2)` (TinyGFX 1.0.0) clears it, draws the bar with `draw` and sends it, for pages 6 and 7 in
  turn; nothing else is sent. It needs a one-page buffer: with any other it does nothing and returns false. `draw` is a
  lambda, which compiles smaller than passing a function by name. On V003 (2 KB of RAM): about 7.2 KB of flash and 388 B of RAM (U8g2's version: 13.2 KB and 464 B).
- **Numbers**: the text classes are a Print, so `big.print(seconds)` prints a number as it is.

## When you change it

- With RAM to spare, a whole-screen buffer (`TinyGFXPanelSH1106_128x64::kBufferBytes`, 1 KB) needs no band: draw, then
  `panel.display()` sends only the pages that changed (CH32RV's example
  [WeActCH32X035OledSH1106TinyGFX](../../../CH32RV/examples/08.Boards/WeActCH32X035/WeActCH32X035OledSH1106TinyGFX/README.md)).
- For an SSD1306 module use `TinyGFX/panels/SSD1306_128x64.h` and `TinyGFXPanelSSD1306_128x64` (`TINYGFX_PANEL` follows).
- Other fonts or sizes of text: TinyGFX's ordinary drawing with a font made by the
  [LGFX Font Tool](https://github.com/tanakamasayuki/LGFXFontToolJs) (TinyGFX's docs/FONTS.md); a larger font takes more
  flash.
- **WeAct CH32X035 (F8U6)** on PC18 / PC19: switch to the commented pins and set `USE_DEBUG_PADS` to 1 (a USB device is
  kept up, so the next upload goes over USB).

## Related

- [The sketch](I2COledSH1106TinyGFX.ino)
- [I2COledSH1106U8g2](../I2COledSH1106U8g2/README.md): the U8g2 version
- [I2COledSH1106](../I2COledSH1106/README.md): without a display library
- [I2CScanner](../I2CScanner/README.md): find the module's address
- [The library's API](../../README.md)
