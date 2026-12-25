#include "Wire.h"

#include "Arduino.h"
#include "internal/ch32rv_gpio.h"
#include "internal/ch32rv_registers.h"
#include "internal/ch32rv_debug_pins.h"

using namespace arduino;

/* The I2C block hangs off PCLK1, which the CPU Clock entry keeps within
 * FREQ's 4-60 MHz by dividing APB1 where HCLK is above it
 * (internal/ch32rv_bus_clock.h). */
static const uint32_t CH32RV_I2C_PCLK1 = CH32RV_PCLK1_HZ;

/* FREQ's ceiling (the reference manuals: 4-60 MHz, 8-48 on V00x / M030). On
 * X3x5, H41x and M030 I2C runs on HCLK with no bus to divide (240, 100,
 * 72 MHz): FREQ is held at the ceiling there, as H417's EVT does
 * (ch32h417_i2c.c: freqrange >= 60 -> 60), where a plain HCLK / 1 MHz left
 * 240 & 0x3F = 48 or 100 & 0x3F = 36 in the six-bit field. CCR still comes
 * from the real clock. */
#if defined(CH32RV_SERIES_CH32M030)
static const uint32_t CH32RV_I2C_FREQ_MAX_MHZ = 48;
#else
static const uint32_t CH32RV_I2C_FREQ_MAX_MHZ = 60;
#endif

namespace {

/* Clearing ADDR and setting STOP have to happen without an interrupt in
 * between: the peripheral starts clocking the next byte the moment ADDR is
 * cleared, so a SysTick tick landing there costs a byte. Saves and restores
 * rather than blindly enabling, so a caller that already had interrupts off
 * gets them back off. */
class NoIrq {
public:
    NoIrq() : _saved(ch32rv_irq_save()) {}
    ~NoIrq() { ch32rv_irq_restore(_saved); }
private:
    uint32_t _saved;
};

/* STAR1's error flags are cleared by writing a zero to them, unlike the event
 * flags, which clear as a side effect of reading a register. */
inline void clear_errors(uint32_t base)
{
    CH32RV_I2C_STAR1(base) &= (uint16_t)~(CH32RV_I2C_STAR1_AF | CH32RV_I2C_STAR1_BERR |
                                        CH32RV_I2C_STAR1_ARLO | CH32RV_I2C_STAR1_OVR);
}

inline void clear_addr(uint32_t base)
{
    (void)CH32RV_I2C_STAR1(base);
    (void)CH32RV_I2C_STAR2(base);
}

/* How a read ends: STOP, or for Arduino's sendStop false a repeated START.
 * Either is armed at the same point; after the NACKed byte the peripheral
 * sends the START and waits with SB set, holding SCL, so the next start()
 * goes straight on to the address. */
inline void end_read(uint32_t base, bool stop)
{
    CH32RV_I2C_CTLR1(base) |= stop ? CH32RV_I2C_CTLR1_STOP : CH32RV_I2C_CTLR1_START;
}

/* A controller transfer that lost the bus to another controller (fail()). */
constexpr uint8_t LOST = 0xFFu;

}  // namespace

/* Which I2Cs are in the table, and the board's choice for each (Disable /
 * AUTO / FIX): ch32rv_instances.h, through Wire.h. */
#define CH32RV_I2C_DISABLE CH32RV_PERIPH_DISABLE
#define CH32RV_I2C_AUTO    CH32RV_PERIPH_AUTO
#define CH32RV_I2C_FIX     CH32RV_PERIPH_FIX
#if defined(CH32RV_I2C1_CLKEN_ADDR) && !defined(CH32RV_I2C1_REMAP_MASK)
#define CH32RV_I2C1_REMAP_MASK 0u
#define CH32RV_I2C1_REMAP_VAL  0u
#endif
#if defined(CH32RV_I2C1_CLKEN_ADDR) && !defined(CH32RV_I2C1_REMAP2_MASK)
#define CH32RV_I2C1_REMAP2_MASK 0u
#define CH32RV_I2C1_REMAP2_VAL  0u
#endif
#if defined(CH32RV_I2C2_CLKEN_ADDR) && !defined(CH32RV_I2C2_REMAP_MASK)
#define CH32RV_I2C2_REMAP_MASK 0u
#define CH32RV_I2C2_REMAP_VAL  0u
#endif
#if defined(CH32RV_I2C2_CLKEN_ADDR) && !defined(CH32RV_I2C2_REMAP2_MASK)
#define CH32RV_I2C2_REMAP2_MASK 0u
#define CH32RV_I2C2_REMAP2_VAL  0u
#endif

namespace {

struct WireDesc {
    uint32_t base;
    uint32_t clken_addr;
    uint32_t clken_mask;
    uint32_t remap_mask;
    uint32_t remap2_mask;
    ch32rv_route_t def;      /* the route a begin() without pins uses */
    uint8_t ev_irqn;
    uint8_t er_irqn;
    uint8_t number;          /* n of I2Cn */
};

/* Every route an I2C can take, for setPins() / setRoute() only. */
struct RouteSet {
    const ch32rv_route_t *rows;
    uint8_t count;
};

#define CH32RV_WIRE_ROUTE4(scl, sda, v1, v2) { 0, { scl, sda, CH32RV_ROUTE_NO_PIN }, v1, v2 }
#define CH32RV_WIRE_ROUTE(...) CH32RV_WIRE_ROUTE4(__VA_ARGS__)
/* An I2C the variant names no default route for (its pins move between the
 * packages of the series): begin() without pins fails on it. */
#define CH32RV_WIRE_NO_DEF CH32RV_ROUTE_NO_PIN, CH32RV_ROUTE_NO_PIN, 0u, 0u

#if CH32RV_I2C_HW_1
#define CH32RV_WIRE_HAS_1 1
#if CH32RV_I2C1_MODE == CH32RV_I2C_FIX
#define CH32RV_WIRE_DEF_1 CH32RV_I2C1_FIX_SCL, CH32RV_I2C1_FIX_SDA, CH32RV_I2C1_FIX_V1, CH32RV_I2C1_FIX_V2
static const ch32rv_route_t wire1_routes[] = { CH32RV_WIRE_ROUTE(CH32RV_WIRE_DEF_1) };
#else
#if defined(CH32RV_I2C1_SCL)
#define CH32RV_WIRE_DEF_1 CH32RV_I2C1_SCL, CH32RV_I2C1_SDA, CH32RV_I2C1_REMAP_VAL, CH32RV_I2C1_REMAP2_VAL
#else
#define CH32RV_WIRE_DEF_1 CH32RV_WIRE_NO_DEF
#endif
#if defined(CH32RV_I2C1_ROUTES)
static const ch32rv_route_t wire1_routes[] = CH32RV_I2C1_ROUTES;
#else
static const ch32rv_route_t wire1_routes[] = { CH32RV_WIRE_ROUTE(CH32RV_WIRE_DEF_1) };
#endif
#endif
#endif
#if CH32RV_I2C_HW_2
#define CH32RV_WIRE_HAS_2 1
#if CH32RV_I2C2_MODE == CH32RV_I2C_FIX
#define CH32RV_WIRE_DEF_2 CH32RV_I2C2_FIX_SCL, CH32RV_I2C2_FIX_SDA, CH32RV_I2C2_FIX_V1, CH32RV_I2C2_FIX_V2
static const ch32rv_route_t wire2_routes[] = { CH32RV_WIRE_ROUTE(CH32RV_WIRE_DEF_2) };
#else
#if defined(CH32RV_I2C2_SCL)
#define CH32RV_WIRE_DEF_2 CH32RV_I2C2_SCL, CH32RV_I2C2_SDA, CH32RV_I2C2_REMAP_VAL, CH32RV_I2C2_REMAP2_VAL
#else
#define CH32RV_WIRE_DEF_2 CH32RV_WIRE_NO_DEF
#endif
#if defined(CH32RV_I2C2_ROUTES)
static const ch32rv_route_t wire2_routes[] = CH32RV_I2C2_ROUTES;
#else
static const ch32rv_route_t wire2_routes[] = { CH32RV_WIRE_ROUTE(CH32RV_WIRE_DEF_2) };
#endif
#endif
#endif

#define CH32RV_WIRE_DESC(n)                                                            \
    { CH32RV_I2C##n##_BASE, CH32RV_I2C##n##_CLKEN_ADDR, CH32RV_I2C##n##_CLKEN_MASK,     \
      CH32RV_I2C##n##_REMAP_MASK, CH32RV_I2C##n##_REMAP2_MASK,                          \
      CH32RV_WIRE_ROUTE(CH32RV_WIRE_DEF_##n), CH32RV_IRQN_I2C##n##_EV,                 \
      CH32RV_IRQN_I2C##n##_ER, n },
#define CH32RV_WIRE_SET(n) \
    { wire##n##_routes, (uint8_t)(sizeof wire##n##_routes / sizeof wire##n##_routes[0]) },

#if defined(CH32RV_WIRE_HAS_1) || defined(CH32RV_WIRE_HAS_2)
const WireDesc wires[] = {
#ifdef CH32RV_WIRE_HAS_1
    CH32RV_WIRE_DESC(1)
#endif
#ifdef CH32RV_WIRE_HAS_2
    CH32RV_WIRE_DESC(2)
#endif
};
const RouteSet route_sets[] = {
#ifdef CH32RV_WIRE_HAS_1
    CH32RV_WIRE_SET(1)
#endif
#ifdef CH32RV_WIRE_HAS_2
    CH32RV_WIRE_SET(2)
#endif
};
constexpr uint8_t WIRE_COUNT = (uint8_t)(sizeof wires / sizeof wires[0]);
#else
/* Every I2C is Disable on this board: buses exist, begin() never opens one. */
const WireDesc wires[1] = {};
const RouteSet route_sets[1] = {};
constexpr uint8_t WIRE_COUNT = 0;
#endif

/* Which bus holds each I2C. The interrupt handler reads it. */
CH32RVTwoWire *owner[WIRE_COUNT > 0 ? WIRE_COUNT : 1];

/* A series with one I2C has only index 0; saying so lets every table read
 * become a constant. */
inline uint8_t index_of(uint8_t slot)
{
    return WIRE_COUNT == 1 ? 0 : (uint8_t)(slot - 1);
}

struct Found {
    int index;
    const ch32rv_route_t *row;
};

/* A free I2C with a route on these pins; this bus's own I2C first. */
Found find_route(uint8_t prefer, uint8_t scl, uint8_t sda, const CH32RVTwoWire *self)
{
    Found first = {-1, nullptr};
    for (uint8_t i = 0; i < WIRE_COUNT; i++) {
        if (owner[i] && owner[i] != self) {
            continue;
        }
        const RouteSet &set = route_sets[i];
        for (uint8_t r = 0; r < set.count; r++) {
            if (set.rows[r].pins[0] == scl && set.rows[r].pins[1] == sda) {
                if (i == prefer) {
                    return {(int)i, &set.rows[r]};
                }
                if (first.index < 0) {
                    first = {(int)i, &set.rows[r]};
                }
            }
        }
    }
    return first;
}

/* A pad still the debugger's (internal/ch32rv_debug_pins.h). A route through one is refused until
 * CH32RV.releaseDebugPins(), so it fails there instead of timing out - but on a board that asks for it
 * (CH32RV_BOARD_WIRE_TAKES_DEBUG_PINS: its only I2C is printed on them), where begin() hands them over. */
bool debug_locked(int pin)
{
    return pin >= 0 && pin <= 0xFE && ch32rv_debug_pin_locked((uint8_t)CH32RV_PIN_RESOLVE(pin));
}

void release_pin(uint8_t pin)
{
    ch32rv_gpio_set_config((uint8_t)CH32RV_PIN_PORT(pin), (uint8_t)CH32RV_PIN_BIT(pin),
                         CH32RV_GPIO_CFG_IN_FLOAT);
}

}  // namespace

uint8_t CH32RVTwoWire::peripheral(void) const
{
    return _slot ? wires[index_of(_slot)].number : 0;
}

bool CH32RVTwoWire::wait_flag1(uint16_t mask, bool set)
{
    const uint32_t start_us = micros();
    for (;;) {
        const uint16_t s1 = CH32RV_I2C_STAR1(_base);
        if (((s1 & mask) != 0) == set) {
            return true;
        }
        /* A device that never acknowledges reports AF instead of just never
         * raising the flag being waited on; treating that as "keep waiting"
         * would spend the whole timeout on every missing device. */
        if (s1 & (CH32RV_I2C_STAR1_AF | CH32RV_I2C_STAR1_BERR |
                  CH32RV_I2C_STAR1_ARLO)) {
            return false;
        }
        if (_timeout_us != 0 && micros() - start_us > _timeout_us) {
            /* Sticky, so a sketch that does not check every call still finds
             * out. The caller marks the bus for recovery: a wait that ends in
             * anything but a NACK sets _needs_recovery. */
            _timeout_flag = true;
            return false;
        }
    }
}




void CH32RVTwoWire::begin()
{
    if (_slot) {
        end();
    }
    uint8_t index = _want_index;
    const ch32rv_route_t *route = _want;
    if (!route) {
        /* No pins named: the fallback, this name's row on its default (or
         * fixed) pins. */
        if (WIRE_COUNT == 0) {
            log_e("Wire%s: every I2C is Disabled in the board menu", ch32rv_log_suffix(_number));
            return;            /* every I2C is Disable on this board */
        }
        index = _number;
        route = &wires[WIRE_COUNT == 1 ? 0 : index].def;
        if (route->pins[0] == CH32RV_ROUTE_NO_PIN) {
            log_e("Wire%s: no default pins on this part; name them with setPins()", ch32rv_log_suffix(_number));
            return;            /* no default route: pins have to be named */
        }
    }
    if (WIRE_COUNT == 1) {
        index = 0;             /* the only instance: lets the table fold to constants */
    }
    if (owner[index] && owner[index] != this) {
        log_e("Wire%s: that I2C is already used by another Wire instance", ch32rv_log_suffix(_number));
        return;
    }
    const WireDesc &d = wires[index];
    owner[index] = this;
    _slot = (uint8_t)(index + 1);
    _base = d.base;
    _scl_pin = route->pins[0];
    _sda_pin = route->pins[1];
#ifdef CH32RV_BOARD_WIRE_TAKES_DEBUG_PINS
    if (debug_locked(_scl_pin) || debug_locked(_sda_pin)) {
        ch32rv_release_debug_pins();   /* until reset: no probe attaches to this sketch from here on */
    }
#endif

    ch32rv_clock_enable_at(d.clken_addr, d.clken_mask);
    ch32rv_clock_enable(AFIO);
    /* Written every time, default route included - see HardwareSerial::begin
     * for why "leave the field alone" is the wrong default. */
    if (d.remap_mask) {
        CH32RV_AFIO_PCFR1 = (CH32RV_AFIO_PCFR1 & ~d.remap_mask) | route->value;
    }
    if (d.remap2_mask) {
        CH32RV_AFIO_PCFR2 = (CH32RV_AFIO_PCFR2 & ~d.remap2_mask) | route->value2;
    }
    ch32rv_pin_set_af(_scl_pin, route->value);
    ch32rv_pin_set_af(_sda_pin, route->value);

    /* Open drain, because that is what the bus is: both lines are pulled up
     * externally and every device only ever pulls them down. */
    const uint8_t scl_port = (uint8_t)CH32RV_PIN_PORT(_scl_pin);
    const uint8_t sda_port = (uint8_t)CH32RV_PIN_PORT(_sda_pin);
    ch32rv_gpio_clock_enable(scl_port);
    ch32rv_gpio_clock_enable(sda_port);
    ch32rv_gpio_set_config(scl_port, (uint8_t)CH32RV_PIN_BIT(_scl_pin),
                         CH32RV_GPIO_CFG_AF_OD_50M);
    ch32rv_gpio_set_config(sda_port, (uint8_t)CH32RV_PIN_BIT(_sda_pin),
                         CH32RV_GPIO_CFG_AF_OD_50M);

    /* SWRST is the only way back from a transfer that was interrupted with the
     * bus held: BUSY is otherwise latched and every later transfer fails. */
    CH32RV_I2C_CTLR1(_base) = CH32RV_I2C_CTLR1_SWRST;
    CH32RV_I2C_CTLR1(_base) = 0;

    _started = true;
    _needs_recovery = false;
    _held = false;
    _restart_armed = false;
    apply_clock();
}

/* begin(address)'s second half, after the controller's bring-up (pins,
 * reset, FREQ, which the target needs too: it times its own SCL stretching
 * from it): the own address and the interrupt machinery. begin(address)
 * itself is WireTarget.cpp's, so that nothing here names the vectors. */
void CH32RVTwoWire::targetStart(uint16_t address)
{
    _own = address;
    _rx_len = 0;
    _rx_read = 0;
    _tx_len = 0;
    _tx_sent = 0;
    _slave_receiving = false;
    _slave = true;
    CH32RV_I2C_CTLR2(_base) |= CH32RV_I2C_CTLR2_ITEVTEN | CH32RV_I2C_CTLR2_ITBUFEN |
                             CH32RV_I2C_CTLR2_ITERREN;
    ch32rv_irq_enable(wires[index_of(_slot)].ev_irqn);
    ch32rv_irq_enable(wires[index_of(_slot)].er_irqn);
    targetRegs();
}

void CH32RVTwoWire::end()
{
    if (!_slot) {
        _started = false;
        return;
    }
    const WireDesc &d = wires[index_of(_slot)];
    if (_slave) {
        ch32rv_irq_disable(d.ev_irqn);
        ch32rv_irq_disable(d.er_irqn);
        CH32RV_I2C_CTLR2(_base) &= (uint16_t)~(CH32RV_I2C_CTLR2_ITEVTEN |
                                             CH32RV_I2C_CTLR2_ITBUFEN |
                                             CH32RV_I2C_CTLR2_ITERREN);
        _slave = false;
        _slave_receiving = false;
    }
    CH32RV_I2C_CTLR1(_base) = 0;
    ch32rv_clock_disable_at(d.clken_addr, d.clken_mask);
    owner[index_of(_slot)] = nullptr;
    _slot = 0;
    _started = false;
    _transmitting = false;
    _tx_len = 0;
    _rx_len = 0;
    _rx_read = 0;
}

__attribute__((noinline)) bool CH32RVTwoWire::setClock(uint32_t freq)
{
    /* The slowest standard-mode clock: CCR's 12 bits, PCLK / (2 x 4095) (about
     * 12 kHz with a 100 MHz I2C clock, 2.9 kHz at 24 MHz). Slower would run at
     * that, faster than asked: refused, as 0 is. */
    if (freq == 0 || freq < (CH32RV_I2C_PCLK1 + 2u * CH32RV_I2C_CKCFGR_CCR_MASK - 1u) / (2u * CH32RV_I2C_CKCFGR_CCR_MASK)) {
        log_e("Wire%s: %lu Hz is below the slowest clock (%lu Hz)", ch32rv_log_suffix(_number), (unsigned long)freq,
              (unsigned long)((CH32RV_I2C_PCLK1 + 2u * CH32RV_I2C_CKCFGR_CCR_MASK - 1u) / (2u * CH32RV_I2C_CKCFGR_CCR_MASK)));
        return false;
    }
    _clock_hz = freq;
    if (!_started) {
        return true;                   /* begin() applies it */
    }
    /* The controller takes the new clock at its next transfer, from a reset
     * peripheral (recover()). Switching PE off and on in place left the next
     * START unanswered - endTransmission() 5 once, then recover() and right
     * again (X035 / V205 / V203 at 100 -> 20 kHz, 2026-11-14). A bus held
     * for a repeated START is let go: that transfer starts afresh. A target
     * only times its stretching from FREQ, which the clock does not change;
     * its reset waits for the bus to be free (claim()). */
    _needs_recovery = true;
    return true;
}

__attribute__((noinline)) void CH32RVTwoWire::apply_clock(void)
{
    /* FREQ and CCR may only be written while the peripheral is disabled. */
    CH32RV_I2C_CTLR1(_base) &= (uint16_t)~CH32RV_I2C_CTLR1_PE;

    const uint32_t pclk_mhz = CH32RV_I2C_PCLK1 / 1000000u;
    const uint32_t mhz = pclk_mhz > CH32RV_I2C_FREQ_MAX_MHZ ? CH32RV_I2C_FREQ_MAX_MHZ : pclk_mhz;
    /* The interrupt enables above FREQ are the target's: kept. */
    CH32RV_I2C_CTLR2(_base) = (uint16_t)((CH32RV_I2C_CTLR2(_base) & ~CH32RV_I2C_CTLR2_FREQ_MASK) |
                                         (mhz & CH32RV_I2C_CTLR2_FREQ_MASK));

    uint32_t ccr;
    if (_clock_hz <= 100000u) {
        /* Standard mode: the low and high halves of SCL are equal, so one
         * period is 2 x CCR peripheral clocks. */
        /* Rounded up: the clock asked is a limit, and a CCR rounded down runs
         * faster than it. */
        ccr = (CH32RV_I2C_PCLK1 + 2u * _clock_hz - 1u) / (2u * _clock_hz);
        if (ccr < 4u) {
            ccr = 4u;
        }
        /* setClock() refuses a clock slower than the 12-bit CCR holds; kept
         * against the masked value wrapping round to a faster clock (10 kHz
         * ran at 55 kHz on the H417 before, 2026-11-14). */
        if (ccr > CH32RV_I2C_CKCFGR_CCR_MASK) {
            ccr = CH32RV_I2C_CKCFGR_CCR_MASK;
        }
        CH32RV_I2C_CKCFGR(_base) = (uint16_t)(ccr & CH32RV_I2C_CKCFGR_CCR_MASK);
#if CH32RV_I2C_HAS_RTR
        CH32RV_I2C_RTR(_base) = (uint16_t)(mhz + 1u);
#endif
    } else {
        /* Fast mode with the 2:1 duty cycle: 3 x CCR per period. */
        /* Rounded up, as above. From PCLK / 3 on, CCR 1 - the fastest the
         * peripheral makes (and 3 x the clock would overflow on the way). */
        ccr = _clock_hz >= CH32RV_I2C_PCLK1 / 3u ? 1u
                                                  : (CH32RV_I2C_PCLK1 + 3u * _clock_hz - 1u) / (3u * _clock_hz);
        if (ccr < 1u) {
            ccr = 1u;
        }
        if (ccr > CH32RV_I2C_CKCFGR_CCR_MASK) {
            ccr = CH32RV_I2C_CKCFGR_CCR_MASK;
        }
        CH32RV_I2C_CKCFGR(_base) = (uint16_t)(CH32RV_I2C_CKCFGR_FS |
                                            (ccr & CH32RV_I2C_CKCFGR_CCR_MASK));
#if CH32RV_I2C_HAS_RTR
        CH32RV_I2C_RTR(_base) = (uint16_t)((mhz * 300u) / 1000u + 1u);
#endif
    }

    CH32RV_I2C_CTLR1(_base) |= CH32RV_I2C_CTLR1_PE;
}

/* A transfer that ended badly (anything but a NACK) resets the peripheral at
 * once, so the bus is let go now: deferred to the next transfer, a timed-out
 * one left SCL low until then (3.4 MHz asked on V203 / V205 / H417, the next
 * test's lines starting low, 2026-11-14). */
void CH32RVTwoWire::release_bus(void)
{
    if (_needs_recovery) {
        recover();
    }
}

/* Full re-initialisation. Cheap, and the only reliable way out of a latched
 * BUSY - which is exactly the state a sketch reaches by resetting the MCU in
 * the middle of a transfer. A target gets its address back; its interrupt
 * enables are claim()'s and release_target()'s. */
void CH32RVTwoWire::reset(void)
{
    CH32RV_I2C_CTLR1(_base) = CH32RV_I2C_CTLR1_SWRST;
    CH32RV_I2C_CTLR1(_base) = 0;
    _needs_recovery = false;
    _restart_armed = false;            /* the reset dropped an armed START */
    apply_clock();
    if (_slave) {
        targetRegs();
    }
}

void CH32RVTwoWire::recover(void)
{
    reset();
    /* A target cut off in the middle of a byte it was sending keeps a 0 bit on
     * SDA, waiting for the clock that never comes: the reset peripheral then
     * sees the bus busy and every START times out (5 until a reset of the
     * target; H417 against the OEP probe's target after a read gone wrong,
     * 2026-11-14). Clock it out and end with a STOP, as the I2C specification's
     * bus clear does. */
    if (!ch32rv_gpio_read((uint8_t)CH32RV_PIN_PORT(_sda_pin), (uint8_t)CH32RV_PIN_BIT(_sda_pin)) &&
        ch32rv_gpio_read((uint8_t)CH32RV_PIN_PORT(_scl_pin), (uint8_t)CH32RV_PIN_BIT(_scl_pin))) {
        clearBus();
    }
}

/* BUSY latched with the bus free: a falling SDA while SCL was high - the
 * lines settling after begin(), a pull-up that came later, a glitch - reads
 * as a START from someone else, and with no STOP after it BUSY stays set and
 * our START waits for a bus that never frees (5 after the timeout; the first
 * transfer on an OEP bench whose probe pulls the lines up after the DUT has
 * begun, CH32V003, 2026-11-06). Not ours (MSL clear) and both lines high: no
 * transfer is on, so start from a reset peripheral. Both high for 100 us
 * (a 10 kHz clock's period): another controller's transfer on a
 * multi-controller bus has both lines high only for the high half of a 1 bit,
 * and it must not be taken for a stale BUSY. */
bool CH32RVTwoWire::bus_stale(void) const
{
    if ((CH32RV_I2C_STAR2(_base) & (CH32RV_I2C_STAR2_BUSY | CH32RV_I2C_STAR2_MSL)) !=
        CH32RV_I2C_STAR2_BUSY) {
        return false;
    }
    const uint32_t t0 = micros();
    do {
        if (!ch32rv_gpio_read((uint8_t)CH32RV_PIN_PORT(_scl_pin), (uint8_t)CH32RV_PIN_BIT(_scl_pin)) ||
            !ch32rv_gpio_read((uint8_t)CH32RV_PIN_PORT(_sda_pin), (uint8_t)CH32RV_PIN_BIT(_sda_pin))) {
            return false;
        }
    } while (micros() - t0 < 100u);
    return true;
}

/* Before a controller transfer: a peripheral marked for it is reset, or a
 * stale BUSY cleared; then a target waits for the bus to be free, with its
 * interrupts on so a transfer to it goes on being answered, and turns them
 * off for this one (targetClaim()). false when the bus did not come free
 * within the timeout. */
bool CH32RVTwoWire::claim(void)
{
    const bool held = _held;
    _held = false;
    if (_needs_recovery || (!held && bus_stale())) {
        recover();
    }
    return held || !_slave || targetClaim();
}

/* After one: a target listens again, unless the bus is still ours (a
 * transfer ended without a STOP, its next one to come). */
void CH32RVTwoWire::release_target(void)
{
    if (_slave && !_held) {
        targetRelease();
    }
}

bool CH32RVTwoWire::start(uint16_t address, bool read)
{
    clear_errors(_base);
    if (!_restart_armed) {
        CH32RV_I2C_CTLR1(_base) |= CH32RV_I2C_CTLR1_START;
    }
    _restart_armed = false;
    /* ADDR before SB: another controller's START came first and addressed
     * this bus as a target (fail() takes it as the bus lost). */
    if (!wait_flag1(CH32RV_I2C_STAR1_SB | CH32RV_I2C_STAR1_ADDR, true) ||
        !(CH32RV_I2C_STAR1(_base) & CH32RV_I2C_STAR1_SB)) {
        return false;
    }
    /* A 10-bit address: Wire10Bit.cpp, there when the sketch named WIRE_10BIT. */
    if ((address & CH32RV_WIRE_10BIT_BIT) && wire_start10) {
        return wire_start10(*this, address, read);
    }
    /* DATAR takes the low 8 bits: a 7-bit address shifted, its R/W bit. */
    CH32RV_I2C_DATAR(_base) = (uint16_t)((address << 1) | (read ? 1u : 0u));
    return wait_flag1(CH32RV_I2C_STAR1_ADDR, true);
}

void CH32RVTwoWire::stop(void)
{
    CH32RV_I2C_CTLR1(_base) |= CH32RV_I2C_CTLR1_STOP;
}

/* A controller transfer that went wrong, as endTransmission() reports it: a
 * NACK (AF) is nack_code and leaves the peripheral as it is; another
 * controller (ARLO: lost arbitration, the peripheral has let the lines go and
 * is a target now; BERR: their START or STOP in the middle of ours; ADDR
 * before our SB: theirs came first and addressed this bus) is LOST, our START
 * withdrawn and the transfer to be tried again once the bus is free; anything
 * else (a timeout) is 5, and the peripheral is reset now. */
uint8_t CH32RVTwoWire::fail(uint8_t nack_code)
{
    const uint16_t s1 = CH32RV_I2C_STAR1(_base);
    clear_errors(_base);
    if (s1 & (CH32RV_I2C_STAR1_ARLO | CH32RV_I2C_STAR1_BERR | CH32RV_I2C_STAR1_ADDR)) {
        CH32RV_I2C_CTLR1(_base) &= (uint16_t)~(CH32RV_I2C_CTLR1_START | CH32RV_I2C_CTLR1_STOP);
        /* After a misplaced START / STOP the peripheral may still think it is
         * the controller: reset before the next try (claim()). */
        _needs_recovery = (s1 & CH32RV_I2C_STAR1_BERR) != 0;
        return LOST;
    }
    /* AF here is the ordinary "nothing at that address" case. */
    const bool nack = (s1 & CH32RV_I2C_STAR1_AF) != 0;
    stop();
    _needs_recovery = !nack;
    release_bus();
    if (nack) {
        /* Verbose only: a scan meets this at every empty address. */
        log_v("Wire%s: NACK (%s)", ch32rv_log_suffix(_number), nack_code == 2 ? "no device at the address" : "data refused");
    } else {
        log_w("Wire%s: transfer failed (STAR1 0x%04x%s)", ch32rv_log_suffix(_number), (unsigned)s1,
              s1 ? "" : ": timed out - pull-ups on SDA / SCL?");
    }
    return nack ? nack_code : 5;
}

uint8_t CH32RVTwoWire::transmit(bool stopBit)
{
    for (uint8_t tries = 0;; tries++) {
        if (!claim()) {
            log_w("Wire%s: the bus is busy (SDA or SCL held low?)", ch32rv_log_suffix(_number));
            return 5;
        }
        const uint8_t rc = transmit_once(stopBit);
        release_target();
        if (rc != LOST) {
            return rc;
        }
        if (tries == CH32RV_WIRE_ARBITRATION_RETRIES) {
            log_w("Wire%s: arbitration lost %u times", ch32rv_log_suffix(_number), (unsigned)tries + 1u);
            return 4;
        }
    }
}

uint8_t CH32RVTwoWire::transmit_once(bool stopBit)
{
    if (!start(_address, false)) {
        return fail(2);
    }
    clear_addr(_base);

    for (uint8_t i = 0; i < _tx_len; i++) {
        if (!wait_flag1(CH32RV_I2C_STAR1_TXE, true)) {
            return fail(3);
        }
        CH32RV_I2C_DATAR(_base) = _tx[i];
    }
    /* BTF rather than TXE: TXE only says the shift register took the byte,
     * and stopping there truncates the last one on the wire. With no byte (a
     * scan, waiting for an EEPROM's write) the address's ACK was all of it,
     * and BTF never comes. */
    if (_tx_len && !wait_flag1(CH32RV_I2C_STAR1_BTF, true)) {
        return fail(3);
    }

    if (stopBit) {
        stop();
    }
    _held = !stopBit;
    return 0;
}

size_t CH32RVTwoWire::receive(uint16_t address, size_t len, bool stopBit)
{
    for (uint8_t tries = 0;; tries++) {
        if (!claim()) {
            return 0;
        }
        const int got = receive_once(address, len, stopBit);
        release_target();
        if (got >= 0) {
            return (size_t)got;
        }
        if (tries == CH32RV_WIRE_ARBITRATION_RETRIES) {
            return 0;
        }
    }
}

/* -1: the bus was lost to another controller (fail()'s LOST). */
int CH32RVTwoWire::receive_once(uint16_t address, size_t len, bool stopBit)
{
    /* ACK set before the START: a read of 2 or more needs it at the address
     * (with ACK clear at ADDR, the first byte went out NACKed - a reset of the
     * peripheral, begin() or a recovery, clears ACK with PE; 2026-11-17), and a
     * target answers its own address while the START waits for the bus. A read
     * of 1 clears it at ADDR, before ADDR is cleared - the peripheral decides
     * the first byte's acknowledge then. */
    CH32RV_I2C_CTLR1(_base) |= CH32RV_I2C_CTLR1_ACK;
    if (!start(address, true)) {
        return fail(2) == LOST ? -1 : 0;
    }

    size_t got = 0;
    if (len == 1) {
        CH32RV_I2C_CTLR1(_base) &= (uint16_t)~CH32RV_I2C_CTLR1_ACK;
        {
            NoIrq lock;
            clear_addr(_base);
            end_read(_base, stopBit);
        }
        if (wait_flag1(CH32RV_I2C_STAR1_RXNE, true)) {
            _rx[got++] = (uint8_t)CH32RV_I2C_DATAR(_base);
        }
    } else if (len == 2) {
        /* POS makes ACK apply to the byte after next, which is what lets both
         * bytes be read out of DR and the shift register at once - the only
         * way to NACK the second byte without also NACKing the first. */
        CH32RV_I2C_CTLR1(_base) |= CH32RV_I2C_CTLR1_POS;
        CH32RV_I2C_CTLR1(_base) &= (uint16_t)~CH32RV_I2C_CTLR1_ACK;
        {
            NoIrq lock;
            clear_addr(_base);
        }
        if (wait_flag1(CH32RV_I2C_STAR1_BTF, true)) {
            {
                NoIrq lock;
                end_read(_base, stopBit);
                _rx[got++] = (uint8_t)CH32RV_I2C_DATAR(_base);
            }
            /* The second byte moves from the shift register into DR after the first is read: on H417 (its I2C on
             * HCLK) reading DR straight again gave the first byte twice (08 f4 read as 08 08, 2026-12-02). */
            if (wait_flag1(CH32RV_I2C_STAR1_RXNE, true)) {
                _rx[got++] = (uint8_t)CH32RV_I2C_DATAR(_base);
            }
        }
        CH32RV_I2C_CTLR1(_base) &= (uint16_t)~CH32RV_I2C_CTLR1_POS;
    } else {
        clear_addr(_base);
        while (len - got > 3) {
            if (!wait_flag1(CH32RV_I2C_STAR1_RXNE, true)) {
                break;
            }
            _rx[got++] = (uint8_t)CH32RV_I2C_DATAR(_base);
        }
        /* Last three: with two bytes still in DR and the shift register, the
         * NACK has to be armed before the third one is clocked in. */
        if (len - got == 3 && wait_flag1(CH32RV_I2C_STAR1_BTF, true)) {
            CH32RV_I2C_CTLR1(_base) &= (uint16_t)~CH32RV_I2C_CTLR1_ACK;
            {
                NoIrq lock;
                _rx[got++] = (uint8_t)CH32RV_I2C_DATAR(_base);
                end_read(_base, stopBit);
            }
            _rx[got++] = (uint8_t)CH32RV_I2C_DATAR(_base);
            if (wait_flag1(CH32RV_I2C_STAR1_RXNE, true)) {
                _rx[got++] = (uint8_t)CH32RV_I2C_DATAR(_base);
            }
        }
    }

    if (got != len) {
        clear_errors(_base);
        stop();
        _needs_recovery = true;
        release_bus();
    }

    CH32RV_I2C_CTLR1(_base) |= CH32RV_I2C_CTLR1_ACK;
    _held = !stopBit && got == len;
    _restart_armed = _held;
    return (int)got;
}

void CH32RVTwoWire::onReceive(void (*callback)(int))
{
    _on_receive = callback;
}

void CH32RVTwoWire::onRequest(void (*callback)(void))
{
    _on_request = callback;
}

/* ------------------------------------------------------- slave handlers */

namespace {
/* What a target's onRequest() wrote, one per I2C, apart from _tx (which the
 * controller's messages use): only the handler below names it, so only a
 * sketch with a target has it. */
struct Reply {
    uint8_t data[CH32RV_WIRE_BUFFER_SIZE];
    uint8_t len;
};
Reply replies[WIRE_COUNT > 0 ? WIRE_COUNT : 1];

void exchange(uint8_t *a, uint8_t *b)
{
    for (uint8_t i = 0; i < CH32RV_WIRE_BUFFER_SIZE; i++) {
        const uint8_t t = a[i];
        a[i] = b[i];
        b[i] = t;
    }
}
}  // namespace

void CH32RVTwoWire::ev_irq(void)
{
    if (!_slave) {
        /* The master paths run with the interrupt enables off and end()
         * disables the vector, so this only catches a straggler that was
         * already pended when end() ran. Nothing to do for it. */
        return;
    }
    const uint16_t s1 = CH32RV_I2C_STAR1(_base);

    if (s1 & CH32RV_I2C_STAR1_ADDR) {
        /* The last byte of a write can still be waiting when a repeated START
         * turns the transfer around: take it first, so it is in the message
         * onReceive() gets. */
        if (s1 & CH32RV_I2C_STAR1_RXNE) {
            const uint8_t data = (uint8_t)CH32RV_I2C_DATAR(_base);
            if (_rx_len < CH32RV_WIRE_BUFFER_SIZE) {
                _rx[_rx_len] = data;
                _rx_len = (uint8_t)(_rx_len + 1u);
            }
        }
        /* Reading STAR2 after STAR1 is what clears ADDR, and TRA in it says
         * which way this transfer goes. The peripheral stretches SCL until
         * ADDR is cleared, so the callbacks below run with the master held. */
        const uint16_t s2 = CH32RV_I2C_STAR2(_base);
        if (s2 & CH32RV_I2C_STAR2_TRA) {
            /* Write, repeated START, read - a register read: onReceive() gets
             * the written bytes (the register number) before onRequest()
             * answers, as AVR's twi does. */
            /* (A 10-bit read is a write of the address alone, turned round:
             * that is addressing, not a message - no onReceive(0) for it.) */
            if (_slave_receiving) {
                _slave_receiving = false;
                if (_on_receive && (_rx_len || !(_own & CH32RV_WIRE_10BIT_BIT))) {
                    _on_receive((int)_rx_len);
                }
            }
            /* onRequest() write()s into _tx, where the sketch may be building
             * a message of its own as the controller: that is put aside
             * whole, the reply taken into this bus's reply buffer, and the
             * message put back - a swap of the whole buffer, so even a byte
             * write() stored just before this interrupt, with its count not
             * yet raised, comes back. */
            Reply &reply = replies[index_of(_slot)];
            const uint8_t kept_len = _tx_len;
            const bool kept_overflow = _tx_overflow;
            exchange(_tx, reply.data);
            _tx_len = 0;
            if (_on_request) {
                _slave_replying = true;
                _on_request();
                _slave_replying = false;
            }
            reply.len = _tx_len;
            exchange(_tx, reply.data);
            _tx_len = kept_len;
            _tx_overflow = kept_overflow;
            _tx_sent = 0;
        } else {
            _rx_len = 0;
            _rx_read = 0;
            _slave_receiving = true;
        }
        return;
    }
    if (s1 & CH32RV_I2C_STAR1_RXNE) {
        const uint8_t data = (uint8_t)CH32RV_I2C_DATAR(_base);
        if (_rx_len < CH32RV_WIRE_BUFFER_SIZE) {
            _rx[_rx_len] = data;
            _rx_len = (uint8_t)(_rx_len + 1u);
        }
        /* else: head kept, tail dropped, the way AVR's twi does. */
    }
    if (s1 & CH32RV_I2C_STAR1_TXE) {
        /* Past what onRequest() provided, 0xFF: the value a released bus
         * reads as, so an over-reading master sees "nothing", not echoes. */
        const Reply &reply = replies[index_of(_slot)];
        CH32RV_I2C_DATAR(_base) =
            _tx_sent < reply.len ? reply.data[_tx_sent++] : (uint16_t)0xFFu;
    }
    if (s1 & CH32RV_I2C_STAR1_STOPF) {
        /* Cleared by the STAR1 read above plus a CTLR1 write; re-arming ACK
         * is that write, and the next address match needs it anyway. */
        CH32RV_I2C_CTLR1(_base) |= CH32RV_I2C_CTLR1_ACK;
        /* Only a write ends in onReceive(); a read ends here too, and AVR
         * does not call it then. */
        if (_slave_receiving) {
            _slave_receiving = false;
            if (_on_receive) {
                _on_receive((int)_rx_len);
            }
        }
    }
}

void CH32RVTwoWire::er_irq(void)
{
    /* AF here is not an error: it is how a slave transmitter learns the
     * master has read enough - the last byte was NACKed. The others are bus
     * faults. All are write-zero-to-clear, and after any of them the ACK bit
     * has to be re-armed or the next address match goes unanswered. */
    clear_errors(_base);
    CH32RV_I2C_CTLR1(_base) |= CH32RV_I2C_CTLR1_ACK;
}






/* --------------------------------------------------------------- routes */
bool CH32RVTwoWire::setRoute(uint8_t route)
{
    if (WIRE_COUNT == 0) {
        log_e("Wire%s: every I2C is Disabled in the board menu", ch32rv_log_suffix(_number));
        return false;
    }
    const RouteSet &set = route_sets[WIRE_COUNT == 1 ? 0 : _number];
    const int r = ch32rv_route_find(set.rows, set.count, route);
    if (r < 0) {
        log_e("Wire%s: no route %u", ch32rv_log_suffix(_number), (unsigned)route);
        return false;
    }
    return setPins(set.rows[r].pins[1], set.rows[r].pins[0]);
}

bool CH32RVTwoWire::setPins(int sda, int scl)
{
    if (sda < 0 || scl < 0 || sda > 0xFE || scl > 0xFE) {
        log_e("Wire%s: SDA %d / SCL %d is not a pin", ch32rv_log_suffix(_number), sda, scl);
        return false;
    }
#ifndef CH32RV_BOARD_WIRE_TAKES_DEBUG_PINS
    if (debug_locked(sda) || debug_locked(scl)) {
        log_e("Wire%s: %s is a debug pad; call CH32RV.releaseDebugPins() first", ch32rv_log_suffix(_number),
              digitalPinToName(debug_locked(sda) ? sda : scl));
        return false;
    }
#endif
    const Found f = find_route(_number, (uint8_t)CH32RV_PIN_RESOLVE(scl),
                               (uint8_t)CH32RV_PIN_RESOLVE(sda), this);
    if (f.index < 0) {
        log_e("Wire%s: no I2C route for SDA %s / SCL %s (or it is Disabled in the board menu)", ch32rv_log_suffix(_number),
              digitalPinToName(sda), digitalPinToName(scl));
        return false;
    }
    _want = f.row;
    _want_index = (uint8_t)f.index;
    if (_started) {
        const uint8_t old_scl = _scl_pin, old_sda = _sda_pin;
        end();
        release_pin(old_scl);
        release_pin(old_sda);
        begin();
    }
    return true;
}

/* ------------------------------------------------------- bus clear */
/* Release a line: input with the internal pull-up, so the bus's own pull-ups
 * (or, with none - as on the OEP fixture - the internal one) bring it high,
 * and a device holding it low is never fought. A line is only ever driven low. */
static void line_release(uint8_t pin) { pinMode(pin, INPUT_PULLUP); }
static void line_low(uint8_t pin)
{
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
}

/* Release SCL and wait for it to read high: a slave may stretch the clock. */
static bool scl_release(uint8_t scl)
{
    line_release(scl);
    const uint32_t t0 = micros();
    while (digitalRead(scl) == LOW) {
        if ((uint32_t)(micros() - t0) >= CH32RV_WIRE_CLEAR_STRETCH_US) {
            return false;
        }
    }
    return true;
}

bool CH32RVTwoWire::clearBus(void)
{
    const bool was_started = _started;
    const bool was_slave = _slave;
    const uint16_t own = _own;
    if (was_started) {
        end();                    /* the peripheral must not watch while we clock */
    }
    const uint8_t scl = _scl_pin;
    const uint8_t sda = _sda_pin;
    /* Half periods of the clock asked, 5 us (100 kHz, which every slave
     * accepts) at the shortest: the bus clear is never faster than
     * setClock(). */
    const uint32_t half_us = _clock_hz < 100000u ? (500000u + _clock_hz - 1u) / _clock_hz : 5u;
    line_release(sda);
    bool scl_free = scl_release(scl);
    delayMicroseconds(half_us);

    /* The slave shifts out the rest of the byte it was sending, sees no ACK,
     * and lets go; nine pulses cover eight bits and the ACK slot. */
    for (uint8_t pulses = 0; scl_free && pulses < 9 && digitalRead(sda) == LOW; pulses++) {
        line_low(scl);
        delayMicroseconds(half_us);
        scl_free = scl_release(scl);
        delayMicroseconds(half_us);
    }

    /* STOP: SDA rises while SCL is high, which ends whatever transfer any
     * device still thinks it is in. */
    line_low(scl);
    delayMicroseconds(half_us / 2u);
    line_low(sda);
    delayMicroseconds(half_us - half_us / 2u);
    scl_free = scl_release(scl) && scl_free;
    delayMicroseconds(half_us);
    line_release(sda);
    delayMicroseconds(half_us);

    const bool free = scl_free && digitalRead(sda) == HIGH && digitalRead(scl) == HIGH;
    if (was_started) {
        /* As it was. A bus that was a target came from begin(address), which
         * linked the interrupt handling and the target's registers
         * (targetRegs(), weak here, so a controller-only sketch carries
         * neither). */
        begin();
        if (was_slave && _slot) {
            targetStart(own);
        }
    }
    return free;
}

/* ------------------------------------------------------- interrupts */
namespace arduino {
struct CH32RVWireIrq {
    static void ev(CH32RVTwoWire *bus) { bus->ev_irq(); }
    static void er(CH32RVTwoWire *bus) { bus->er_irq(); }
};
}  // namespace arduino

/* Called by the vectors in WireIrq.cpp, which only a target links. */
void ch32rv_wire_dispatch(uint32_t cause)
{
    const uint8_t irqn = (uint8_t)(cause & 0xFFFu);
    for (uint8_t i = 0; i < WIRE_COUNT; i++) {
        if (!owner[i]) {
            continue;
        }
        if (wires[i].ev_irqn == irqn) {
            CH32RVWireIrq::ev(owner[i]);
            return;
        }
        if (wires[i].er_irqn == irqn) {
            CH32RVWireIrq::er(owner[i]);
            return;
        }
    }
}
