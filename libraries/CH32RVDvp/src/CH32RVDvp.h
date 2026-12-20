/* The digital video port (DVP): a camera sensor's frames received into RAM.
 * Receive side only - the sensor's own set-up (its registers, over SCCB /
 * I2C) is the sketch's.
 *
 *     CH32RVDvp dvp;
 *     dvp.begin(320 * 2, 240);              // PCLK cycles a row (RGB565 on 8 lines: 2 a pixel), rows
 *     alignas(32) static uint8_t frame[640 * 240];   // dvp.frameBytes()
 *     dvp.captureFrame(frame);              // one frame, waits for it
 *
 * Rows land rowStride() bytes apart: a row's bytes rounded up to 32 (the
 * DMA writes whole 32-byte blocks, the rest of the last one zeros). With 10
 * or 12 data lines each sample is a 16-bit value. The buffer is 32-byte
 * aligned and frameBytes() long.
 *
 * The pads: each signal's first pad in the variant's CH32RV_DVP_PADS that no
 * signal before it took, unless setPins() names others (on V307 / V317 /
 * V4x7 they all have to be on one route).
 * V307 / V317, V407 / V467, H415 / H416 / H417. */
#pragma once

#include <Arduino.h>

class CH32RVDvp {
public:
    /* Other pads than the defaults: `data` count 8, 10 or 12 (D0 first).
     * Before begin(); false for a pad that is not that signal's, or one pad
     * named twice. */
    bool setPins(pin_size_t pclk, pin_size_t hsync, pin_size_t vsync, const pin_size_t *data, uint8_t count);
    /* Which levels and edge carry data: HSYNC high, VSYNC high and the rising
     * PCLK by default. Before begin(). */
    void setPolarity(bool hsyncHigh, bool vsyncHigh, bool pclkRising);
    /* `width` PCLK cycles of data a row, `height` rows, `bits` 8, 10 or 12
     * data lines. False for other values, or where there is no DVP. */
    bool begin(uint16_t width, uint16_t height, uint8_t bits = 8);
    void end();

    /* Bytes from one row's start to the next's in the buffer. */
    uint32_t rowStride() const { return _stride; }
    /* The buffer a frame needs. */
    uint32_t frameBytes() const { return _stride * _height; }

    /* The next whole frame into `buf` (32-byte aligned, frameBytes()):
     * true once it has come, false after `timeoutMs` or when the receiver
     * lost data (its FIFO overflowed). */
    bool captureFrame(uint8_t *buf, uint32_t timeoutMs = 1000);
    /* The same without waiting: false when not begun, `buf` is not aligned,
     * or a frame is under way. */
    bool captureAsync(uint8_t *buf);
    /* True from captureAsync() until its frame is in. */
    bool busy() const { return _busy; }
    /* Called from the DVP's interrupt when a frame is in (ok false: the
     * FIFO overflowed, the frame is not whole). */
    void onFrame(void (*callback)(bool ok)) { _onFrame = callback; }
    /* The rows of the last frame that came into the buffer. */
    uint16_t rowsReceived() const { return _rows; }

private:
    friend struct CH32RVDvpIrq;
    void isr();
    bool pad(pin_size_t pin, uint8_t role, uint32_t &v1, uint32_t &v2, bool apply);
    bool fits(const int16_t *pins, uint32_t v1, uint32_t v2);

    int16_t _pins[15] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
    bool _chosen = false;
    uint32_t _route1 = 0xFFFFFFFFu, _route2 = 0;   /* the pads' route (PCFR1 / PCFR2 values; ~0: per-pad functions) */
    uint8_t _cr0Polar = (1u << 1);      /* V_POLAR 1 (VSYNC high), H_POLAR 0 (HSYNC high), P_POLAR 0 (rising) */
    uint8_t _bits = 8;
    uint16_t _width = 0, _height = 0;
    uint32_t _stride = 0;
    bool _begun = false;
    volatile bool _busy = false, _ok = false;
    volatile uint16_t _rowDone = 0, _rows = 0;
    uint8_t *_buf = nullptr;
    void (*_onFrame)(bool ok) = nullptr;
};
