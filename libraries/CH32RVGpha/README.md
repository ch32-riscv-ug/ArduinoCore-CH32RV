# CH32RVGpha

[日本語](README.ja.md)

The graphics DMA of CH32H415 / H416 / H417 (GPHA, CH32H417RM chapter 44): rectangles of pixels filled, copied with
their pixel format converted, and two blended, by the hardware.

```cpp
#include <CH32RVGpha.h>
CH32RVGpha gpha;
CH32RVGpha::Surface screen{frame, CH32RVGphaFormat::Rgb565, 320};   // pixels, format, pixels a line
gpha.fill(screen, 10, 20, 100, 50, 0xFF2040C0);               // x, y, w, h, ARGB
gpha.copy(icon, 0, 0, screen, 40, 40, 32, 32);                // 32 x 32 from icon's (0, 0) to screen's (40, 40)
gpha.blend(sprite, 0, 0, screen, 40, 40, screen, 40, 40, 32, 32, 200);   // sprite over screen, 200/255 overall
```

## API

| Function | What it does |
|---|---|
| `fill(to, x, y, w, h, argb)` | `to`'s rectangle set to `0xAARRGGBB` |
| `copy(from, fx, fy, to, tx, ty, w, h)` | `from`'s rectangle into `to`, its pixels converted to `to`'s format |
| `blend(fg, fx, fy, bg, bx, by, to, tx, ty, w, h, alpha)` | `fg` over `bg` into `to`, weighed by `fg`'s alpha times `alpha / 255` |
| `setPalette(argb, count, background)` | The colour table an indexed source (L8 ...) looks up: `count` (1 .. 256) colours `0xAARRGGBB`, for the foreground (`copy()`'s source, `blend()`'s fg) or, `background` true, `blend()`'s bg |
| `setLayerColor(rgb, background)` | The colour (`0xRRGGBB`) an A8 / A4 source takes, for the foreground or, `background` true, `blend()`'s bg |
| `bitsOf(format)` | Bits a pixel |

### Without waiting

```cpp
gpha.onDone(frameDrawn);                                       // frameDrawn() from the GPHA's interrupt at the end
gpha.fillAsync(screen, 0, 0, 320, 240, 0xFF000000);            // returns at once; the CPU is free meanwhile
while (gpha.busy()) { /* other work */ }                       // or gpha.wait()
```

| Function | What it does |
|---|---|
| `fillAsync(...)` / `copyAsync(...)` / `blendAsync(...)` | The same three, started and left running: true once the GPHA has the job |
| `busy()` / `wait()` | Whether a job runs (paused too); wait for its end (driven from there with interrupts masked too). `wait()` is false when the GPHA refused the job (CEIF), or at once while it is paused |
| `onDone(cb)` | `cb()` from the GPHA's interrupt when a job started by the Async calls ends: a function, or a lambda with a small capture (CH32RVCallback); `nullptr` for none |
| `pause()` / `resume()` | Hold the job where it is / let it go on (CTLR.SUSP); false with no job, or when it is already so |
| `abort()` | Stop the job (what it wrote stays); `onDone()` is not called |

- While a job runs every other call (the waiting ones too) is refused with false; the buffers and the `CH32RVGpha`
  object stay as they are until it ends (the object's destructor stops a job left running).
- The hardware's speed does not change with the CPU busy: a 240 x 160 RGB565 fill takes 386 us either way, and the
  CPU's own memory copies meanwhile run about 12 % slower.

Formats: ARGB8888, RGB888, RGB565, ARGB1555, ARGB4444 (in and out) and L8, AL44, AL88, L4, A8, A4 (in only). The
indexed L8, AL44, AL88 and L4 look their colours up in the table `setPalette()` loads; A8 and A4 take `setLayerColor()`'s
colour, their pixels giving the alpha. A configuration the hardware refuses (CEIF) returns false, as does every call on a
series without the GPHA.

## How the hardware behaves (CH32H417)

- The fill colour (OCOLR) is ARGB8888 whatever the output format (the STM32 DMA2D takes the output's).
- Conversion to RGB565 keeps the high bits; expansion from RGB565 copies the high bits low (the manual's tables).
- The colour table does not take the GPHA's own load (CMAR, CS, START); the CPU's writes, a colour at a time, do
  (`setPalette()` does that).
- A blend comes out up to 3 below the exact `(a * f + (255 - a) * b) / 255` per channel (opaque white over black: 0xFD).

Tests: selfapi's `test_gpha` (each mode against the CPU's own reckoning; the Async forms against the waiting ones, a
160 x 120 `fillAsync()` with `onDone()`, `pause()` / `resume()`, `abort()`), with CPU Core V5F and V3F.

## Examples

- [GphaSpeed](examples/GphaSpeed/README.md): A 160 x 120 frame filled and a picture copied into it, by the GPHA and by the CPU, timed.
