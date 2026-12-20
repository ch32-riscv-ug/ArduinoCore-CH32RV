/* CH32RVGpha: the GPHA's three modes (CH32H417RM 44.2.11; CTLR.MODE 001
 * memory to memory with pixel format conversion, 010 with blending, 011
 * register to memory). A layer is an address, the pixels to skip at the end
 * of each line (pitch - w) and a format; NLR holds the pixels a line and the
 * lines. The hardware checks the configuration and refuses a bad one (CEIF):
 * that is a false here.
 *
 * Measured on CH32H417 (2026-11-19): OCOLR, the fill's colour, is ARGB8888
 * whatever the output format (the STM32 DMA2D's takes the output's); the
 * conversions to RGB565 keep the high bits as the manual's tables say; a
 * blend comes out up to 3 below the exact (a * f + (255 - a) * b) / 255 per
 * channel (white over black, opaque: 0xFD); a colour table takes the CPU's
 * writes (CWRS / CDAT with the enable bit), not the GPHA's own load. */
#include "CH32RVGpha.h"

#include <ch32rv_priority.h>

#include "internal/ch32rv_irq.h"
#include "internal/ch32rv_registers.h"

#if defined(CH32RV_GPHA_BASE)

#define GPHA(o)       CH32RV_REG32(CH32RV_GPHA_BASE + (o))
#define GPHA_CTLR     GPHA(0x00u)
#define GPHA_ISR      GPHA(0x04u)
#define GPHA_IFCR     GPHA(0x08u)
#define GPHA_FGMAR    GPHA(0x0Cu)
#define GPHA_FGOR     GPHA(0x10u)
#define GPHA_BGMAR    GPHA(0x14u)
#define GPHA_BGOR     GPHA(0x18u)
#define GPHA_FGPFCCR  GPHA(0x1Cu)
#define GPHA_BGPFCCR  GPHA(0x24u)
#define GPHA_OPFCCR   GPHA(0x34u)
#define GPHA_OCOLR    GPHA(0x38u)
#define GPHA_OMAR     GPHA(0x3Cu)
#define GPHA_OOR      GPHA(0x40u)
#define GPHA_NLR      GPHA(0x44u)
#define GPHA_FGCOLR   GPHA(0x20u)
#define GPHA_BGCOLR   GPHA(0x28u)
#define GPHA_FGCWRS   GPHA(0x50u)
#define GPHA_FGCDAT   GPHA(0x54u)
#define GPHA_BGCWRS   GPHA(0x58u)
#define GPHA_BGCDAT   GPHA(0x5Cu)
#define CWRS_CLUT_EN  (1u << 8)

#define CTLR_START    (1u << 0)
#define CTLR_SUSP     (1u << 1)
#define CTLR_ABORT    (1u << 2)
#define CTLR_TCIE     (1u << 9)
#define CTLR_CEIE     (1u << 13)
#define MODE(m)       ((uint32_t)(m) << 16)
#define ISR_TCIF      (1u << 1)
#define ISR_CEIF      (1u << 5)
#define PFCCR_AM_MUL  (2u << 16)               /* alpha: the pixel's times ALPHA / 255 */
#define PFCCR_ALPHA(a) ((uint32_t)(a) << 24)

namespace {

uint8_t *at(const CH32RVGpha::Surface &s, uint16_t x, uint16_t y)
{
    const uint32_t bits = CH32RVGpha::bitsOf(s.format);
    return static_cast<uint8_t *>(s.pixels) + ((uint32_t)y * s.pitch + x) * bits / 8u;
}

bool fits(const CH32RVGpha::Surface &s, uint16_t x, uint16_t w)
{
    return s.pixels && w && (uint32_t)x + w <= s.pitch;
}

bool output(CH32RVGphaFormat f)
{
    return f <= CH32RVGphaFormat::Argb4444;
}

}  // namespace

uint8_t CH32RVGpha::bitsOf(CH32RVGphaFormat format)
{
    switch (format) {
    case CH32RVGphaFormat::Argb8888:
        return 32;
    case CH32RVGphaFormat::Rgb888:
        return 24;
    case CH32RVGphaFormat::Rgb565:
    case CH32RVGphaFormat::Argb1555:
    case CH32RVGphaFormat::Argb4444:
    case CH32RVGphaFormat::Al88:
        return 16;
    case CH32RVGphaFormat::L8:
    case CH32RVGphaFormat::Al44:
    case CH32RVGphaFormat::A8:
        return 8;
    default:
        return 4;
    }
}

struct CH32RVGphaIrq {
    static void run(void *self) { static_cast<CH32RVGpha *>(self)->service(); }
};

CH32RVGpha::~CH32RVGpha()
{
    abort();
    if (_attached) {
        ch32rv_irq_detach(CH32RV_IRQN_GPHA);
    }
}

bool CH32RVGpha::idle() const
{
    if (_running) {
        log_e("CH32RVGpha: a job is still running (busy())");
        return false;
    }
    return true;
}

/* The end of a job started by run(.., true): from the interrupt, or from wait(). */
void CH32RVGpha::service()
{
    if (!_running) {
        return;
    }
    const uint32_t isr = GPHA_ISR;
    const bool failed = isr & ISR_CEIF;
    if (!failed && !(isr & ISR_TCIF) && (GPHA_CTLR & CTLR_START)) {
        return;
    }
    GPHA_IFCR = ISR_TCIF | ISR_CEIF;
    GPHA_CTLR &= ~(CTLR_TCIE | CTLR_CEIE);
    __asm__ volatile("fence rw, rw" ::: "memory");
    _failed = failed;
    _running = false;
    _paused = false;
    if (_cb) {
        _cb();
    }
}

bool CH32RVGpha::run(uint32_t mode, uint16_t w, uint16_t h, bool async)
{
    GPHA_NLR = (uint32_t)w << 16 | h;
    GPHA_IFCR = 0x3Eu;
    if (async) {
        if (!ch32rv_irq_attach(CH32RV_IRQN_GPHA, CH32RVGphaIrq::run, this)) {
            log_e("CH32RVGpha: the GPHA's interrupt has a handler of its own linked");
            return false;
        }
        _attached = true;
        _failed = false;
        _paused = false;
        _running = true;
        __asm__ volatile("fence rw, rw" ::: "memory");     /* what goes in written before the GPHA reads it */
        GPHA_CTLR = MODE(mode) | CTLR_TCIE | CTLR_CEIE | CTLR_START;
        return true;
    }
    GPHA_CTLR = MODE(mode) | CTLR_START;
    for (uint32_t t = 0; t < 50000000u; t++) {
        const uint32_t isr = GPHA_ISR;
        if (isr & ISR_CEIF) {
            GPHA_IFCR = ISR_CEIF;
            log_e("CH32RVGpha: a configuration error (format or size the GPHA does not take)");
            return false;
        }
        if ((isr & ISR_TCIF) || !(GPHA_CTLR & CTLR_START)) {
            GPHA_IFCR = ISR_TCIF;
            __asm__ volatile("fence rw, rw" ::: "memory");
            return true;
        }
    }
    GPHA_CTLR = MODE(mode) | CTLR_ABORT;
    log_e("CH32RVGpha: the transfer did not finish (aborted)");
    return false;
}

bool CH32RVGpha::wait()
{
    while (_running) {
        if (_paused) {
            return false;
        }
        /* With interrupts masked the GPHA's interrupt never runs: end the job from here. */
        const uint32_t irq = ch32rv_irq_save();
        service();
        ch32rv_irq_restore(irq);
    }
    if (_failed) {
        log_e("CH32RVGpha: a configuration error (format or size the GPHA does not take)");
    }
    return !_failed;
}

void CH32RVGpha::onDone(Callback cb)
{
    const uint32_t irq = ch32rv_irq_save();
    _cb = cb;
    ch32rv_irq_restore(irq);
}

bool CH32RVGpha::pause()
{
    const uint32_t irq = ch32rv_irq_save();
    const bool ok = _running && !_paused;
    if (ok) {
        GPHA_CTLR |= CTLR_SUSP;
        _paused = true;
    }
    ch32rv_irq_restore(irq);
    return ok;
}

bool CH32RVGpha::resume()
{
    const uint32_t irq = ch32rv_irq_save();
    const bool ok = _running && _paused;
    if (ok) {
        GPHA_CTLR &= ~CTLR_SUSP;
        _paused = false;
    }
    ch32rv_irq_restore(irq);
    return ok;
}

void CH32RVGpha::abort()
{
    const uint32_t irq = ch32rv_irq_save();
    if (_running) {
        GPHA_CTLR = (GPHA_CTLR & ~(CTLR_TCIE | CTLR_CEIE | CTLR_SUSP)) | CTLR_ABORT;
        for (uint32_t t = 0; t < 1000000u && (GPHA_CTLR & CTLR_START); t++) {
        }
        GPHA_IFCR = 0x3Eu;
        _running = false;
        _paused = false;
    }
    ch32rv_irq_restore(irq);
}

bool CH32RVGpha::setPalette(const uint32_t *argb, uint16_t count, bool background)
{
    if (!argb || count < 1u || count > 256u) {
        log_e("CH32RVGpha: the palette is 1..256 colours");
        return false;
    }
    ch32rv_clock_enable(GPHA);
    /* Written by the CPU, an entry at a time with the table's enable bit set:
     * the GPHA's own load (CMAR, CS, START) left the table as it was on
     * CH32H417 (read back unchanged, an L8 copy wrong; 2026-11-19), the
     * CPU's writes took. The enable stays set. */
    volatile uint32_t &index = background ? GPHA_BGCWRS : GPHA_FGCWRS;
    volatile uint32_t &data = background ? GPHA_BGCDAT : GPHA_FGCDAT;
    for (uint16_t i = 0; i < count; i++) {
        index = CWRS_CLUT_EN | i;
        data = argb[i];
    }
    return true;
}

bool CH32RVGpha::setLayerColor(uint32_t rgb, bool background)
{
    ch32rv_clock_enable(GPHA);
    (background ? GPHA_BGCOLR : GPHA_FGCOLR) = rgb & 0xFFFFFFu;
    return true;
}

bool CH32RVGpha::setFill(const Surface &to, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint32_t argb)
{
    if (!idle()) {
        return false;
    }
    if (!fits(to, x, w) || !h || !output(to.format)) {
        log_e("CH32RVGpha: fill() outside the surface, no height, or a format the GPHA cannot write");
        return false;
    }
    ch32rv_clock_enable(GPHA);
    GPHA_OPFCCR = (uint32_t)to.format;
    GPHA_OCOLR = argb;                         /* ARGB8888 whatever the output's format (measured: RGB565 too) */
    GPHA_OMAR = (uint32_t)(uintptr_t)at(to, x, y);
    GPHA_OOR = to.pitch - w;
    return true;
}

bool CH32RVGpha::setCopy(const Surface &from, uint16_t fx, uint16_t fy, const Surface &to, uint16_t tx, uint16_t ty,
                         uint16_t w)
{
    if (!idle()) {
        return false;
    }
    if (!fits(from, fx, w) || !fits(to, tx, w) || !output(to.format)) {
        log_e("CH32RVGpha: copy() outside a surface, no height, or a format the GPHA cannot write");
        return false;
    }
    ch32rv_clock_enable(GPHA);
    GPHA_FGMAR = (uint32_t)(uintptr_t)at(from, fx, fy);
    GPHA_FGOR = from.pitch - w;
    GPHA_FGPFCCR = (uint32_t)from.format;
    GPHA_OPFCCR = (uint32_t)to.format;
    GPHA_OMAR = (uint32_t)(uintptr_t)at(to, tx, ty);
    GPHA_OOR = to.pitch - w;
    return true;
}

bool CH32RVGpha::setBlend(const Surface &fg, uint16_t fx, uint16_t fy, const Surface &bg, uint16_t bx, uint16_t by,
                          const Surface &to, uint16_t tx, uint16_t ty, uint16_t w, uint8_t alpha)
{
    if (!idle()) {
        return false;
    }
    if (!fits(fg, fx, w) || !fits(bg, bx, w) || !fits(to, tx, w) || !output(to.format)) {
        log_e("CH32RVGpha: blend() outside a surface, no height, or a format the GPHA cannot write");
        return false;
    }
    ch32rv_clock_enable(GPHA);
    GPHA_FGMAR = (uint32_t)(uintptr_t)at(fg, fx, fy);
    GPHA_FGOR = fg.pitch - w;
    GPHA_FGPFCCR = (uint32_t)fg.format | PFCCR_AM_MUL | PFCCR_ALPHA(alpha);
    GPHA_BGMAR = (uint32_t)(uintptr_t)at(bg, bx, by);
    GPHA_BGOR = bg.pitch - w;
    GPHA_BGPFCCR = (uint32_t)bg.format;
    GPHA_OPFCCR = (uint32_t)to.format;
    GPHA_OMAR = (uint32_t)(uintptr_t)at(to, tx, ty);
    GPHA_OOR = to.pitch - w;
    return true;
}

bool CH32RVGpha::fill(const Surface &to, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint32_t argb)
{
    return setFill(to, x, y, w, h, argb) && run(3, w, h, false);
}

bool CH32RVGpha::fillAsync(const Surface &to, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint32_t argb)
{
    return setFill(to, x, y, w, h, argb) && run(3, w, h, true);
}

bool CH32RVGpha::copy(const Surface &from, uint16_t fx, uint16_t fy, const Surface &to, uint16_t tx, uint16_t ty,
                      uint16_t w, uint16_t h)
{
    return h && setCopy(from, fx, fy, to, tx, ty, w) && run(1, w, h, false);
}

bool CH32RVGpha::copyAsync(const Surface &from, uint16_t fx, uint16_t fy, const Surface &to, uint16_t tx,
                           uint16_t ty, uint16_t w, uint16_t h)
{
    return h && setCopy(from, fx, fy, to, tx, ty, w) && run(1, w, h, true);
}

bool CH32RVGpha::blend(const Surface &fg, uint16_t fx, uint16_t fy, const Surface &bg, uint16_t bx, uint16_t by,
                       const Surface &to, uint16_t tx, uint16_t ty, uint16_t w, uint16_t h, uint8_t alpha)
{
    return h && setBlend(fg, fx, fy, bg, bx, by, to, tx, ty, w, alpha) && run(2, w, h, false);
}

bool CH32RVGpha::blendAsync(const Surface &fg, uint16_t fx, uint16_t fy, const Surface &bg, uint16_t bx,
                            uint16_t by, const Surface &to, uint16_t tx, uint16_t ty, uint16_t w, uint16_t h,
                            uint8_t alpha)
{
    return h && setBlend(fg, fx, fy, bg, bx, by, to, tx, ty, w, alpha) && run(2, w, h, true);
}

#else

uint8_t CH32RVGpha::bitsOf(CH32RVGphaFormat) { return 0; }
CH32RVGpha::~CH32RVGpha() {}
bool CH32RVGpha::fill(const Surface &, uint16_t, uint16_t, uint16_t, uint16_t, uint32_t) { return false; }
bool CH32RVGpha::fillAsync(const Surface &, uint16_t, uint16_t, uint16_t, uint16_t, uint32_t) { return false; }
bool CH32RVGpha::copyAsync(const Surface &, uint16_t, uint16_t, const Surface &, uint16_t, uint16_t, uint16_t,
                           uint16_t)
{
    return false;
}
bool CH32RVGpha::blendAsync(const Surface &, uint16_t, uint16_t, const Surface &, uint16_t, uint16_t,
                            const Surface &, uint16_t, uint16_t, uint16_t, uint16_t, uint8_t)
{
    return false;
}
bool CH32RVGpha::wait() { return false; }
void CH32RVGpha::onDone(Callback) {}
bool CH32RVGpha::pause() { return false; }
bool CH32RVGpha::resume() { return false; }
void CH32RVGpha::abort() {}
bool CH32RVGpha::setPalette(const uint32_t *, uint16_t, bool) { return false; }
bool CH32RVGpha::setLayerColor(uint32_t, bool) { return false; }
bool CH32RVGpha::copy(const Surface &, uint16_t, uint16_t, const Surface &, uint16_t, uint16_t, uint16_t, uint16_t)
{
    return false;
}
bool CH32RVGpha::blend(const Surface &, uint16_t, uint16_t, const Surface &, uint16_t, uint16_t, const Surface &,
                       uint16_t, uint16_t, uint16_t, uint16_t, uint8_t)
{
    return false;
}

#endif
