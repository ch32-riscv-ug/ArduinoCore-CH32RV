# I2COledSH1106TinyGFX

[日本語](README.ja.md)

Draws text, a counter and a bar on an SH1106 (128x64 OLED, I2C) with the [TinyGFX](https://github.com/tanakamasayuki/TinyGFX)
library: a font and shapes, small enough for a 2 KB part. The same picture with U8g2 is
[I2COledSH1106U8g2](../I2COledSH1106U8g2/README.md); without a display library, [I2COledSH1106](../I2COledSH1106/README.md).

## What you need and wiring

An SH1106 I2C module: VCC to 3.3 V, GND, SDA and SCL to the sketch's pins (pull-ups and address as in
[I2COledSH1106](../I2COledSH1106/README.md)).

TinyGFX is not bundled with the core: install "TinyGFX" from the Library Manager. This example's sketch.yaml names the
version it was checked with (0.4.0), so a profile build installs that one.

## Operation and expected result

`HELLO, SH1106!`, `CH32RV + TINYGFX` and `UPTIME <seconds> S` show, and the bar at the bottom fills in 10 seconds and
starts again (the Silkscreen font draws every letter as a capital).

## API and flow

- **The bus is the sketch's**: TinyGFX never calls `Wire.begin()`. The sketch opens it with `Wire.setPins()` and
  `Wire.begin()`, then calls `lcd.begin()`.
- **Drawn a page at a time**: the panel gets a 128-byte buffer (one page = 128 x 8 pixels), and
  `panel.render(lcd, scene)` clears, draws with `scene()` and sends, page by page. `scene()` draws in screen coordinates;
  what falls outside the page is dropped. On V003 (2 KB of RAM): about 7.9 KB of flash and 392 B of RAM (U8g2's version:
  13.2 KB and 464 B).
- **The font**: TinyGFX has no fonts of its own. `font_silkscreen8.h` is Google Fonts' Silkscreen (SIL Open Font
  License 1.1) made into a CellFont with the [LGFX Font Tool](https://github.com/tanakamasayuki/LGFXFontToolJs); the
  command that rebuilds it is at the top of the file (`npx lgfx-font-tool@3.0.0 build --google Silkscreen --em 8 ...`).
  Keep the license notice at the top of the file.
- **Numbers**: `TinyGFXPrint` is a Print, so `lcd.print(seconds)` prints a number as it is.

## When you change it

- With RAM to spare, a whole-screen buffer (`TinyGFXPanelSH1106_128x64::kBufferBytes`, 1 KB) lets you draw and then send
  only the pages that changed with `panel.display()`, instead of `render()`.
- For an SSD1306 module use `TinyGFX/panels/SSD1306_128x64.h` and `TinyGFXPanelSSD1306_128x64`.
- Other fonts come from the LGFX Font Tool the same way (`--google <family> --em <px>`, ...); a larger font takes more
  flash.
- **WeAct CH32X035 (F8U6)** on PC18 / PC19: switch to the commented pins and set `USE_DEBUG_PADS` to 1 (a USB device is
  kept up, so the next upload goes over USB).

## Related

- [The sketch](I2COledSH1106TinyGFX.ino)
- [I2COledSH1106U8g2](../I2COledSH1106U8g2/README.md): the U8g2 version
- [I2COledSH1106](../I2COledSH1106/README.md): without a display library
- [I2CScanner](../I2CScanner/README.md): find the module's address
- [The library's API](../../README.md)
