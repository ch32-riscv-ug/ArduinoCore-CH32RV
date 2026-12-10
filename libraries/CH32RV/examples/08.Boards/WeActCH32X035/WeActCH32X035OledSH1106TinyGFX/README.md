# WeActCH32X035OledSH1106TinyGFX

[日本語](README.ja.md)

An SH1106 (128x64 OLED, I2C) on the WeAct CH32X035 Core Board's PC18 (SDA) / PC19 (SCL), drawn with the
[TinyGFX](https://github.com/tanakamasayuki/TinyGFX) library: text and a counter with its built-in text fonts, and a bar
drawn as shapes. The U8g2 version is
[WeActCH32X035OledSH1106](../../WeActCH32X035/WeActCH32X035OledSH1106/README.md).

## What you need and wiring

| SH1106 module | WeAct CH32X035 |
|---|---|
| VCC | 3.3 V |
| GND | GND |
| SDA | PC18 |
| SCL | PC19 |

Most modules carry pull-ups (4.7-10 kOhm); without them, add them to SDA and SCL. The address is 0x3C (0x3D with the
module's jumper moved; the sketch's `TinyGFXBusI2C bus(Wire, 0x3C)`).

TinyGFX is not bundled with the core: install "TinyGFX" from the Library Manager (the example uses 1.0.0; a build through the
sketch.yaml's profile installs that version).

## Upload and operation

On this board I2C is only on the debug pads PC18 / PC19 (or the USB pads PC16 / PC17). The sketch makes PC18 / PC19
ordinary pads with `CH32RV.releaseDebugPins()`, so no WCH-Link or OEP probe can attach until the next reset.

- **The first time (by hand):** as in [WeActCH32X035](../../WeActCH32X035/WeActCH32X035Basic/README.md): pick the port
  `ch32rv-bootloader://WAIT_FOR_BOOT`, press Upload, and once it waits, plug the USB in with the DOWNLOAD key held.
- **From then on (automatic):** the sketch keeps a USB device up (`SerialUSB`), so picking its `ch32rv-app://...` port or
  the same USB's serial port and pressing Upload is enough: no DOWNLOAD key. The debug pads are given away, so no probe
  can upload while this sketch runs.
- **After a sketch that does not drive the USB:** the next upload takes the first-time steps again (the DOWNLOAD key).
  To keep uploading automatically, have the sketch keep a `CH32RVUsbDevice` USB device up (`SerialUSB.begin()` or the like).
- **What you should see:** `Hello, SH1106!`, `WeAct CH32X035`, `uptime` and the seconds in big digits with `S`, and the bar at the
  bottom growing over 10 seconds and starting again.

## API and flow

- **Text and drawing on one screen:** the text goes through TinyGFX's text classes (its examples OledText and
  OledText16): `TinyGFXText` (5x8, 25 characters x 8 rows) and `TinyGFXText16` (7x14, a line two rows high, cut to the
  digits with `TINYGFX_TEXT16_FIRST` / `_LAST`). Their fonts are built in and each character goes straight to the panel.
  The bar is ordinary TinyGFX drawing (`drawRect`, `fillRect`) through the panel's buffer. The two split the screen by
  page (8-pixel row): text on rows 0-5, the bar on pages 6-7 (y 48-63). `display()` sends only the pages drawing touched,
  so the text stays. Text and shapes must not share a page: sending the page would wipe the text in it.
- **No flicker:** nothing is cleared. The seconds only gain digits, and a new digit covers the `S` printed after the old
  number, so the number is simply printed again over itself.
- **A whole-screen buffer for the drawing:** this chip has 20 KB of RAM, so the whole screen (1 KB) lives in
  `framebuffer`. `setup()` draws the bar's frame and calls `display()` once: the whole buffer goes out, which also clears
  the screen. After that the text is printed, and `loop()` redraws only the bar's inside, so `display()` sends pages 6-7
  only. The one-page band for 2 KB parts is in Wire's example
  [I2COledSH1106TinyGFX](../../../../../Wire/examples/I2COledSH1106TinyGFX/README.md).

## When you change it

- Keep `SerialUSB.begin()`. Giving the debug pads away with no USB device up leaves no way to upload but the DOWNLOAD key.
- For an SSD1306 module use `TinyGFX/panels/SSD1306_128x64.h` and `TinyGFXPanelSSD1306_128x64` (`TINYGFX_PANEL` follows).
- Other fonts or sizes of text: TinyGFX's ordinary drawing with a font made by the
  [LGFX Font Tool](https://github.com/tanakamasayuki/LGFXFontToolJs) (TinyGFX's docs/FONTS.md).

## Related

- [The sketch](WeActCH32X035OledSH1106TinyGFX.ino)
- [WeActCH32X035OledSH1106](../../WeActCH32X035/WeActCH32X035OledSH1106/README.md): the U8g2 version
- [WeActCH32X035](../../WeActCH32X035/WeActCH32X035Basic/README.md): this board's small starting point and its pins
- [Using the debug pads (`releaseDebugPins()`)](../../../../README.md)
