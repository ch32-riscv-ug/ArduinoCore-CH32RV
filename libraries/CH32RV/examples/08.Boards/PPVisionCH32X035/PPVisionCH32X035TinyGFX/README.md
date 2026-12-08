# PPVisionCH32X035TinyGFX

[日本語](README.ja.md)

The board from [ppvision/CH32X035](https://github.com/ppvision/CH32X035) (CH32X035G8U6, a 0.96" 160x80 ST7735 LCD,
two buttons, four LEDs) with its LCD drawn by the [TinyGFX](https://github.com/tanakamasayuki/TinyGFX) library: it
counts the buttons' presses on the LCD and lights the LEDs one after another. The version with Adafruit's library is
[PPVisionCH32X035](../../PPVisionCH32X035/PPVisionCH32X035Basic/README.md) (with the pin table and where the pins come from).

## Pins and preparation

The pins are those of [PPVisionCH32X035](../../PPVisionCH32X035/PPVisionCH32X035Basic/README.md): the LCD on SPI1 (SCK PA5 / MOSI PA7), CS PB4 /
DC PB1 / RST PB0; buttons UP / DOWN on PB8 / PB6; LEDs on PA0, PA1, PC0, PC3.

The LCD is the 160x80 "plugin" panel (offsets 26 / 1, BGR, inverted); TinyGFX's `TinyGFX/panels/ST7735_80x160.h` has the
same settings.

TinyGFX is not bundled with the core: install "TinyGFX" from the Library Manager (the example uses 0.4.0; a build through the
sketch.yaml's profile installs that version).

## Uploading and operation

- **Board menu:** CH32X035, Part Number CH32X035G8U6.
- **Uploading:** as in [PPVisionCH32X035](../../PPVisionCH32X035/PPVisionCH32X035Basic/README.md) (the first time through the USB bootloader with
  the BOOT key; the sketch keeps `SerialUSB` up, so later uploads need no key; removing the read protection is there too).
- **What it shows:** `CH32X035 + TINYGFX` at the top, a count in the middle, UP / DOWN boxes on the right that fill while
  the button is held. UP adds one, DOWN takes one away, and each change is printed on the USB serial port. The four LEDs
  light in turn every 200 ms.

## API and flow

- **The bus:** SPI is the sketch's. The sketch calls `SPI.begin()`; TinyGFX only drives DC and CS.
- **Redrawing:** there is no frame buffer; drawing goes straight to the LCD. The count is written over with text that has
  a background colour, and what is left of the old one to its right is painted black, so there is no erase-then-draw
  flicker (the font's letters differ in width, so a longer old number would show at the right).
- **The font:** TinyGFX has no fonts of its own. `font_silkscreen8.h` is Google Fonts' Silkscreen (SIL Open Font License
  1.1) made into a CellFont with the [LGFX Font Tool](https://github.com/tanakamasayuki/LGFXFontToolJs); `setTextSize(3)`
  draws the count three times as large. The command that rebuilds it is at the top of the file. Keep the license notice
  there.
- **Size:** 20.0 KB of flash and 2.8 KB of RAM (the USB device included).

## Changing it

- `lcd.setRotation(1)` is the orientation of the Adafruit version's `setRotation(3)`; 3 is upside down, 0 / 2 portrait
  (80x160).
- If another panel shows the colours inverted, add `panel.invertDisplay(false)` after `lcd.begin()`; red and blue
  swapped, `panel.setRgbOrder(false)` before `lcd.setRotation()` (the colour order goes out with the orientation). A picture shifted by a few pixels: use
  `TinyGFX/panels/ST7735_80x160_Offset24.h` and `TinyGFXPanelST7735_80x160_Offset24`.

## Related

- [Sketch](PPVisionCH32X035TinyGFX.ino)
- [PPVisionCH32X035](../../PPVisionCH32X035/PPVisionCH32X035Basic/README.md): the Adafruit version, and where the pins come from
- [ppvision/CH32X035](https://github.com/ppvision/CH32X035): the board's own sources and pictures
