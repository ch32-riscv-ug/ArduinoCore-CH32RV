/* CH32RVLogicOutput.h. One timer's update request moves a word from RAM to
 * the port's BSHR through one DMA channel, the capture's own
 * (internal/ch32rv_logic_dma.h); the timer comes from the core's timer
 * manager and the channel's interrupt is attached at run time. */
#include "CH32RVLogicOutput.h"
#include "internal/ch32rv_dma.h"
#include "internal/ch32rv_gpio.h"
#include "internal/ch32rv_registers.h"
#include "internal/ch32rv_sltim.h"
#include "ch32rv_priority.h"

#define LO_DMA CH32RV_LOGIC_DMA_BASE
#if CH32RV_LOGIC_SLTIM   /* the channel of the timer begin() took */
#define LO_CH   (_sltim ? CH32RV_LOGIC_SLTIM_CH : CH32RV_LOGIC_DMA_CH)
#define LO_IRQN (_sltim ? CH32RV_LOGIC_SLTIM_IRQN : CH32RV_LOGIC_DMA_IRQN)
#else
#define LO_CH   CH32RV_LOGIC_DMA_CH
#define LO_IRQN CH32RV_LOGIC_DMA_IRQN
#endif

#define DMA_INTFR  CH32RV_REG32(LO_DMA + 0x00u)
#define DMA_INTFCR CH32RV_REG32(LO_DMA + 0x04u)
#define CH         (LO_DMA + 0x08u + (LO_CH - 1u) * 0x14u)
#define CH_CFGR    CH32RV_REG32(CH + 0x00u)
#define CH_CNTR    CH32RV_REG32(CH + 0x04u)
#define CH_PADDR   CH32RV_REG32(CH + 0x08u)
#define CH_MADDR   CH32RV_REG32(CH + 0x0Cu)
#define CH_SHIFT   ((LO_CH - 1u) * 4u)
#define CH_TCIF    (1u << (CH_SHIFT + 1u))
#define CH_HTIF    (1u << (CH_SHIFT + 2u))
#define CH_ALL     (0xFu << CH_SHIFT)

#define CFGR_EN       (1u << 0)
#define CFGR_TCIE     (1u << 1)
#define CFGR_HTIE     (1u << 2)
#define CFGR_DIR      (1u << 4)                   /* memory -> peripheral */
#define CFGR_CIRC     (1u << 5)
#define CFGR_MINC     (1u << 7)
#define CFGR_32BIT    ((2u << 8) | (2u << 10))    /* PSIZE, MSIZE */
#define CFGR_PL_VHIGH (3u << 12)
#define CFGR_MEM2MEM  (1u << 14)

#define TIM_DMAINTENR 0x0Cu
#define TIM_UDE       (1u << 8)

#if CH32RV_LOGIC_SLTIM
static uint8_t paces = CH32RV_LOGIC_TIMER;          /* what the last begin() took */
#else
static constexpr uint8_t paces = CH32RV_LOGIC_TIMER;
#endif

uint8_t CH32RVLogicOutput::timer()
{
    return paces;
}

void CH32RVLogicOutput::quiesce(void *context, uint8_t, uint8_t)
{
    static_cast<CH32RVLogicOutput *>(context)->stop();
}

struct CH32RVLogicOutputIrq {
    static void run(void *arg) { static_cast<CH32RVLogicOutput *>(arg)->isr(); }
};

bool CH32RVLogicOutput::begin(CH32RVLogicPort port, uint32_t sampleRate, uint16_t pins)
{
    static const uint32_t present[] = {CH32RV_PORT_MASK_A, CH32RV_PORT_MASK_B, CH32RV_PORT_MASK_C,
                                       CH32RV_PORT_MASK_D, CH32RV_PORT_MASK_E, CH32RV_PORT_MASK_F};
    const uint8_t p = (uint8_t)port;
    if (p > (uint8_t)CH32RVLogicPort::F || !pins || (pins & ~present[p]) || sampleRate == 0) {
        log_e("CH32RVLogicOutput: no such port or pin on this part, or a rate of 0");
        return false;
    }
    end();
    if (sampleRate > maxRate()) {
        sampleRate = maxRate();
    }
    /* F_CPU / rate ticks a sample, split into PSC x ARR. */
    const uint32_t clock = ch32rv_timer_clock_hz(CH32RV_LOGIC_TIMER);
    uint32_t ticks = (clock + sampleRate / 2u) / sampleRate;
    if (ticks < 8u) {
        ticks = 8u;
    }
    uint32_t psc = 1;
    while (ticks / psc > 65536u) {
        psc++;
    }
    const uint32_t arr = ticks / psc;
    _rate = clock / (psc * arr);
    const CH32RVTimerRequest request = {CH32RV_LOGIC_TIMER, CH32RV_TIMER_WHOLE,
                                        {(uint16_t)(psc - 1u), arr - 1u, 0}};
#if CH32RV_LOGIC_SLTIM
    /* TIM3 first, unless its channel is another's (a Serial's DMA buffer, CH32RVLogicCapture): then TIM2. */
    paces = CH32RV_LOGIC_TIMER;
    _sltim = ch32rv_sltim_take(ticks, CH32RV_LOGIC_SLTIM_CH);
    if (_sltim) {
        if (ch32rv_dma_claim(CH32RV_LOGIC_DMA_NUM, LO_CH)) {
            ch32rv_dma_release(CH32RV_LOGIC_DMA_NUM, LO_CH);      /* taken below */
            _rate = clock / ticks;
            paces = 3;
        } else {
            ch32rv_sltim_give();
            _sltim = false;
        }
    }
    if (!_sltim)
#endif
    {
        _lease = ch32rv_timer_try_acquire(&request, &_owner);
        if (!ch32rv_timer_lease_valid(&_lease) || !ch32rv_timer_apply_base(&_lease)) {
            log_e("CH32RVLogicOutput: its timer is in use");
            return false;
        }
    }
    if (!ch32rv_dma_claim(CH32RV_LOGIC_DMA_NUM, LO_CH)) {
        releaseTimer();
        log_e("CH32RVLogicOutput: its DMA channel is in use");
        return false;
    }
    if (!ch32rv_irq_attach(LO_IRQN, CH32RVLogicOutputIrq::run, this)) {
        ch32rv_dma_release(CH32RV_LOGIC_DMA_NUM, LO_CH);
        releaseTimer();
        log_e("CH32RVLogicOutput: its DMA channel's interrupt is linked by another library (CH32RVLogicCapture?)");
        return false;
    }
    ch32rv_irq_disable(LO_IRQN);
#if LO_DMA == 0x40020400u
    ch32rv_clock_enable(DMA2);
#else
    ch32rv_clock_enable(DMA1);
#endif
    ch32rv_gpio_clock_enable(p);
    for (uint8_t bit = 0; bit < 16u; bit++) {
        if (pins & (1u << bit)) {
            ch32rv_gpio_set_config(p, bit, CH32RV_GPIO_CFG_OUT_PP_10M);
        }
    }
    _bshr = CH32RV_LOGIC_GPIO_BASE(p) + 0x10u;
    _pins = pins;
    _begun = true;
    return true;
}

void CH32RVLogicOutput::end()
{
    stop();
    if (!_begun) {
        return;
    }
    ch32rv_irq_detach(LO_IRQN);
    ch32rv_dma_release(CH32RV_LOGIC_DMA_NUM, LO_CH);
    releaseTimer();
    _begun = false;
}

void CH32RVLogicOutput::releaseTimer()
{
#if CH32RV_LOGIC_SLTIM
    if (_sltim) {
        ch32rv_sltim_give();
        _sltim = false;
    }
#endif
    if (ch32rv_timer_lease_valid(&_lease)) {
        ch32rv_timer_release(&_lease);
    }
}

/* The timer still, its requests off. */
void CH32RVLogicOutput::stopTimer()
{
#if CH32RV_LOGIC_SLTIM
    if (_sltim) {
        CH32RV_SLTIM_CTLR = 0;
        CH32RV_SLTIM_DMAINTENR = 0;
        return;
    }
#endif
    if (ch32rv_timer_lease_valid(&_lease)) {
        ch32rv_timer_stop(&_lease);
        CH32RV_REG32(ch32rv_timer_capability_for(CH32RV_LOGIC_TIMER)->register_base + TIM_DMAINTENR) &= ~TIM_UDE;
    }
}

/* The channel set up for `count` words from `samples` to BSHR at the timer's
 * pace, then the timer started. */
void CH32RVLogicOutput::startPaced(const uint32_t *samples, uint32_t count, uint32_t extra)
{
#if CH32RV_LOGIC_DMAMUX
    CH32RV_REG32(CH32RV_LOGIC_DMAMUX_REG) =
        (CH32RV_REG32(CH32RV_LOGIC_DMAMUX_REG) & ~(0x7Fu << CH32RV_LOGIC_DMAMUX_SHIFT)) |
        ((CH32RV_LOGIC_DMAMUX_REQ - 1u) << CH32RV_LOGIC_DMAMUX_SHIFT);
#endif
    DMA_INTFCR = CH_ALL;
    CH_PADDR = _bshr;
    CH_MADDR = (uint32_t)(uintptr_t)samples;
    CH_CNTR = count;
    CH_CFGR = CFGR_PL_VHIGH | CFGR_32BIT | CFGR_MINC | CFGR_DIR | CFGR_TCIE | extra;
    CH_CFGR |= CFGR_EN;
    ch32rv_irq_enable(LO_IRQN);
#if CH32RV_LOGIC_SLTIM
    if (_sltim) {
        CH32RV_SLTIM_CNT = 0;
        CH32RV_SLTIM_DMAINTENR = CH32RV_SLTIM_CC4DE;
        CH32RV_SLTIM_CTLR = 1u;
        return;
    }
#endif
    CH32RV_REG32(ch32rv_timer_capability_for(CH32RV_LOGIC_TIMER)->register_base + TIM_DMAINTENR) |= TIM_UDE;
    ch32rv_timer_start(&_lease);
}

bool CH32RVLogicOutput::play(const uint32_t *samples, uint32_t count)
{
    if (!_begun || !samples || count == 0 || count > 65535u) {
        log_e("CH32RVLogicOutput: play() needs begin() and 1 to 65535 samples (%lu)", (unsigned long)count);
        return false;
    }
    stop();
    __asm__ volatile("fence rw, rw" ::: "memory");     /* the samples written before the DMA reads them */
    _circular = false;
    _running = true;
    startPaced(samples, count, 0);
    return true;
}

void CH32RVLogicOutput::wait() const
{
    while (_running) {
    }
}

bool CH32RVLogicOutput::startContinuous(uint32_t *buffer, uint32_t count)
{
    if (!_begun || !buffer || count < 2u || count > 65534u || (count & 1u)) {
        log_e("CH32RVLogicOutput: startContinuous() needs begin() and an even sample count of 2 to 65534 (%lu)",
              (unsigned long)count);
        return false;
    }
    stop();
    __asm__ volatile("fence rw, rw" ::: "memory");
    _buf = buffer;
    _half = count / 2u;
    _free = 0;
    _underruns = _sent = 0;
    _circular = true;
    _running = true;
    startPaced(buffer, count, CFGR_CIRC | CFGR_HTIE);
    return true;
}

uint32_t *CH32RVLogicOutput::writeBuffer()
{
    noInterrupts();
    const uint8_t f = _free;
    uint8_t take = 0xFF;
    if (f) {
        take = (f == 3u) ? (uint8_t)(_last ^ 1u) : (uint8_t)(f == 1u ? 0u : 1u);
        _free = (uint8_t)(f & ~(1u << take));
    }
    interrupts();
    return take == 0xFF ? nullptr : _buf + (take ? _half : 0u);
}

void CH32RVLogicOutput::stop()
{
    if (!_begun) {
        return;
    }
    stopTimer();
    ch32rv_irq_disable(LO_IRQN);
    CH_CFGR = 0;
    DMA_INTFCR = CH_ALL;
    _running = false;
}

void CH32RVLogicOutput::isr()
{
    const uint32_t f = DMA_INTFR & (CH_HTIF | CH_TCIF);
    DMA_INTFCR = CH_ALL;
    if (!_circular) {
        if (f & CH_TCIF) {                             /* the last word is out: stop the timer's requests */
            stopTimer();
            CH_CFGR = 0;
            _running = false;
        }
        return;
    }
    /* A half has gone out: free to refill. Both at once: the handler came late by a whole half. */
    for (uint8_t k = 0; k < 2u; k++) {
        if (f & (k ? CH_TCIF : CH_HTIF)) {
            if (_free & (1u << k)) {
                _underruns++;
            }
            _free |= (uint8_t)(1u << k);
            _last = k;
            _sent++;
        }
    }
}

uint32_t CH32RVLogicOutput::playBurst(const uint32_t *samples, uint16_t count)
{
    if (!_begun || !samples || count == 0) {
        return 0;
    }
    stop();
    __asm__ volatile("fence rw, rw" ::: "memory");
    DMA_INTFCR = CH_ALL;
    CH_PADDR = _bshr;
    CH_MADDR = (uint32_t)(uintptr_t)samples;
    CH_CNTR = count;
    CH_CFGR = CFGR_MEM2MEM | CFGR_PL_VHIGH | CFGR_32BIT | CFGR_MINC | CFGR_DIR;
    noInterrupts();
    const uint32_t t0 = micros();
    CH_CFGR |= CFGR_EN;
    bool done = true;
    while (!(DMA_INTFR & CH_TCIF)) {
        if ((uint32_t)(micros() - t0) > (uint32_t)count + 1000u) {   /* far slower than any DMA */
            done = false;
            break;
        }
    }
    const uint32_t us = micros() - t0;
    interrupts();
    CH_CFGR = 0;
    DMA_INTFCR = CH_ALL;
    return done && us ? (uint32_t)((uint64_t)count * 1000000u / us) : 0;
}
