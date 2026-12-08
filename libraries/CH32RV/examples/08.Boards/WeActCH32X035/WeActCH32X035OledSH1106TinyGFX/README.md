# WeActCH32X035OledSH1106TinyGFX

[日本語](README.ja.md)

An SH1106 (128x64 OLED, I2C) on the WeAct CH32X035 Core Board's PC18 (SDA) / PC19 (SCL), drawn with the
[TinyGFX](https://github.com/tanakamasayuki/TinyGFX) library: text, a counter and a bar. The U8g2 version is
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

TinyGFX is not bundled with the core: install "TinyGFX" from the Library Manager (the example uses 0.4.0; a build through the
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
- **What you should see:** `HELLO, SH1106!`, `WEACT CH32X035` and `UPTIME <seconds> S`, and the bar at the bottom growing over
  10 seconds and starting again (the Silkscreen font draws every letter as a capital).

## API and flow

- **A whole-screen buffer:** this chip has 20 KB of RAM, so the whole screen (1 KB) lives in `framebuffer`. `setup()` draws
  the fixed text and the frame and sends them; `loop()` draws again only what changes (the seconds and the bar) and calls
  `panel.display()`, which sends only the pages that changed. The one-page band for 2 KB parts is in Wire's example
  [I2COledSH1106TinyGFX](../../../../../Wire/examples/I2COledSH1106TinyGFX/README.md).
- **The font:** TinyGFX has no fonts of its own. `font_silkscreen8.h` is Google Fonts' Silkscreen (SIL Open Font License
  1.1) made into a CellFont with the [LGFX Font Tool](https://github.com/tanakamasayuki/LGFXFontToolJs); the command that
  rebuilds it is at the top of the file. Keep the license notice there.

## When you change it

- Keep `SerialUSB.begin()`. Giving the debug pads away with no USB device up leaves no way to upload but the DOWNLOAD key.
- For an SSD1306 module use `TinyGFX/panels/SSD1306_128x64.h` and `TinyGFXPanelSSD1306_128x64`.

## Related

- [The sketch](WeActCH32X035OledSH1106TinyGFX.ino)
- [WeActCH32X035OledSH1106](../../WeActCH32X035/WeActCH32X035OledSH1106/README.md): the U8g2 version
- [WeActCH32X035](../../WeActCH32X035/WeActCH32X035Basic/README.md): this board's small starting point and its pins
- [Using the debug pads (`releaseDebugPins()`)](../../../../README.md)
