/* CH32RVLogicCapture.h. One timer's update request moves the port into RAM
 * through one DMA channel; the timer comes from the core's timer manager.
 * The table lives in internal/ch32rv_logic_dma.h (CH32RVLogicOutput uses the
 * same channel). Which timer and which channel (ch32-device-data index/dma.csv: the fixed
 * request table of each family; on CH32H41x, DMAMUX request 122 = TIM6_UP):
 *
 *   CH32H415-H417               TIM6 -> DMA2 channel 8 through DMAMUX channel 16
 *   CH32V303/V305/V307/V317,
 *   CH32V407/V467               TIM6 -> DMA2 channel 3
 *   CH32V103, V203/V208, V205,
 *   CH32L103/M103, X305/X315    TIM4 -> DMA1 channel 7
 *   CH32V002-V007, M007, V003,
 *   CH32X033/X035               TIM2 -> DMA1 channel 2
 *   CH32M030                    TIM3 -> DMA1 channel 3
 *
 * A basic timer where there is one; elsewhere the general-purpose timer whose
 * request lands on a channel below 9 (the flags of channels 9 and up are in
 * another register on V30x's DMA2 and X3x5's DMA1). Measured on CH32H417
 * only; the other families are built, not yet run. */
#include "CH32RVLogicCapture.h"

#if CH32RV_LOGIC_CAPTURE

#include "internal/ch32rv_dma.h"
#include "internal/ch32rv_registers.h"
#include "internal/ch32rv_sltim.h"
#include "ch32rv_priority.h"

/* By family: internal/ch32rv_logic_dma.h. */
#define LC_TIMER   CH32RV_LOGIC_TIMER
#define LC_DMA     CH32RV_LOGIC_DMA_BASE
#if CH32RV_LOGIC_SLTIM   /* in the class's functions: the channel of the timer begin() took */
#define LC_CH      (_sltim ? CH32RV_LOGIC_SLTIM_CH : CH32RV_LOGIC_DMA_CH)
#define LC_IRQN    (_sltim ? CH32RV_LOGIC_SLTIM_IRQN : CH32RV_LOGIC_DMA_IRQN)
#else
#define LC_CH      CH32RV_LOGIC_DMA_CH
#define LC_IRQN    CH32RV_LOGIC_DMA_IRQN
#endif
#define LC_HANDLER CH32RV_LOGIC_DMA_HANDLER
#if CH32RV_LOGIC_DMAMUX
#define DMAMUX_C12_15 CH32RV_REG32(CH32RV_LOGIC_DMAMUX_REG)
#define MUX_SHIFT     CH32RV_LOGIC_DMAMUX_SHIFT
#define REQ_TIM6_UP   CH32RV_LOGIC_DMAMUX_REQ
#endif

#define DMA_INTFR    CH32RV_REG32(LC_DMA + 0x00u)
#define DMA_INTFCR   CH32RV_REG32(LC_DMA + 0x04u)
#define CH           (LC_DMA + 0x08u + (LC_CH - 1u) * 0x14u)
#define LC_DMA_NUM   CH32RV_LOGIC_DMA_NUM
#define CH_CFGR      CH32RV_REG32(CH + 0x00u)
#define CH_CNTR      CH32RV_REG32(CH + 0x04u)
#define CH_PADDR     CH32RV_REG32(CH + 0x08u)
#define CH_MADDR     CH32RV_REG32(CH + 0x0Cu)
#define CH_SHIFT     ((LC_CH - 1u) * 4u)

#define CH_TCIF (1u << (CH_SHIFT + 1u))
#define CH_HTIF (1u << (CH_SHIFT + 2u))
#define CH_ALL  (0xFu << CH_SHIFT)

#define CFGR_EN       (1u << 0)
#define CFGR_TCIE     (1u << 1)
#define CFGR_HTIE     (1u << 2)
#define CFGR_CIRC     (1u << 5)
#define CFGR_MINC     (1u << 7)
#define CFGR_16BIT    ((1u << 8) | (1u << 10))    /* PSIZE, MSIZE */
#define CFGR_PL_VHIGH (3u << 12)
#define CFGR_MEM2MEM  (1u << 14)

#define TIM_DMAINTENR 0x0Cu
#define TIM_UDE       (1u << 8)

/* The DMA wrote memory the compiler knows nothing about: keep it from
 * reusing what the CPU had there before (CH32RVHsAdc's read() returned a
 * stale marker for exactly this reason). */
#define DMA_DONE() __asm__ volatile("fence rw, rw" ::: "memory")

#if CH32RV_LOGIC_SLTIM
static uint8_t paces = LC_TIMER;          /* what the last begin() took */
#else
static CH32RVLogicCapture *active;
static constexpr uint8_t paces = LC_TIMER;
#endif

struct CH32RVLogicCaptureIrq {
    static void run(void *capture) { static_cast<CH32RVLogicCapture *>(capture)->isr(); }
};

uint8_t CH32RVLogicCapture::timer()
{
    return paces;
}

void CH32RVLogicCapture::quiesce(void *context, uint8_t, uint8_t)
{
    static_cast<CH32RVLogicCapture *>(context)->stop();
}

bool CH32RVLogicCapture::begin(CH32RVLogicPort port, uint32_t sampleRate)
{
    static const uint32_t present[] = {CH32RV_PORT_MASK_A, CH32RV_PORT_MASK_B, CH32RV_PORT_MASK_C,
                                       CH32RV_PORT_MASK_D, CH32RV_PORT_MASK_E, CH32RV_PORT_MASK_F};
    if ((uint8_t)port > (uint8_t)CH32RVLogicPort::F || !present[(uint8_t)port] || sampleRate == 0) {
        log_e("CH32RVLogicCapture: no such port on this part, or a rate of 0");
        return false;
    }
    end();
    setBackend(nullptr);
    if (sampleRate > maxContinuousRate()) {
        sampleRate = maxContinuousRate();
    }
    /* F_CPU / rate ticks a sample, split into PSC x ARR. */
    const uint32_t clock = ch32rv_timer_clock_hz(LC_TIMER);
    uint32_t ticks = (clock + sampleRate / 2u) / sampleRate;
    if (ticks < 8u) {
        ticks = 8u;
    }
#if CH32RV_LOGIC_SLTIM
    /* TIM3 first. Its channel's interrupt and TIM2's are attached, not linked: CH32RVLogicOutput can have the other. */
    _sltim = ch32rv_sltim_take(ticks, CH32RV_LOGIC_SLTIM_CH);
    if (_sltim) {
        if (ch32rv_dma_claim(LC_DMA_NUM, LC_CH)) {
            if (ch32rv_irq_attach(LC_IRQN, CH32RVLogicCaptureIrq::run, this)) {
                _rate = clock / ticks;
                paces = 3;
                return opened(port);
            }
            ch32rv_dma_release(LC_DMA_NUM, LC_CH);
        }
        ch32rv_sltim_give();                    /* its channel is a Serial's: TIM2 */
        _sltim = false;
    }
    paces = LC_TIMER;
#endif
    uint32_t psc = 1;
    while (ticks / psc > 65536u) {
        psc++;
    }
    const uint32_t arr = ticks / psc;
    _rate = clock / (psc * arr);
    const CH32RVTimerRequest request = {LC_TIMER, CH32RV_TIMER_WHOLE, {(uint16_t)(psc - 1u), arr - 1u, 0}};
    _lease = ch32rv_timer_try_acquire(&request, &_owner);
    if (!ch32rv_timer_lease_valid(&_lease) || !ch32rv_timer_apply_base(&_lease)) {
        log_e("CH32RVLogicCapture: its timer is in use");
        return false;
    }
    /* The channel for the capture alone (a Serial's DMA buffer may hold it:
     * internal/ch32rv_dma.h). */
    if (!ch32rv_dma_claim(LC_DMA_NUM, LC_CH)) {
        ch32rv_timer_release(&_lease);
        log_e("CH32RVLogicCapture: its DMA channel is in use");
        return false;
    }
#if CH32RV_LOGIC_SLTIM
    if (!ch32rv_irq_attach(LC_IRQN, CH32RVLogicCaptureIrq::run, this)) {
        ch32rv_dma_release(LC_DMA_NUM, LC_CH);
        ch32rv_timer_release(&_lease);
        log_e("CH32RVLogicCapture: its DMA channel's interrupt is in use");
        return false;
    }
#else
    active = this;
#endif
    return opened(port);
}

/* begin() has its timer and its channel. */
bool CH32RVLogicCapture::opened(CH32RVLogicPort port)
{
    _port = 0x40010808u + 0x400u * (uint32_t)port;     /* GPIOx_INDR, the same on every family */
    CH32RV_REG32(CH32RV_CLKEN_GPIO_ADDR) |= 1u << (CH32RV_CLKEN_GPIO_BIT0 + (uint32_t)port);
#if LC_DMA == 0x40020400u
    ch32rv_clock_enable(DMA2);
#else
    ch32rv_clock_enable(DMA1);
#endif
    _begun = true;
    return true;
}

void CH32RVLogicCapture::end()
{
    stop();
    if (_backend) {
        _backend->end(*this);
    }
    setBackend(nullptr);
    if (ch32rv_timer_lease_valid(&_lease)) {
        ch32rv_timer_release(&_lease);
    }
    if (_begun) {
#if CH32RV_LOGIC_SLTIM
        ch32rv_irq_detach(LC_IRQN);
#endif
        ch32rv_dma_release(LC_DMA_NUM, LC_CH);
    }
    _begun = false;
#if CH32RV_LOGIC_SLTIM
    if (_sltim) {
        ch32rv_sltim_give();
        _sltim = false;
    }
#else
    if (active == this) {
        active = nullptr;
    }
#endif
}

bool CH32RVLogicCapture::startContinuous(uint16_t *buffer, uint32_t samples)
{
    if (_backend) {
        stop();
        return _backend->start(*this, buffer, samples, 2);
    }
    if (!_begun || !buffer || samples < 2u || samples > 65534u || (samples & 1u)) {
        log_e("CH32RVLogicCapture: startContinuous() needs begin() and an even sample count of 2 to 65534 (%lu)",
              (unsigned long)samples);
        return false;
    }
    stop();
    _buf = buffer;
    _half = samples / 2u;
    _ready = 0;
    _overruns = _filled = 0;
#if CH32RV_LOGIC_DMAMUX
    DMAMUX_C12_15 = (DMAMUX_C12_15 & ~(0x7Fu << MUX_SHIFT)) | ((REQ_TIM6_UP - 1u) << MUX_SHIFT);
#endif
    DMA_INTFCR = CH_ALL;
    CH_PADDR = _port;
    CH_MADDR = (uint32_t)(uintptr_t)buffer;
    CH_CNTR = samples;
    CH_CFGR = CFGR_PL_VHIGH | CFGR_16BIT | CFGR_MINC | CFGR_CIRC | CFGR_HTIE | CFGR_TCIE;
    CH_CFGR |= CFGR_EN;
    ch32rv_irq_enable(LC_IRQN);
#if CH32RV_LOGIC_SLTIM
    if (_sltim) {
        _running = true;
        CH32RV_SLTIM_CNT = 0;
        CH32RV_SLTIM_DMAINTENR = CH32RV_SLTIM_CC4DE;
        CH32RV_SLTIM_CTLR = 1u;
        return true;
    }
#endif
    const uint32_t tim = ch32rv_timer_capability_for(LC_TIMER)->register_base;
    CH32RV_REG32(tim + TIM_DMAINTENR) |= TIM_UDE;
    _running = true;
    ch32rv_timer_start(&_lease);
    return true;
}

void CH32RVLogicCapture::stop()
{
    if (!_running) {
        return;
    }
    if (_backend) {
        _backend->stop(*this);
        _running = false;
        return;
    }
#if CH32RV_LOGIC_SLTIM
    if (_sltim) {
        CH32RV_SLTIM_CTLR = 0;
        CH32RV_SLTIM_DMAINTENR = 0;
    }
#endif
    if (ch32rv_timer_lease_valid(&_lease)) {
        ch32rv_timer_stop(&_lease);
        CH32RV_REG32(ch32rv_timer_capability_for(LC_TIMER)->register_base + TIM_DMAINTENR) &= ~TIM_UDE;
    }
    ch32rv_irq_disable(LC_IRQN);
    CH_CFGR = 0;
    DMA_INTFCR = CH_ALL;
    _running = false;
}

const uint16_t *CH32RVLogicCapture::readBuffer()
{
    noInterrupts();
    const uint8_t r = _ready;
    uint8_t take = 0xFF;
    if (r) {
        take = (r == 3u) ? (uint8_t)(_last ^ 1u) : (uint8_t)(r == 1u ? 0u : 1u);
        _ready = (uint8_t)(r & ~(1u << take));
    }
    interrupts();
    if (_backend && take == 0xFF && _running) {
        _backend->recover(*this);
    }
    DMA_DONE();
    return take == 0xFF ? nullptr : _buf + (take ? _half : 0u);
}

uint32_t CH32RVLogicCapture::samplesWritten() const
{
    if (!_running) {
        return 0;
    }
    if (_backend) {
        return _backend->written();
    }
    uint32_t halves, left;
    do {
        halves = _filled;
        left = CH_CNTR;
    } while (halves != _filled);
    const uint32_t pos = _half * 2u - left;          /* where the DMA writes next, 0 .. samples - 1 */
    const uint32_t inHalf = pos % _half;
    /* pos in the half after the last one reported: its interrupt has not run yet. */
    const uint32_t ahead = (pos / _half) != (halves & 1u) ? 1u : 0u;
    return (halves + ahead) * _half + inHalf;
}

void CH32RVLogicCapture::halfFilled(uint8_t k)
{
    if (_ready & (1u << k)) {
        _overruns++;
    }
    _ready |= (uint8_t)(1u << k);
    _last = k;
    _filled++;
}

void CH32RVLogicCapture::isr()
{
    const uint32_t f = DMA_INTFR & (CH_HTIF | CH_TCIF);
    DMA_INTFCR = CH_ALL;
    /* Both at once: the handler came late by a whole half. */
    if (f & CH_HTIF) {
        halfFilled(0);
    }
    if (f & CH_TCIF) {
        halfFilled(1);
    }
}

uint32_t CH32RVLogicCapture::captureBurst(uint16_t *buffer, uint16_t samples)
{
    if (!_begun || _backend || !buffer || samples == 0) {
        return 0;
    }
    stop();
    DMA_INTFCR = CH_ALL;
    CH_PADDR = _port;
    CH_MADDR = (uint32_t)(uintptr_t)buffer;
    CH_CNTR = samples;
    CH_CFGR = CFGR_MEM2MEM | CFGR_PL_VHIGH | CFGR_16BIT | CFGR_MINC;
    noInterrupts();
    const uint32_t t0 = micros();
    CH_CFGR |= CFGR_EN;
    bool done = true;
    while (!(DMA_INTFR & CH_TCIF)) {
        if ((uint32_t)(micros() - t0) > (uint32_t)samples + 1000u) {   /* far slower than any DMA */
            done = false;
            break;
        }
    }
    const uint32_t us = micros() - t0;
    interrupts();
    CH_CFGR = 0;
    DMA_INTFCR = CH_ALL;
    DMA_DONE();
    return done && us ? (uint32_t)((uint64_t)samples * 1000000u / us) : 0;
}

#if !CH32RV_LOGIC_SLTIM
extern "C" CH32RV_INTERRUPT void LC_HANDLER(void)
{
    if (active) {
        CH32RVLogicCaptureIrq::run(active);
    } else {
        DMA_INTFCR = CH_ALL;
    }
}
#endif

#endif
