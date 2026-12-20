/* The graphics DMA of CH32H415 / H416 / H417 (GPHA, CH32H417RM chapter 44):
 * rectangles of pixels moved by the hardware - filled with a colour, copied
 * with their pixel format converted, or two blended into a third.
 *
 *   CH32RVGpha gpha;
 *   CH32RVGpha::Surface screen{frame, CH32RVGphaFormat::Rgb565, 320};   // pixels, format, pixels a line
 *   gpha.fill(screen, 10, 20, 100, 50, 0xFF2040C0);               // x, y, w, h, ARGB
 *   gpha.copy(icon, screen, 0, 0, 32, 32);                         // from (0, 0) of icon to (0, 0) of screen
 *
 * A Surface is a buffer of `pitch` pixels a line in one of the formats
 * below. Colours given to fill() are 0xAARRGGBB; a blend can come out up to 3
 * below the exact mix per channel (the hardware's rounding). fill() / copy() /
 * blend() wait for the end of the transfer (the CPU idles meanwhile; the
 * hardware is still faster than the CPU's own loop); fillAsync() /
 * copyAsync() / blendAsync() start it and return, the CPU free meanwhile,
 * with busy() / wait(), onDone() called from the GPHA's interrupt at the end,
 * and pause() / resume() between. Output formats are ARGB8888 .. ARGB4444; the L / A
 * formats are inputs only. Where the series has no GPHA (CH32RV_GPHA_BASE)
 * every call returns false. */
#pragma once

#include <Arduino.h>
#include <CH32RVCallback.h>
#include <stdint.h>

/* A surface's pixel format. Output (the destination of fill / copy / blend):
 * Argb8888 .. Argb4444; the L / A formats only as a source. */
enum class CH32RVGphaFormat : uint8_t {
    Argb8888 = 0,
    Rgb888 = 1,
    Rgb565 = 2,
    Argb1555 = 3,
    Argb4444 = 4,
    L8 = 5,
    Al44 = 6,
    Al88 = 7,
    L4 = 8,
    A8 = 9,
    A4 = 10,
};

class CH32RVGpha {
public:
    /* A function, or a lambda capturing at most two pointers (CH32RVCallback.h). */
    typedef CH32RVCallback<void()> Callback;

    ~CH32RVGpha();

    struct Surface {
        void *pixels;
        CH32RVGphaFormat format;
        uint16_t pitch;        /* pixels a line of the buffer */
    };

    /* The w x h rectangle at (x, y) of `to` set to argb (0xAARRGGBB). */
    bool fill(const Surface &to, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint32_t argb);
    /* The w x h rectangle at (fx, fy) of `from` into `to` at (tx, ty), its
     * pixels converted to `to`'s format. */
    bool copy(const Surface &from, uint16_t fx, uint16_t fy, const Surface &to, uint16_t tx, uint16_t ty, uint16_t w,
              uint16_t h);
    /* fg over bg into `to` (each its own rectangle's top left; w x h):
     * fg's alpha times `alpha` / 255 weighs fg against bg. */
    bool blend(const Surface &fg, uint16_t fx, uint16_t fy, const Surface &bg, uint16_t bx, uint16_t by,
               const Surface &to, uint16_t tx, uint16_t ty, uint16_t w, uint16_t h, uint8_t alpha = 255);

    /* The same three started and left running: true once the GPHA has it. Each of the six is false (nothing
     * started) while a job runs. The buffers stay as they are until it ends, and so does this object. */
    bool fillAsync(const Surface &to, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint32_t argb);
    bool copyAsync(const Surface &from, uint16_t fx, uint16_t fy, const Surface &to, uint16_t tx, uint16_t ty,
                   uint16_t w, uint16_t h);
    bool blendAsync(const Surface &fg, uint16_t fx, uint16_t fy, const Surface &bg, uint16_t bx, uint16_t by,
                    const Surface &to, uint16_t tx, uint16_t ty, uint16_t w, uint16_t h, uint8_t alpha = 255);
    /* A job started and not ended (paused too). */
    bool busy() const { return _running; }
    /* Until the job ends (driven from here too with interrupts masked): false when the GPHA refused it (a
     * configuration error) or while it is paused (it returns at once, the job left paused). */
    bool wait();
    /* Called from the GPHA's interrupt when a job started by the Async calls ends; nullptr for none. */
    void onDone(Callback cb);
    /* Hold the running job where it is / let it go on (CTLR.SUSP); false with no job, or already so. */
    bool pause();
    bool resume();
    /* Stop the job (what it wrote stays); onDone() is not called. */
    void abort();

    /* The colour table an indexed source (L8, AL44, AL88, L4) looks up: count
     * (1 .. 256) colours 0xAARRGGBB, for the foreground layer - copy()'s
     * source and blend()'s fg - or (background true) blend()'s bg. Kept until
     * set again. */
    bool setPalette(const uint32_t *argb, uint16_t count, bool background = false);

    /* The colour (0xRRGGBB) an alpha-only source (A8, A4) takes, its pixels
     * giving the alpha: for the foreground layer, or (background true)
     * blend()'s bg. Kept until set again. */
    bool setLayerColor(uint32_t rgb, bool background = false);

    /* Bits a pixel of `format`. */
    static uint8_t bitsOf(CH32RVGphaFormat format);

private:
    friend struct CH32RVGphaIrq;
    bool run(uint32_t mode, uint16_t w, uint16_t h, bool async);
    bool setFill(const Surface &to, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint32_t argb);
    bool setCopy(const Surface &from, uint16_t fx, uint16_t fy, const Surface &to, uint16_t tx, uint16_t ty,
                 uint16_t w);
    bool setBlend(const Surface &fg, uint16_t fx, uint16_t fy, const Surface &bg, uint16_t bx, uint16_t by,
                  const Surface &to, uint16_t tx, uint16_t ty, uint16_t w, uint8_t alpha);
    bool idle() const;
    void service();

    Callback _cb;
    volatile bool _running = false;
    volatile bool _failed = false;
    bool _paused = false;
    bool _attached = false;
};
