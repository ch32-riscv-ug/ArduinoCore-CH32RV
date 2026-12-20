#include "CH32RVDma.h"

#include <ch32rv_priority.h>

#include "internal/ch32rv_dma.h"
#include "internal/ch32rv_irq.h"

#if !defined(CH32RV_DMA_CHANNELS)
#error "CH32RVDma: this series has no DMA channel table (CH32RV_DMA_CHANNELS in its variant)"
#endif

struct CH32RVDmaIrq {
    static void run(void *self) { static_cast<CH32RVDma *>(self)->service(); }
};

namespace {

struct Channel {
    ch32rv_dma_line_t line;
    uint16_t irqn;
};

#define CH32RV_DMA_ENTRY(d, c, irq, regs, flags, shift) {CH32RV_DMA_LINE(d, c, regs, flags, shift, 0), (uint16_t)(irq)},
const Channel channels[] = {CH32RV_DMA_CHANNELS(CH32RV_DMA_ENTRY)};
#undef CH32RV_DMA_ENTRY
constexpr int channelCount = (int)(sizeof channels / sizeof channels[0]);

constexpr uint32_t CFGR_PINC = 1u << 6;
constexpr uint32_t CFGR_PSIZE_16 = 1u << 8;
constexpr uint32_t CFGR_MSIZE_16 = 1u << 10;
constexpr uint32_t CFGR_MEM2MEM = 1u << 14;
constexpr size_t PART = 65535u;     /* CNTR's 16 bits */

void onInterrupt(void *self)
{
    CH32RVDmaIrq::run(self);
}

}  // namespace

bool CH32RVDma::begin()
{
    if (isAttached()) {
        return true;
    }
    for (int i = channelCount - 1; i >= 0; i--) {
        const Channel &c = channels[i];
        if (!ch32rv_dma_claim(c.line.dma, c.line.channel)) {
            continue;
        }
        if (!ch32rv_irq_attach(c.irqn, onInterrupt, this)) {
            ch32rv_dma_release(c.line.dma, c.line.channel);
            continue;               /* a handler of its own is linked: another user's channel */
        }
        ch32rv_dma_open(&c.line);
        _index = (int8_t)i;
        return true;
    }
    log_e("CH32RVDma: every DMA channel is in use");
    return false;
}

bool CH32RVDma::beginRequest(const ch32rv_dma_line_t &line)
{
    end();
    for (int i = 0; i < channelCount; i++) {
        const Channel &c = channels[i];
        if (c.line.dma != line.dma || c.line.channel != line.channel) {
            continue;
        }
        if (!ch32rv_dma_claim(c.line.dma, c.line.channel)) {
            break;
        }
        if (!ch32rv_irq_attach(c.irqn, onInterrupt, this)) {
            ch32rv_dma_release(c.line.dma, c.line.channel);
            break;
        }
        ch32rv_dma_open(&line);         /* the line's own: on H41x it gives the channel the request */
        _index = (int8_t)i;
        _requested = true;
        return true;
    }
    log_e("CH32RVDma: DMA%u channel %u is in use", line.dma, line.channel);
    return false;
}

const ch32rv_dma_line_t *CH32RVDma::line() const
{
    return &channels[_index].line;
}

static bool peripheral(uint32_t a)
{
    return a >= 0x40000000u && a < 0x60000000u;
}

bool CH32RVDma::request(volatile void *dst, const volatile void *src, uint16_t count, uint8_t width, bool circular)
{
    const uint32_t d = (uint32_t)(uintptr_t)dst, s = (uint32_t)(uintptr_t)src;
    if (!isAttached() || !_requested || busy() || count == 0u || (width != 1u && width != 2u && width != 4u) ||
        peripheral(d) == peripheral(s)) {
        log_e("CH32RVDma: startCircular() / startOnce() need beginRequest(), an idle channel, 1..65535 units of "
              "1, 2 or 4 bytes, and one peripheral address");
        return false;
    }
    const ch32rv_dma_line_t *l = line();
    const bool out = peripheral(d);     /* memory to the peripheral */
    const uint32_t size = width == 4u ? CH32RV_DMA_CFGR_PSIZE_32 | CH32RV_DMA_CFGR_MSIZE_32
                        : width == 2u ? CFGR_PSIZE_16 | CFGR_MSIZE_16 : 0u;
    CH32RV_DMA_CFGR(l) = 0;
    CH32RV_DMA_INTFCR(l) = 0xFu << l->shift;
    CH32RV_DMA_PADDR(l) = out ? d : s;
    CH32RV_DMA_MADDR(l) = out ? s : d;
    CH32RV_DMA_CNTR(l) = count;
    _halves = 0;
    _circular = circular;
    _left = 0;
    _running = true;
    __asm__ volatile ("fence rw, rw" ::: "memory");      /* what goes out written before the channel reads it */
    CH32RV_DMA_CFGR(l) = (out ? CH32RV_DMA_CFGR_DIR : 0u) | CH32RV_DMA_CFGR_MINC | size | CH32RV_DMA_CFGR_PL(2) |
                         (circular ? CH32RV_DMA_CFGR_CIRC : 0u) | CH32RV_DMA_CFGR_HTIE | CH32RV_DMA_CFGR_TCIE |
                         CH32RV_DMA_CFGR_EN;
    return true;
}

bool CH32RVDma::startCircular(volatile void *dst, const volatile void *src, uint16_t count, uint8_t width)
{
    return request(dst, src, count, width, true);
}

bool CH32RVDma::startOnce(volatile void *dst, const volatile void *src, uint16_t count, uint8_t width)
{
    return request(dst, src, count, width, false);
}

void CH32RVDma::onHalf(Callback cb)
{
    const uint32_t irq = ch32rv_irq_save();
    _half = cb;
    ch32rv_irq_restore(irq);
}

void CH32RVDma::end()
{
    if (!isAttached()) {
        return;
    }
    abort();
    const Channel &c = channels[_index];
    ch32rv_irq_detach(c.irqn);
    ch32rv_dma_close(&c.line);
    ch32rv_dma_release(c.line.dma, c.line.channel);
    _index = -1;
    _requested = false;
}

uint8_t CH32RVDma::dma() const
{
    return isAttached() ? channels[_index].line.dma : 0u;
}

uint8_t CH32RVDma::channel() const
{
    return isAttached() ? channels[_index].line.channel : 0u;
}

void CH32RVDma::onDone(Callback cb)
{
    const uint32_t irq = ch32rv_irq_save();
    _cb = cb;
    ch32rv_irq_restore(irq);
}

bool CH32RVDma::start(void *dst, const void *src, size_t bytes, bool fill, uint8_t value)
{
    if (!isAttached() || bytes == 0u || _requested) {
        log_e("CH32RVDma: %s", !isAttached() ? "a transfer before begin()" : _requested ? "copy / fill on a "
              "beginRequest() channel" : "a transfer of 0 bytes");
        return false;
    }
    if (busy()) {
        log_d("CH32RVDma: the channel is still busy");
        return false;
    }
    _pattern = 0x01010101u * value;
    const uint32_t d = (uint32_t)(uintptr_t)dst, s = (uint32_t)(uintptr_t)src;
    const uint32_t mix = d | (fill ? 0u : s) | (uint32_t)bytes;
    _unit = (mix & 3u) == 0u ? 4u : (mix & 1u) == 0u ? 2u : 1u;
    _dst = d;
    _src = s;
    _fill = fill;
    _left = bytes / _unit;
    next();
    return true;
}

/* The next part onto the channel (from the thread at the start, then from the interrupt). */
void CH32RVDma::next()
{
    const ch32rv_dma_line_t *l = &channels[_index].line;
    const size_t units = _left > PART ? PART : _left;
    _left = _left - units;
    const uint32_t size = _unit == 4u ? CH32RV_DMA_CFGR_PSIZE_32 | CH32RV_DMA_CFGR_MSIZE_32
                        : _unit == 2u ? CFGR_PSIZE_16 | CFGR_MSIZE_16 : 0u;
    CH32RV_DMA_CFGR(l) = 0;
    CH32RV_DMA_INTFCR(l) = 0xFu << l->shift;
    /* The read side is the "peripheral" one (DIR 0: peripheral to memory); a fill reads one word, not moving. */
    CH32RV_DMA_PADDR(l) = _fill ? (uint32_t)(uintptr_t)&_pattern : _src;
    CH32RV_DMA_MADDR(l) = _dst;
    CH32RV_DMA_CNTR(l) = (uint32_t)units;
    _dst += (uint32_t)units * _unit;
    if (!_fill) {
        _src += (uint32_t)units * _unit;
    }
    _running = true;
    __asm__ volatile ("fence rw, rw" ::: "memory");      /* the source written before the channel reads it */
    CH32RV_DMA_CFGR(l) = CFGR_MEM2MEM | CH32RV_DMA_CFGR_MINC | (_fill ? 0u : CFGR_PINC) | size |
                         CH32RV_DMA_CFGR_PL(1) | CH32RV_DMA_CFGR_TCIE | CH32RV_DMA_CFGR_EN;
}

void CH32RVDma::service()
{
    if (!isAttached()) {
        return;
    }
    const ch32rv_dma_line_t *l = &channels[_index].line;
    if (_requested) {
        /* a request transfer: a half, or the end (round again, or done) */
        const uint32_t f = (CH32RV_DMA_INTFR(l) >> l->shift) & (CH32RV_DMA_HTIF | CH32RV_DMA_TCIF);
        if (!_running || !f) {
            return;
        }
        CH32RV_DMA_INTFCR(l) = f << l->shift;
        if (f & CH32RV_DMA_HTIF) {
            _halves = _halves + 1u;
            if (_half) {
                _half();
            }
        }
        if (f & CH32RV_DMA_TCIF) {
            _halves = _halves + 1u;
            if (!_circular) {
                CH32RV_DMA_CFGR(l) = 0;
                _running = false;
            }
            __asm__ volatile ("fence rw, rw" ::: "memory");
            if (_cb) {
                _cb();
            }
        }
        return;
    }
    if (!_running || !((CH32RV_DMA_INTFR(l) >> l->shift) & CH32RV_DMA_TCIF)) {
        return;
    }
    CH32RV_DMA_CFGR(l) = 0;
    CH32RV_DMA_INTFCR(l) = 0xFu << l->shift;
    if (_left != 0u) {
        next();
        return;
    }
    _running = false;
    __asm__ volatile ("fence rw, rw" ::: "memory");      /* the copy seen before the job is reported done */
    if (_cb) {
        _cb();
    }
}

void CH32RVDma::wait()
{
    while (busy() && !(_requested && _circular)) {     /* a circular one never ends */
        /* With interrupts masked the channel's interrupt never runs: drive the job from here. */
        const uint32_t irq = ch32rv_irq_save();
        service();
        ch32rv_irq_restore(irq);
    }
}

void CH32RVDma::abort()
{
    if (!isAttached()) {
        return;
    }
    const uint32_t irq = ch32rv_irq_save();
    const ch32rv_dma_line_t *l = &channels[_index].line;
    CH32RV_DMA_CFGR(l) = 0;
    CH32RV_DMA_INTFCR(l) = 0xFu << l->shift;
    _left = 0;
    _running = false;
    ch32rv_irq_restore(irq);
}

bool CH32RVDma::copyAsync(void *dst, const void *src, size_t bytes)
{
    return start(dst, src, bytes, false, 0u);
}

bool CH32RVDma::fillAsync(void *dst, uint8_t value, size_t bytes)
{
    return start(dst, nullptr, bytes, true, value);
}

/* The waiting forms: onDone()'s callback is for the background jobs, so it is held back meanwhile. */
bool CH32RVDma::copy(void *dst, const void *src, size_t bytes)
{
    return run(dst, src, bytes, false, 0u);
}

bool CH32RVDma::fill(void *dst, uint8_t value, size_t bytes)
{
    return run(dst, nullptr, bytes, true, value);
}

bool CH32RVDma::run(void *dst, const void *src, size_t bytes, bool fill, uint8_t value)
{
    if (busy()) {
        return false;
    }
    const Callback cb = _cb;
    _cb = nullptr;
    const bool ok = start(dst, src, bytes, fill, value);
    wait();
    _cb = cb;
    return ok;
}
