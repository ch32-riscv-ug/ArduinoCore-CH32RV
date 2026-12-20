# CH32RVDvp

[日本語](README.ja.md)

The digital video port (DVP) of CH32V307 / V317, V407 / V467 and CH32H41x: a camera sensor's frames, clocked in on PCLK and framed by HSYNC and VSYNC, written into RAM by the DVP's own DMA. Only the receiving side: the sensor's clock and its registers (over SCCB / I2C) are set up by the sketch. No Arduino or arduino-esp32 counterpart (arduino-esp32's camera driver is a separate component, esp32-camera).

```cpp
#include <CH32RVDvp.h>

CH32RVDvp dvp;
alignas(32) static uint8_t frame[320 * 60];       // dvp.frameBytes()

void setup() {
  dvp.begin(160 * 2, 60);                          // PCLK cycles a row (RGB565 on 8 lines: 2 a pixel), rows
}

void loop() {
  if (dvp.captureFrame(frame)) {                   // the next whole frame
    // frame[row * dvp.rowStride() + column]
  }
}
```

| Function | Meaning |
|---|---|
| `setPins(pclk, hsync, vsync, data, count)` | Before `begin()`: the pads, `data` an array of `count` (8, 10 or 12) pads from D0. False for a pad that is not that signal's, or one pad named twice |
| `setPolarity(hsyncHigh, vsyncHigh, pclkRising)` | Before `begin()`: the HSYNC / VSYNC level that marks data, the PCLK edge that samples it (HSYNC high, VSYNC high, rising by default) |
| `begin(width, height, bits = 8)` | `width` PCLK cycles of data in a row, `height` rows, `bits` data lines (8, 10, 12). False for other values or where there is no DVP |
| `rowStride()` / `frameBytes()` | Bytes from one row's start to the next / the buffer a frame needs |
| `captureFrame(buf, timeoutMs = 1000)` | The next whole frame into `buf`; false after the timeout or when the receiver lost data (its FIFO overflowed) |
| `captureAsync(buf)` / `busy()` | The same without waiting; `busy()` is true until the frame is in |
| `onFrame(callback)` | `callback(bool ok)` from the DVP's interrupt when a frame is in (ok false: not whole) |
| `rowsReceived()` | The rows of the last frame that came into the buffer |
| `end()` | Stops the DVP |

- The buffer is 32-byte aligned and `frameBytes()` long. Each row starts `rowStride()` bytes after the one before it: the row's bytes rounded up to 32 (the DMA writes whole 32-byte blocks). With 10 or 12 data lines each sample takes 16 bits.
- A capture starts at the next VSYNC and takes one frame (the DVP's snapshot mode); `captureFrame()` again for the next.
- The pads: without `setPins()`, each signal takes the first pad of the variant's `CH32RV_DVP_PADS` that no signal before it took. Those can be the console's or the debug pads (V307 / V317 / V407 / V467: D0 / D1 on PA9 / PA10, where `Serial` is; H41x: D6 / D7 on PB8 / PB9, the SWD pads): name others with `setPins()` where the board has them. On V307 / V317 / V407 / V467 all the pads have to be on one route (the variant's table says which).
- Not covered: JPEG mode, cropping (the DVP's window registers), continuous capture into two frame buffers.

## Examples

- [DvpFrameInfo](examples/DvpFrameInfo/README.md): a frame a second, whether it came whole, a checksum and its first bytes.
