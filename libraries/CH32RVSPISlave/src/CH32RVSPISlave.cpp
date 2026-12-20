/* CH32RVSPISlave: the SPI in slave mode with software slave select (SSM),
 * SSI driven from the CS pin's EXTI interrupt, every byte moved by the SPI's
 * own interrupt (RXNE in, TXE out).
 *
 * Between transfers the SPI is reset through RCC (PRSTR, 0x0C below the
 * clock enable register with the same bit, on every SPI of every family in
 * ch32-device-data's clock_enables.csv / registers.csv, 2026-10-28): the
 * transmit side runs one or two bytes ahead of the master, and a reset is the
 * one way to drop them on every family, so the next transfer starts with its
 * own first byte, already loaded before CS falls.
 *
 * LSBFIRST is done here, not by the SPI: on CH32V003 and CH32X035 a slave
 * with CTLR1.LSBFIRST receives right but transmits the first bit of each
 * byte for all eight (measured 2026-10-28; V103 / V307 transmit right). The
 * SPI always runs MSB first and the bytes are reversed on the way in and out.
 *
 * With MSBFIRST and the SPI's two DMA channels free, a queued transfer's
 * bytes move by DMA instead: receive into rx (or one sink byte), transmit
 * from tx (or the fill byte), `size` each, armed while not selected. When
 * either channel runs out (its transfer-complete interrupt) that side goes
 * back to the byte interrupts above, which send the fill byte and count the
 * bytes past `size`. A chip select with nothing queued, LSBFIRST, and an SPI
 * whose channels another user holds stay on the byte interrupts throughout. */
#include "CH32RVSPISlave.h"

#include "internal/ch32rv_gpio.h"
#include "internal/ch32rv_registers.h"
#include "internal/ch32rv_dma.h"
#include "ch32rv_priority.h"

#define CTLR2_ERRIE   (1u << 5)
#define CTLR2_RXNEIE  (1u << 6)
#define CTLR2_TXEIE   (1u << 7)
#define SPI_RSTR(c)   CH32RV_REG32((c).clken_addr - 0x0Cu)

struct CH32RVSPISlaveIrq {
    static void spi(CH32RVSPISlave *slave) { slave->isr(); }
    static void cs(CH32RVSPISlave *slave) { slave->csEdge(); }
    static void dmaDone(CH32RVSPISlave *slave, bool rx) { slave->dmaDone(rx); }
};

namespace {

/* By SPI number, for the handlers and deliverEvents(). */
CH32RVSPISlave *by_number[4];

ch32rv_delivery_t delivery;

#define SLAVE_CAT2(a, b) a##b
#define SLAVE_CAT(a, b) SLAVE_CAT2(a, b)
/* Each SPI's DMA lines and their interrupts, by SPI number (0: none). */
struct SlaveDma {
    ch32rv_dma_line_t rx, tx;
    uint16_t rx_irqn, tx_irqn;
};
#define SLAVE_NO_DMA {CH32RV_DMA_LINE(0, 0, 0u, 0u, 0u, 0u), CH32RV_DMA_LINE(0, 0, 0u, 0u, 0u, 0u), 0, 0}
const SlaveDma slave_dma[4] = {
    SLAVE_NO_DMA,
#if defined(CH32RV_SPI1_DMA_RX) && defined(CH32RV_SPI1_DMA_TX_IRQ)
    {CH32RV_SPI1_DMA_RX, CH32RV_SPI1_DMA_TX, SLAVE_CAT(CH32RV_IRQN_, CH32RV_SPI1_DMA_RX_IRQ),
     SLAVE_CAT(CH32RV_IRQN_, CH32RV_SPI1_DMA_TX_IRQ)},
#else
    SLAVE_NO_DMA,
#endif
#if defined(CH32RV_SPI2_DMA_RX) && defined(CH32RV_SPI2_DMA_TX_IRQ)
    {CH32RV_SPI2_DMA_RX, CH32RV_SPI2_DMA_TX, SLAVE_CAT(CH32RV_IRQN_, CH32RV_SPI2_DMA_RX_IRQ),
     SLAVE_CAT(CH32RV_IRQN_, CH32RV_SPI2_DMA_TX_IRQ)},
#else
    SLAVE_NO_DMA,
#endif
#if defined(CH32RV_SPI3_DMA_RX) && defined(CH32RV_SPI3_DMA_TX_IRQ)
    {CH32RV_SPI3_DMA_RX, CH32RV_SPI3_DMA_TX, SLAVE_CAT(CH32RV_IRQN_, CH32RV_SPI3_DMA_RX_IRQ),
     SLAVE_CAT(CH32RV_IRQN_, CH32RV_SPI3_DMA_TX_IRQ)},
#else
    SLAVE_NO_DMA,
#endif
};

void dma_rx_isr(void *arg);
void dma_tx_isr(void *arg);

void cs_isr(void *arg)
{
    CH32RVSPISlaveIrq::cs(static_cast<CH32RVSPISlave *>(arg));
}

int irqn_of(uint8_t number)
{
    switch (number) {
#ifdef CH32RV_IRQN_SPI1
    case 1: return CH32RV_IRQN_SPI1;
#endif
#ifdef CH32RV_IRQN_SPI2
    case 2: return CH32RV_IRQN_SPI2;
#endif
#ifdef CH32RV_IRQN_SPI3
    case 3: return CH32RV_IRQN_SPI3;
#endif
    default: return -1;
    }
}

uint8_t reverse(uint8_t b)
{
    b = (uint8_t)((b & 0xF0u) >> 4 | (b & 0x0Fu) << 4);
    b = (uint8_t)((b & 0xCCu) >> 2 | (b & 0x33u) << 2);
    return (uint8_t)((b & 0xAAu) >> 1 | (b & 0x55u) << 1);
}

void dma_rx_isr(void *arg)
{
    CH32RVSPISlaveIrq::dmaDone(static_cast<CH32RVSPISlave *>(arg), true);
}

void dma_tx_isr(void *arg)
{
    CH32RVSPISlaveIrq::dmaDone(static_cast<CH32RVSPISlave *>(arg), false);
}

void pad(uint8_t pin, uint8_t config)
{
    ch32rv_gpio_set_config((uint8_t)CH32RV_PIN_PORT(pin), (uint8_t)CH32RV_PIN_BIT(pin), config);
}

}  // namespace

bool CH32RVSPISlave::begin(int sck, int miso, int mosi, int cs, uint8_t mode, BitOrder order)
{
    end();
    if (cs < 0 || cs > 0xFE) {
        log_e("CH32RVSPISlave: name the CS pin");
        return false;
    }
    if (!ch32rv_spi_claim(this, sck, miso, mosi, &_spi)) {
        log_e("CH32RVSPISlave: those pins are no free SPI's route");
        return false;
    }
    if (irqn_of(_spi.number) < 0) {
        ch32rv_spi_release(this, &_spi);
        log_e("CH32RVSPISlave: that SPI has no interrupt here");
        return false;
    }
    _cs = (uint8_t)CH32RV_PIN_RESOLVE(cs);
    _mode = (uint8_t)(mode & 3u);
    _order = order;
    _armed_head = _armed_count = 0;
    _done_head = _done_count = 0;
    _missed = _overruns = 0;
    _selected = false;
    _cur = nullptr;

    pad(_spi.sck, CH32RV_GPIO_CFG_IN_FLOAT);
    pad(_spi.mosi, CH32RV_GPIO_CFG_IN_FLOAT);
    pad(_spi.miso, CH32RV_GPIO_CFG_IN_FLOAT);     /* the slave's only while selected */
    pinMode(_cs, INPUT_PULLUP);                    /* no master: not selected */

    by_number[_spi.number] = this;
    _dma = false;
    const SlaveDma &d = slave_dma[_spi.number];
    if (order == MSBFIRST && d.rx.ch && ch32rv_dma_claim(d.rx.dma, d.rx.channel)) {
        if (ch32rv_dma_claim(d.tx.dma, d.tx.channel)) {
            if (ch32rv_irq_attach(d.rx_irqn, dma_rx_isr, this)) {
                if (ch32rv_irq_attach(d.tx_irqn, dma_tx_isr, this)) {
                    _dma = true;
                } else {
                    ch32rv_irq_detach(d.rx_irqn);
                }
            }
            if (!_dma) {
                ch32rv_dma_release(d.tx.dma, d.tx.channel);
            }
        }
        if (!_dma) {
            ch32rv_dma_release(d.rx.dma, d.rx.channel);
        }
    }
    if (_dma) {
        ch32rv_dma_open(&d.rx);
        ch32rv_dma_open(&d.tx);
    }
    restart();
    ch32rv_irq_enable((uint32_t)irqn_of(_spi.number));
    attachInterruptArg(_cs, cs_isr, this, CHANGE);
    _begun = true;
    if (digitalRead(_cs) == LOW) {
        csEdge();                                  /* already selected: from here on */
    }
    return true;
}

void CH32RVSPISlave::end()
{
    if (!_begun) {
        return;
    }
    detachInterrupt(_cs);
    ch32rv_irq_disable((uint32_t)irqn_of(_spi.number));
    if (_dma) {
        const SlaveDma &d = slave_dma[_spi.number];
        ch32rv_irq_detach(d.rx_irqn);
        ch32rv_irq_detach(d.tx_irqn);
        ch32rv_dma_close(&d.rx);
        ch32rv_dma_close(&d.tx);
        ch32rv_dma_release(d.rx.dma, d.rx.channel);
        ch32rv_dma_release(d.tx.dma, d.tx.channel);
        _dma = false;
        _dma_run = 0;
    }
    /* Given back as from reset: restart() leaves the next byte in the transmit
     * buffer, and SPI.begin() as master would clock it out first, every
     * transfer() then returning the byte before (seen on H417 after the
     * slave test, 2026-11-14). */
    SPI_RSTR(_spi) |= _spi.clken_mask;
    SPI_RSTR(_spi) &= ~_spi.clken_mask;
    ch32rv_spi_release(this, &_spi);
    by_number[_spi.number] = nullptr;
    pinMode(_cs, INPUT);
    _armed_count = _done_count = 0;
    _selected = false;
    _cur = nullptr;
    _begun = false;
}

/* Not selected: the SPI from reset, slave, NSS high, the next transfer's
 * first byte already in the transmit buffer. */
void CH32RVSPISlave::restart()
{
    SPI_RSTR(_spi) |= _spi.clken_mask;
    SPI_RSTR(_spi) &= ~_spi.clken_mask;
    uint16_t ctlr1 = CH32RV_SPI_CTLR1_SSM | CH32RV_SPI_CTLR1_SSI;
    if (_mode & 1u) {
        ctlr1 |= CH32RV_SPI_CTLR1_CPHA;
    }
    if (_mode & 2u) {
        ctlr1 |= CH32RV_SPI_CTLR1_CPOL;
    }
    CH32RV_SPI_CTLR1(_spi.base) = ctlr1;
    CH32RV_SPI_CTLR1(_spi.base) = ctlr1 | CH32RV_SPI_CTLR1_SPE;
    const Slot *next = _armed_count ? &_armed[_armed_head] : nullptr;
    _dma_run = 0;
    if (_dma) {
        const SlaveDma &d = slave_dma[_spi.number];
        ch32rv_dma_close(&d.rx);
        ch32rv_dma_close(&d.tx);
        if (next && next->size && next->size <= 0xFFFFu) {
            /* Armed now, idle until CS falls (SSI high): the transmit channel
             * puts the first byte in DATAR at once, as the store below does. */
            const uint32_t base = CH32RV_DMA_CFGR_PL(3) | CH32RV_DMA_CFGR_TCIE;
            CH32RV_DMA_PADDR(&d.rx) = (uint32_t)&CH32RV_SPI_DATAR(_spi.base);
            CH32RV_DMA_MADDR(&d.rx) = (uint32_t)(next->rx ? next->rx : &_sink);
            CH32RV_DMA_CNTR(&d.rx) = (uint32_t)next->size;
            CH32RV_DMA_CFGR(&d.rx) = base | (next->rx ? CH32RV_DMA_CFGR_MINC : 0u) | CH32RV_DMA_CFGR_EN;
            CH32RV_DMA_PADDR(&d.tx) = (uint32_t)&CH32RV_SPI_DATAR(_spi.base);
            CH32RV_DMA_MADDR(&d.tx) = (uint32_t)(next->tx ? next->tx : &_fill);
            CH32RV_DMA_CNTR(&d.tx) = (uint32_t)next->size;
            CH32RV_DMA_CFGR(&d.tx) = base | CH32RV_DMA_CFGR_DIR | (next->tx ? CH32RV_DMA_CFGR_MINC : 0u) |
                                     CH32RV_DMA_CFGR_EN;
            _dma_run = 3;
            CH32RV_SPI_CTLR2(_spi.base) = CH32RV_SPI_CTLR2_RXDMAEN | CH32RV_SPI_CTLR2_TXDMAEN;
            _tx_i = next->size;
            return;
        }
    }
    const uint8_t first = (next && next->tx && next->size) ? next->tx[0] : _fill;
    CH32RV_SPI_DATAR(_spi.base) = _order == LSBFIRST ? reverse(first) : first;
    _tx_i = 1;
}

void CH32RVSPISlave::csEdge()
{
    const bool low = digitalRead(_cs) == LOW;
    if (low && !_selected) {
        _cur = _armed_count ? &_armed[_armed_head] : nullptr;
        _rx_i = 0;
        _selected = true;
        pad(_spi.miso, CH32RV_GPIO_CFG_AF_PP_50M);
        CH32RV_SPI_CTLR1(_spi.base) &= (uint16_t)~CH32RV_SPI_CTLR1_SSI;
        if (_dma_run) {
            CH32RV_SPI_CTLR2(_spi.base) |= CTLR2_ERRIE;
        } else {
            CH32RV_SPI_CTLR2(_spi.base) = CTLR2_ERRIE | CTLR2_RXNEIE | CTLR2_TXEIE;
        }
    } else if (!low && _selected) {
        CH32RV_SPI_CTLR2(_spi.base) = 0;
        if (_dma_run & 1u) {
            /* The bytes the receive channel took; one it had not yet taken is isr()'s. */
            const SlaveDma &d = slave_dma[_spi.number];
            _rx_i = _cur ? _cur->size - CH32RV_DMA_CNTR(&d.rx) : 0u;
        }
        if (_dma) {
            const SlaveDma &d = slave_dma[_spi.number];
            ch32rv_dma_close(&d.rx);
            ch32rv_dma_close(&d.tx);
            _dma_run = 0;
        }
        isr();                                     /* the last byte, if its interrupt has not run */
        CH32RV_SPI_CTLR1(_spi.base) |= CH32RV_SPI_CTLR1_SSI;
        pad(_spi.miso, CH32RV_GPIO_CFG_IN_FLOAT);
        _selected = false;
        const size_t n = _rx_i;
        if (n) {
            if (_cur) {
                const uint8_t at = (uint8_t)((_done_head + _done_count) % QUEUE_DEPTH);
                _done[at] = {_cur->rx, n, _cur->size};
                _done_count = (uint8_t)(_done_count + 1u);
                _armed_head = (uint8_t)((_armed_head + 1u) % QUEUE_DEPTH);
                _armed_count = (uint8_t)(_armed_count - 1u);
                if (_cb) {
                    ch32rv_delivery_attach(&delivery);
                }
            } else {
                _missed = _missed + 1u;
            }
        }
        _cur = nullptr;
        restart();
    }
}

/* A channel ran out: that side back on the byte interrupts. A flag already
 * cleared (CS rose first, the channel closed) is a late call: nothing. */
void CH32RVSPISlave::dmaDone(bool rx)
{
    const SlaveDma &d = slave_dma[_spi.number];
    const ch32rv_dma_line_t &l = rx ? d.rx : d.tx;
    const uint32_t f = (CH32RV_DMA_INTFR(&l) >> l.shift) & CH32RV_DMA_TCIF;
    CH32RV_DMA_INTFCR(&l) = 0xFu << l.shift;
    if (!f || !(_dma_run & (rx ? 1u : 2u))) {
        return;
    }
    CH32RV_DMA_CFGR(&l) = 0;
    _dma_run = (uint8_t)(_dma_run & ~(rx ? 1u : 2u));
    if (rx) {
        _rx_i = _cur ? _cur->size : 0u;
        CH32RV_SPI_CTLR2(_spi.base) = (uint16_t)((CH32RV_SPI_CTLR2(_spi.base) & ~CH32RV_SPI_CTLR2_RXDMAEN) | CTLR2_RXNEIE);
    } else {
        CH32RV_SPI_CTLR2(_spi.base) = (uint16_t)((CH32RV_SPI_CTLR2(_spi.base) & ~CH32RV_SPI_CTLR2_TXDMAEN) | CTLR2_TXEIE);
    }
}

void CH32RVSPISlave::isr()
{
    const uint16_t st = CH32RV_SPI_STATR(_spi.base);
    if ((st & CH32RV_SPI_STATR_RXNE) && !(_dma_run & 1u)) {
        uint8_t b = (uint8_t)CH32RV_SPI_DATAR(_spi.base);
        if (_order == LSBFIRST) {
            b = reverse(b);
        }
        const Slot *s = _cur;
        const size_t i = _rx_i;
        if (s && s->rx && i < s->size) {
            s->rx[i] = b;
        }
        _rx_i = i + 1u;
    }
    if (st & CH32RV_SPI_STATR_OVR) {
        _overruns = _overruns + 1u;
        if (_dma_run & 1u) {
            (void)CH32RV_SPI_DATAR(_spi.base);     /* the receive channel's byte is lost already */
        }
        (void)CH32RV_SPI_STATR(_spi.base);         /* DATAR then STATR clears it */
    }
    if ((st & CH32RV_SPI_STATR_TXE) && (CH32RV_SPI_CTLR2(_spi.base) & CTLR2_TXEIE)) {
        const Slot *s = _cur;
        const size_t i = _tx_i;
        const uint8_t b = (s && s->tx && i < s->size) ? s->tx[i] : _fill;
        CH32RV_SPI_DATAR(_spi.base) = _order == LSBFIRST ? reverse(b) : b;
        _tx_i = i + 1u;
    }
}

void CH32RVSPISlave::setFill(uint8_t fill)
{
    noInterrupts();
    _fill = fill;
    if (_begun && !_selected && !_armed_count) {
        restart();                                 /* the old fill byte was loaded */
    }
    interrupts();
}

bool CH32RVSPISlave::queue(const uint8_t *tx, uint8_t *rx, size_t size)
{
    if (!_begun) {
        return false;
    }
    noInterrupts();
    /* A finished one holds its place until it is taken, so a result always has room. */
    if (_armed_count + _done_count >= QUEUE_DEPTH) {
        interrupts();
        return false;
    }
    _armed[(_armed_head + _armed_count) % QUEUE_DEPTH] = {tx, rx, size};
    _armed_count = (uint8_t)(_armed_count + 1u);
    if (_armed_count == 1u && !_selected) {
        restart();                                 /* the fill byte was loaded; load this one's first */
    }
    interrupts();
    return true;
}

size_t CH32RVSPISlave::transfer(const uint8_t *tx, uint8_t *rx, size_t size, uint32_t timeout_ms)
{
    if (_cb || numTransactionsInFlight() || available() || !queue(tx, rx, size)) {
        return 0;
    }
    const uint32_t t0 = millis();
    Result r;
    while (!poll(r)) {
        if (timeout_ms && (uint32_t)(millis() - t0) >= timeout_ms) {
            noInterrupts();
            const bool withdrawn = !_selected && _armed_count;
            if (withdrawn) {
                _armed_count = 0;
                restart();
            }
            interrupts();
            if (withdrawn) {
                return 0;
            }
        }
        yield();
    }
    return r.length;
}

bool CH32RVSPISlave::poll(Result &out)
{
    noInterrupts();
    if (!_done_count) {
        interrupts();
        return false;
    }
    out = _done[_done_head];
    _done_head = (uint8_t)((_done_head + 1u) % QUEUE_DEPTH);
    _done_count = (uint8_t)(_done_count - 1u);
    interrupts();
    return true;
}

void CH32RVSPISlave::onTransfer(TransferCallback cb)
{
    noInterrupts();
    _cb = cb;
    interrupts();
    if (delivery.deliver == nullptr) {
        delivery.deliver = deliver;
    }
    if (cb && _done_count) {
        ch32rv_delivery_attach(&delivery);
    }
}

size_t CH32RVSPISlave::deliver()
{
    size_t ran = 0;
    for (CH32RVSPISlave *s : by_number) {
        if (!s || !s->_cb) {
            continue;
        }
        Result r;
        while (s->_cb && s->poll(r)) {
            s->_cb(r);
            ran++;
        }
    }
    return ran;
}

uint8_t CH32RVSPISlave::numTransactionsInFlight() const
{
    return _armed_count;
}

uint8_t CH32RVSPISlave::available() const
{
    return _done_count;
}

#define CH32RV_SPI_SLAVE_HANDLER(n)                                            \
    extern "C" CH32RV_INTERRUPT void SPI##n##_IRQHandler(void)       \
    {                                                                          \
        if (by_number[n]) {                                                    \
            CH32RVSPISlaveIrq::spi(by_number[n]);                              \
        }                                                                      \
    }
#ifdef CH32RV_IRQN_SPI1
CH32RV_SPI_SLAVE_HANDLER(1)
#endif
#ifdef CH32RV_IRQN_SPI2
CH32RV_SPI_SLAVE_HANDLER(2)
#endif
#ifdef CH32RV_IRQN_SPI3
CH32RV_SPI_SLAVE_HANDLER(3)
#endif
