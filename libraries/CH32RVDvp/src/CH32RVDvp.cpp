/* CH32RVDvp (CH32RVDvp.h). The DVP's DMA has two addresses, BUF0 and BUF1,
 * and writes the rows of a frame into them in turn, starting from BUF0 at
 * each frame (CH32H417RM 29.3.1): so each row-done interrupt moves the
 * address the finished row used on by two rows, as the EVT's DVP examples
 * do. Snapshot mode: one frame, then the DVP turns itself off.
 *
 * Registers (CH32H417RM 29.4, the V30x / V4x7 DVP the same): CR0 0x00 (EN,
 * V_POLAR, H_POLAR, P_POLAR, data width 5:4), CR1 0x01 (DMA_EN, ALL_CLR,
 * RCV_CLR, CM snapshot), IER 0x02, ROW_NUM 0x04, COL_NUM 0x06, BUF0 0x08,
 * BUF1 0x0C, IFR 0x10 (write 1 to clear), ROW_CNT 0x14. */
#include "CH32RVDvp.h"

#include <ch32rv_priority.h>

#include "internal/ch32rv_gpio.h"
#include "internal/ch32rv_registers.h"

#if defined(CH32RV_DVP_BASE) && defined(CH32RV_DVP_PADS) && defined(CH32RV_IRQN_DVP)
#define DVP_READY 1

#define DVP8(o)   CH32RV_REG8(CH32RV_DVP_BASE + (o))
#define DVP16(o)  CH32RV_REG16(CH32RV_DVP_BASE + (o))
#define DVP32(o)  CH32RV_REG32(CH32RV_DVP_BASE + (o))
#define DVP_CR0     DVP8(0x00u)
#define DVP_CR1     DVP8(0x01u)
#define DVP_IER     DVP8(0x02u)
#define DVP_ROW_NUM DVP16(0x04u)
#define DVP_COL_NUM DVP16(0x06u)
#define DVP_BUF0    DVP32(0x08u)
#define DVP_BUF1    DVP32(0x0Cu)
#define DVP_IFR     DVP8(0x10u)
#define DVP_ROW_CNT DVP16(0x14u)

#ifndef CH32RV_DVP_REMAP_MASK
#define CH32RV_DVP_REMAP_MASK 0u
#endif
#ifndef CH32RV_DVP_REMAP2_MASK
#define CH32RV_DVP_REMAP2_MASK 0u
#endif

namespace {
constexpr uint8_t CR0_EN = 1u << 0;
constexpr uint8_t CR1_DMA = 1u << 0, CR1_ALL_CLR = 1u << 1, CR1_RCV_CLR = 1u << 2, CR1_CM = 1u << 4;
constexpr uint8_t IF_ROW = 1u << 1, IF_FRM = 1u << 2, IF_OV = 1u << 3, IF_ALL = 0x1Fu;

struct Pad {
    uint8_t role;   /* 0-11 D0-D11, 12 PCLK, 13 HSYNC, 14 VSYNC */
    uint8_t pad;
    uint32_t value, value2;   /* per-pin: the function number; AFIO: the route's PCFR1 / PCFR2 bits */
};
const Pad pads[] = CH32RV_DVP_PADS;

/* The n-th route: its PCFR1 / PCFR2 values (each distinct pair in the table).
 * With a function number per pad there is one, any pad's (v1 ~0). */
bool routeAt(uint8_t n, uint32_t &v1, uint32_t &v2)
{
#if CH32RV_GPIO_PER_PIN_AF
    v1 = 0xFFFFFFFFu;
    v2 = 0;
    return n == 0u;
#else
    uint8_t seen = 0;
    for (size_t i = 0; i < sizeof pads / sizeof pads[0]; i++) {
        bool earlier = false;
        for (size_t j = 0; j < i; j++) {
            earlier = earlier || (pads[j].value == pads[i].value && pads[j].value2 == pads[i].value2);
        }
        if (!earlier && seen++ == n) {
            v1 = pads[i].value;
            v2 = pads[i].value2;
            return true;
        }
    }
    return false;
#endif
}
}  // namespace

struct CH32RVDvpIrq {
    static void run(void *arg) { static_cast<CH32RVDvp *>(arg)->isr(); }
};

void CH32RVDvp::isr()
{
    const uint8_t f = DVP_IFR;
    DVP_IFR = f;
    if (f & IF_ROW) {
        /* the finished row used BUF0 (even) or BUF1 (odd): that address now for the row two on */
        const uint16_t r = _rowDone;
        _rowDone = (uint16_t)(r + 1u);
        const uint32_t next = (uint32_t)(r + 2u);
        if (next < _height) {
            const uint32_t at = (uint32_t)(uintptr_t)_buf + next * _stride;
            if (r & 1u) {
                DVP_BUF1 = at;
            } else {
                DVP_BUF0 = at;
            }
        }
    }
    if (f & IF_OV) {
        _ok = false;
    }
    if (f & IF_FRM) {
        /* the rows' own interrupts, not ROW_CNT: V407 updates that when VSYNC
         * ends, after FRM_DONE (it read 0 here) */
        _rows = _rowDone;
        DVP_IER = 0;
        DVP_CR1 = 0;
        __asm__ volatile("fence rw, rw" ::: "memory");
        const bool ok = _ok && _rows == _height;
        _ok = ok;
        _busy = false;
        if (_onFrame) {
            _onFrame(ok);
        }
    }
}
#endif

bool CH32RVDvp::pad(pin_size_t pin, uint8_t role, uint32_t &v1, uint32_t &v2, bool apply)
{
#if defined(DVP_READY)
    for (const Pad &p : pads) {
        if (p.role != role || p.pad != (uint8_t)pin) {
            continue;
        }
#if !CH32RV_GPIO_PER_PIN_AF
        if (v1 != 0xFFFFFFFFu && (p.value != v1 || p.value2 != v2)) {
            continue;                   /* another route than the pads before it */
        }
#endif
        v1 = p.value;
        v2 = p.value2;
        if (apply) {
            pinMode(pin, INPUT);
#if CH32RV_GPIO_PER_PIN_AF
            ch32rv_pin_set_af(p.pad, p.value);
#endif
        }
        return true;
    }
#else
    (void)pin;
    (void)role;
    (void)v1;
    (void)v2;
    (void)apply;
#endif
    return false;
}

bool CH32RVDvp::setPins(pin_size_t pclk, pin_size_t hsync, pin_size_t vsync, const pin_size_t *data, uint8_t count)
{
    if (_begun || (count != 8u && count != 10u && count != 12u)) {
        return false;
    }
    int16_t pins[15];
    for (uint8_t i = 0; i < 15u; i++) {
        pins[i] = -1;
    }
    for (uint8_t i = 0; i < count; i++) {
        pins[i] = (int16_t)data[i];
    }
    pins[12] = (int16_t)pclk;          /* the table's roles: 12 PCLK, 13 HSYNC, 14 VSYNC */
    pins[13] = (int16_t)hsync;
    pins[14] = (int16_t)vsync;
#if defined(DVP_READY)
    uint32_t v1, v2;
    for (uint8_t n = 0; routeAt(n, v1, v2); n++) {
        if (fits(pins, v1, v2)) {
            for (uint8_t i = 0; i < 15u; i++) {
                _pins[i] = pins[i];
            }
            _route1 = v1;
            _route2 = v2;
            _chosen = true;
            return true;
        }
    }
#endif
    return false;
}

bool CH32RVDvp::fits(const int16_t *pins, uint32_t v1, uint32_t v2)
{
    for (uint8_t role = 0; role < 15u; role++) {
        if (pins[role] < 0) {
            continue;
        }
        uint32_t a = v1, b = v2;
        if (!pad((pin_size_t)pins[role], role, a, b, false)) {
            return false;               /* not that signal's pad (on this route) */
        }
        for (uint8_t k = 0; k < role; k++) {
            if (pins[k] == pins[role]) {
                return false;           /* one pad for two signals */
            }
        }
    }
    return true;
}

void CH32RVDvp::setPolarity(bool hsyncHigh, bool vsyncHigh, bool pclkRising)
{
    _cr0Polar = (uint8_t)((vsyncHigh ? 1u << 1 : 0u) | (hsyncHigh ? 0u : 1u << 2) | (pclkRising ? 0u : 1u << 3));
}

bool CH32RVDvp::begin(uint16_t width, uint16_t height, uint8_t bits)
{
#if defined(DVP_READY)
    if (!width || !height || (bits != 8u && bits != 10u && bits != 12u)) {
        return false;
    }
    end();
    const uint8_t lines = bits;
    if (!_chosen) {
        /* on the first route that has them all, each signal's first pad that
         * no signal before it took (H41x's PB13 is D2's and HSYNC's) */
        bool found = false;
        uint32_t v1, v2;
        for (uint8_t n = 0; !found && routeAt(n, v1, v2); n++) {
            found = true;
            for (uint8_t role = 0; role < 15u; role++) {
                _pins[role] = -1;
                if (!found || (role < 12u && role >= lines)) {
                    continue;
                }
                for (const Pad &p : pads) {
                    bool taken = false;
                    for (uint8_t k = 0; k < role; k++) {
                        taken = taken || _pins[k] == (int16_t)p.pad;
                    }
                    uint32_t a = v1, b = v2;
                    if (p.role == role && !taken && pad(p.pad, role, a, b, false)) {
                        _pins[role] = p.pad;
                        break;
                    }
                }
                found = _pins[role] >= 0;
            }
            _route1 = v1;
            _route2 = v2;
        }
        if (!found) {
            return false;
        }
    }
    for (uint8_t i = 0; i < lines; i++) {
        if (_pins[i] < 0) {
            return false;               /* setPins() named fewer data lines */
        }
    }
    ch32rv_clock_enable(DVP);
    uint32_t v1 = _route1, v2 = _route2;
    for (uint8_t role = 0; role < 15u; role++) {
        if ((role < 12u && role >= lines) || _pins[role] < 0) {
            continue;
        }
        uint32_t a = v1, b = v2;
        pad((pin_size_t)_pins[role], role, a, b, true);
    }
#if !CH32RV_GPIO_PER_PIN_AF
    if (CH32RV_DVP_REMAP_MASK) {
        CH32RV_AFIO_PCFR1 = (CH32RV_AFIO_PCFR1 & ~CH32RV_DVP_REMAP_MASK) | (v1 & CH32RV_DVP_REMAP_MASK);
    }
#ifdef CH32RV_AFIO_PCFR2
    if (CH32RV_DVP_REMAP2_MASK) {
        CH32RV_AFIO_PCFR2 = (CH32RV_AFIO_PCFR2 & ~CH32RV_DVP_REMAP2_MASK) | (v2 & CH32RV_DVP_REMAP2_MASK);
    }
#endif
#endif
    _bits = bits;
    _width = width;
    _height = height;
    const uint32_t bytes = (uint32_t)width * (bits > 8u ? 2u : 1u);
    _stride = (bytes + 31u) & ~31u;
    if (!ch32rv_irq_attach(CH32RV_IRQN_DVP, CH32RVDvpIrq::run, this)) {
        return false;
    }
    _begun = true;
    return true;
#else
    (void)width;
    (void)height;
    (void)bits;
    return false;
#endif
}

void CH32RVDvp::end()
{
#if defined(DVP_READY)
    if (!_begun) {
        return;
    }
    DVP_IER = 0;
    DVP_CR0 = 0;
    DVP_CR1 = CR1_ALL_CLR | CR1_RCV_CLR;
    ch32rv_irq_detach(CH32RV_IRQN_DVP);
    _busy = false;
    _begun = false;
#endif
}

bool CH32RVDvp::captureAsync(uint8_t *buf)
{
#if defined(DVP_READY)
    if (!_begun || _busy || !buf || ((uintptr_t)buf & 31u)) {
        return false;
    }
    _buf = buf;
    _rowDone = 0;
    _rows = 0;
    _ok = true;
    DVP_CR0 = 0;
    DVP_CR1 = CR1_ALL_CLR | CR1_RCV_CLR;
    DVP_CR1 = 0;
    DVP_CR0 = (uint8_t)(_cr0Polar | (_bits == 8u ? 0u : _bits == 10u ? 1u << 4 : 2u << 4));
    DVP_ROW_NUM = _height;
    DVP_COL_NUM = _width;
    DVP_BUF0 = (uint32_t)(uintptr_t)buf;
    DVP_BUF1 = (uint32_t)(uintptr_t)buf + _stride;
    DVP_IFR = IF_ALL;
    _busy = true;
    DVP_IER = IF_ROW | IF_FRM | IF_OV;
    DVP_CR1 = CR1_CM | CR1_DMA;
    DVP_CR0 |= CR0_EN;
    return true;
#else
    (void)buf;
    return false;
#endif
}

bool CH32RVDvp::captureFrame(uint8_t *buf, uint32_t timeoutMs)
{
    if (!captureAsync(buf)) {
        return false;
    }
    const uint32_t t = millis();
    while (_busy) {
        if (millis() - t >= timeoutMs) {
#if defined(DVP_READY)
            DVP_IER = 0;
            DVP_CR0 = 0;
            DVP_CR1 = CR1_ALL_CLR | CR1_RCV_CLR;
#endif
            _busy = false;
            return false;
        }
    }
    return _ok;
}
