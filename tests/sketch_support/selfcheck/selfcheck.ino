/* Checks with no wiring at all (tests/instrumented/selfcheck): the sketch
 * looks at itself - its clock registers, the time its own transfers take,
 * its USARTs' receivers fed from their own RX pads, the ADC's internal
 * reference. What
 * only the outside can tell (which pad a signal leaves on, its levels, a
 * partner) stays with the wired cases. Console on CONSOLE (bench_console.h):
 *
 *   ready <nonce>             READY <nonce> <build id>
 *   clocks                    CLOCKS <F_CPU> <HCLK> <PCLK1> <PCLK2> <CFGR0 hex> <PCLK2 from CFGR0, or 0>
 *                             <PCLK1 from CFGR0, or 0>
 *   source                    SOURCE <Clock Source asked: 1 HSE, 0 HSI or no menu> <running on HSE: 1 / 0>
 *                             <the setting has a PLL: 1 / 0> <RCC_CFGR0's SWS> <RCC_CTLR's HSERDY>
 *   ports                     PORTS <count>: the HardwareSerial objects (Serial, Serial1, ...)
 *   tx <k> <baud> <n>         port k sends n bytes: TX <USARTn> <sent> <microseconds to the last stop bit> <BRR>
 *   rx <k> <n>                port k at 9600 receives n bytes the sketch sends on its RX pad (made an output):
 *                             RX <USARTn> <received> <matching> <takeErrors()>, or RX <USARTn> HELD
 *                             either: <USARTn or 0> CLOSED when begin() or the default route refused
 *   spi <hz> <n>              SPI (the library's default instance), n bytes at hz, MISO left as it is:
 *                             SPI <SPIn> <microseconds> <BR field>, or SPI 0 NONE
 *   allpins                   ALLPINS <pin> ...: every pad the part bonds
 *   rxpin <k>                 RXPIN <USARTn> <its default RX pin or -1>
 *   gpio <pin>                GPIO <pin> <read at HIGH> <read at LOW> <RISING count> <FALLING count>
 *                             <CHANGE count> <read with INPUT_PULLUP> <read with INPUT_PULLDOWN>
 *                             (five pulses written on the output for each interrupt mode), or
 *                             GPIO <pin> HELD <level> when the pulls do not move it (never driven)
 *   pwm <pin> <duty> <hz>     analogWrite(pin, duty) at hz, the pad read for 50 ms:
 *                             PWM <pin> <timer> <channel> <rising edges> <samples at 1> <samples>,
 *                             PWM <pin> NONE (no timer channel, or a DAC pad) or PWM <pin> HELD (never driven)
 *   pwmway <pin> <n> <duty> <hz>  the same on the pad's n-th way to a timer (remapped routes, CHxN, every timer):
 *                             PWMWAY <pin> <timer> <channel> <1: CHxN> <route> <rising edges> <samples at 1> <samples>,
 *                             PWMWAY <pin> NONE (past the last way) or PWMWAY <pin> HELD
 *   time                      TIME <millis()> <micros()>, read together, then SysTick CTLR and its counter
 *                             twice a moment apart (hex)
 *   vref                      VREF <analogReadVref()> <full scale> <CH32RV.getVddMillivolts()>,
 *                             or VREF -1 0 0 without an ADC */
#include <Arduino.h>
#include <CH32RV.h>
#include "bench_console.h"
#include <stdlib.h>
#include <string.h>
#include <SPI.h>
/* A hardware SPI as the bare name, as SPI.h declares it (none on CH32M030G8R7,
 * a SoftSPI when the board menu says Software). */
#if CH32RV_SPI_COUNT > 0 && !CH32RV_SPI_SOFT_N(CH32RV_SPI_ROW0_N)
#define SELFCHECK_SPI 1
#endif
#include "internal/ch32rv_registers.h"
#include "internal/ch32rv_pwm.h"
#include "internal/ch32rv_timer_internal.h"
#include "internal/ch32rv_rtc.h"
#include "internal/ch32rv_irq.h"

/* What pwm_read() saw; before the first function, for the prototypes Arduino adds. */
struct PwmRead {
    unsigned long edges, highs, samples;
};

/* hsical, rtccal and rtcout are built where there is an RTC: on V003 they
 * took the build past its 16 KB (2026-11-21), and rtcsrc's NONE skips their
 * tests there before they are asked. */
#if defined(CH32RV_HAS_RTC)
/* HSI's error in ppm against the RTC's LSE, as CH32RV.calibrateHsi() measures it. */
static int32_t hsi_error(uint32_t ms)
{
    uint32_t irq = ch32rv_irq_save();
    const uint64_t l0 = ch32rv_rtc_lse_ticks();
    const uint32_t t0 = micros();
    ch32rv_irq_restore(irq);
    while (micros() - t0 < ms * 1000u) {
    }
    irq = ch32rv_irq_save();
    const uint64_t l1 = ch32rv_rtc_lse_ticks();
    const uint32_t t1 = micros();
    ch32rv_irq_restore(irq);
    const int64_t ticks = (int64_t)(l1 - l0);
    return ticks > 0 ? (int32_t)(((int64_t)(t1 - t0) * 32768 - ticks * 1000000) / ticks) : 0;
}
#endif

/* The commands' numbers: decimal, a leading '-' allowed. Not the C library's atoi / atol / strtoul, which bring
 * strtol and strtoul in (about 590 bytes): the CH32V003F4P6 build stopped fitting its 16 KB (2026-12-03). */
static long num(const char *p)
{
    const bool negative = *p == '-';
    p += negative;
    unsigned long v = 0;
    while (*p >= '0' && *p <= '9') {
        v = v * 10u + (unsigned long)(*p++ - '0');
    }
    return negative ? -(long)v : (long)v;
}

#ifndef BENCH_BUILD_ID
#error BENCH_BUILD_ID must identify this compilation
#endif

static char line[64];
static uint8_t used;

static arduino::CH32RVHardwareSerial *const ports[] = {
#if CH32RV_SERIAL_COUNT >= 1
    &Serial,
#endif
#if CH32RV_SERIAL_COUNT >= 2
    &Serial1,
#endif
#if CH32RV_SERIAL_COUNT >= 3
    &Serial2,
#endif
#if CH32RV_SERIAL_COUNT >= 4
    &Serial3,
#endif
#if CH32RV_SERIAL_COUNT >= 5
    &Serial4,
#endif
#if CH32RV_SERIAL_COUNT >= 6
    &Serial5,
#endif
#if CH32RV_SERIAL_COUNT >= 7
    &Serial6,
#endif
#if CH32RV_SERIAL_COUNT >= 8
    &Serial7,
#endif
#if CH32RV_SERIAL_COUNT >= 9
    &Serial8,
#endif
#if CH32RV_SERIAL_COUNT >= 10
    &Serial9,
#endif
    nullptr,
};
static const int PORT_COUNT = (int)(sizeof ports / sizeof ports[0]) - 1;

static uint32_t usart_base(uint8_t n)
{
    switch (n) {
#ifdef CH32RV_USART1_BASE
    case 1: return CH32RV_USART1_BASE;
#endif
#ifdef CH32RV_USART2_BASE
    case 2: return CH32RV_USART2_BASE;
#endif
#ifdef CH32RV_USART3_BASE
    case 3: return CH32RV_USART3_BASE;
#endif
#ifdef CH32RV_USART4_BASE
    case 4: return CH32RV_USART4_BASE;
#endif
#ifdef CH32RV_USART5_BASE
    case 5: return CH32RV_USART5_BASE;
#endif
#ifdef CH32RV_USART6_BASE
    case 6: return CH32RV_USART6_BASE;
#endif
#ifdef CH32RV_USART7_BASE
    case 7: return CH32RV_USART7_BASE;
#endif
#ifdef CH32RV_USART8_BASE
    case 8: return CH32RV_USART8_BASE;
#endif
    default: return 0;
    }
}

/* PCLK2 as RCC_CFGR0 says, on the families with the STM32F1-shaped PPRE2
 * field ([13:11]: 0xx /1, 1xx /2 << (x)); 0 elsewhere (not checked). */
static uint32_t pclk2_from_register(uint32_t cfgr0)
{
#if !CH32RV_HPRE_LINEAR && !defined(CH32RV_SERIES_CH32H417) && !defined(CH32RV_SERIES_CH32H416) && \
    !defined(CH32RV_SERIES_CH32H415)
    const uint32_t field = (cfgr0 >> 11) & 7u;
    const uint32_t div = field < 4u ? 1u : 2u << (field - 4u);
    return (uint32_t)CH32RV_HCLK_HZ / div;
#else
    (void)cfgr0;
    return 0;
#endif
}

/* The same for PCLK1 (PPRE1, [10:8]). */
static uint32_t pclk1_from_register(uint32_t cfgr0)
{
#if !CH32RV_HPRE_LINEAR && !defined(CH32RV_SERIES_CH32H417) && !defined(CH32RV_SERIES_CH32H416) && \
    !defined(CH32RV_SERIES_CH32H415)
    const uint32_t field = (cfgr0 >> 8) & 7u;
    const uint32_t div = field < 4u ? 1u : 2u << (field - 4u);
    return (uint32_t)CH32RV_HCLK_HZ / div;
#else
    (void)cfgr0;
    return 0;
#endif
}

static int rx_pin(uint8_t n)
{
    switch (n) {
#ifdef CH32RV_SERIAL1_RX
    case 1: return CH32RV_SERIAL1_RX;
#endif
#ifdef CH32RV_SERIAL2_RX
    case 2: return CH32RV_SERIAL2_RX;
#endif
#ifdef CH32RV_SERIAL3_RX
    case 3: return CH32RV_SERIAL3_RX;
#endif
#ifdef CH32RV_SERIAL4_RX
    case 4: return CH32RV_SERIAL4_RX;
#endif
#ifdef CH32RV_SERIAL5_RX
    case 5: return CH32RV_SERIAL5_RX;
#endif
#ifdef CH32RV_SERIAL6_RX
    case 6: return CH32RV_SERIAL6_RX;
#endif
#ifdef CH32RV_SERIAL7_RX
    case 7: return CH32RV_SERIAL7_RX;
#endif
#ifdef CH32RV_SERIAL8_RX
    case 8: return CH32RV_SERIAL8_RX;
#endif
    default: return -1;
    }
}

static uint8_t pattern(int i) { return (uint8_t)(0x55u ^ (uint8_t)(i * 37u)); }

/* The transmitter: n bytes at baud, timed to the end of the last stop bit
 * (flush() waits for TC), and the BRR begin() wrote. */
static void transmit(int k, unsigned long baud, int n)
{
    arduino::CH32RVHardwareSerial &port = *ports[k];
    port.begin(baud);
    const uint8_t number = port.peripheral();
    const uint32_t base = number ? usart_base(number) : 0;
    if (!port || !base) {
        port.end();
        CONSOLE.printf("TX %u CLOSED\r\n", number);
        return;
    }
    int sent = 0;
    const uint32_t t0 = micros();
    for (int i = 0; i < n; i++) {
        sent += (int)port.write(pattern(i));
    }
    port.flush();
    const uint32_t took = micros() - t0;
    const unsigned brr = CH32RV_USART_BRR(base);
    port.end();
    CONSOLE.printf("TX %u %d %lu %u\r\n", number, sent, (unsigned long)took, brr);
}

/* Whether something on the board holds the pad (a driver, a strong pull):
 * then it reads the same with the pull-up and the pull-down, and driving it
 * would fight that driver - such a pad is never made an output here. */
static bool held(pin_size_t p, int *up, int *down)
{
    pinMode(p, INPUT_PULLUP);
    delay(1);
    *up = digitalRead(p);
    pinMode(p, INPUT_PULLDOWN);
    delay(1);
    *down = digitalRead(p);
    pinMode(p, INPUT);
    return *up == *down;
}

/* Port k's USART and its default RX pin (begin() and end() to learn which). */
static void rx_pin_of(int k)
{
    arduino::CH32RVHardwareSerial &port = *ports[k];
    port.begin(9600);
    const uint8_t number = port.peripheral();
    port.end();
    CONSOLE.printf("RXPIN %u %d\r\n", number, number ? rx_pin(number) : -1);
}

/* The receiver: its RX pad made a GPIO output, which the USART still hears
 * (a pad's input path stays on in output mode), and n bytes sent on it from
 * here at 9600 baud, 8N1 - timed by micros() against the start of each byte.
 * Not on a pad the board holds (a WCH-Link's TX on USART1's RX). */
static void receive(int k, int n)
{
    arduino::CH32RVHardwareSerial &port = *ports[k];
    port.begin(9600);
    const uint8_t number = port.peripheral();
    const int pin = number ? rx_pin(number) : -1;
    if (!port || pin < 0) {
        port.end();
        CONSOLE.printf("RX %u CLOSED\r\n", number);
        return;
    }
    int up, down;
    if (held((pin_size_t)pin, &up, &down)) {
        port.end();
        CONSOLE.printf("RX %u HELD\r\n", number);
        return;
    }
    port.begin(9600);                   /* held() left the pad an input */
    digitalWrite((pin_size_t)pin, HIGH);    /* idle high from the first moment it drives */
    pinMode((pin_size_t)pin, OUTPUT);
    digitalWrite((pin_size_t)pin, HIGH);
    delay(5);
    while (port.available()) {
        port.read();
    }
    port.takeErrors();
    int received = 0, matching = 0;
    uint8_t first[4] = {0, 0, 0, 0};
    /* i = -1: a 0xFF byte first, which warms both writes of this loop: its
     * first pass runs slow (cold), and on V006 and X035 the first byte sent
     * came in with a framing error while every later one was right - a frame
     * of ten 1 bits did not help (it never wrote LOW), a 0xFF byte did. The
     * receiver drops it before counting. */
    bool synced = false;
    for (int i = -1; i < n; i++) {
        const uint16_t frame = i < 0 ? 0x3FEu
                                     : (uint16_t)(0x200u | ((uint16_t)pattern(i) << 1));   /* start 0, data LSB first, stop 1 */
        noInterrupts();
        const uint32_t t0 = micros();
        for (int b = 0; b < 10; b++) {
            digitalWrite((pin_size_t)pin, (frame >> b) & 1u ? HIGH : LOW);
            while ((uint32_t)(micros() - t0) < (uint32_t)((b + 1) * 1000000UL / 9600UL)) {
            }
        }
        interrupts();
        delayMicroseconds(200);
        while (port.available()) {
            const int c = port.read();
            if (!synced && c == 0xFF) {
                synced = true;
                continue;
            }
            synced = true;
            if (received < 4) {
                first[received] = (uint8_t)c;
            }
            matching += c == (int)pattern(received);
            received++;
        }
        if (i < 0) {
            port.takeErrors();          /* the warm-up byte's own (X035 USART2: a framing error) */
        }
    }
    delay(5);
    while (port.available()) {
        const int c = port.read();
        if (!synced && c == 0xFF) {
            synced = true;
            continue;
        }
        synced = true;
        if (received < 4) {
            first[received] = (uint8_t)c;
        }
        matching += c == (int)pattern(received);
        received++;
    }
    const unsigned errors = port.takeErrors();
    port.end();
    CONSOLE.printf("RX %u %d %d %u %02x%02x%02x%02x\r\n", number, received, matching, errors,
                       first[0], first[1], first[2], first[3]);
}

static volatile uint16_t edges;
static void count_edge(void) { edges++; }

/* One pad on its own: its pull-up and pull-down as an input first (a pad the
 * board holds stops there), then written as an output and read back, and its
 * pin interrupt (the EXTI line, the dispatch) raised by writing it (the input
 * path stays on in output mode). */
static void gpio(int pin)
{
    const pin_size_t p = (pin_size_t)pin;
    int up, down;
    if (held(p, &up, &down)) {
        CONSOLE.printf("GPIO %d HELD %d\r\n", pin, up);
        return;
    }
    pinMode(p, OUTPUT);
    digitalWrite(p, HIGH);
    delayMicroseconds(10);
    const int high = digitalRead(p);
    digitalWrite(p, LOW);
    delayMicroseconds(10);
    const int low = digitalRead(p);
    static const PinStatus modes[3] = {RISING, FALLING, CHANGE};
    unsigned counts[3];
    for (int m = 0; m < 3; m++) {
        digitalWrite(p, LOW);
        delayMicroseconds(10);
        edges = 0;
        attachInterrupt(digitalPinToInterrupt(p), count_edge, modes[m]);
        for (int i = 0; i < 5; i++) {
            digitalWrite(p, HIGH);
            delayMicroseconds(20);
            digitalWrite(p, LOW);
            delayMicroseconds(20);
        }
        detachInterrupt(digitalPinToInterrupt(p));
        counts[m] = edges;
    }
    digitalWrite(p, LOW);
    pinMode(p, INPUT);
    CONSOLE.printf("GPIO %d %d %d %u %u %u %d %d\r\n", pin, high, low, counts[0], counts[1], counts[2], up, down);
}

/* Every pad the part bonds (the variant's port masks); the test leaves out
 * the debug, reset, strap, crystal and USB pads before asking for any. */
static void all_pins(void)
{
    CONSOLE.printf("ALLPINS");
    for (uint8_t port = 0; port < CH32RV_PORT_COUNT; port++) {
        const uint32_t mask = CH32RV_PORT_MASK(port);
        for (uint8_t bit = 0; bit < 32; bit++) {
            if (mask & (1ul << bit)) {
                CONSOLE.printf(" %d", (int)CH32RV_PIN(port, bit));
            }
        }
    }
    CONSOLE.printf("\r\n");
}

/* The PWM running on one pad, read back on the pad's own input path, then
 * stopped: the share of samples at 1 read in a loop for 50 ms, then the
 * rising edges counted by its pin interrupt (as gpio() does) for another 50 ms.
 * Apart, because the interrupt delays the next sample after each rising edge
 * (CH32X035 read 64/255 as 20 %). The loop alone missed
 * pulses: at 10 kHz and 64/255 the pad is high for 25 us, and a mailbox
 * console's SysTick hook (selfcheck's console is SerialDMSeq) runs about that
 * long while a host polls - CH32X035 counted 450-480 periods of 500. */
static PwmRead pwm_read(pin_size_t p)
{
    delay(5);
    uint32_t samples = 0, highs = 0;
    uint32_t t0 = micros();
    while ((uint32_t)(micros() - t0) < 50000u) {
        const int v = digitalRead(p);
        samples++;
        highs += (uint32_t)v;
    }
    ::edges = 0;
    attachInterrupt(digitalPinToInterrupt(p), count_edge, RISING);
    t0 = micros();
    while ((uint32_t)(micros() - t0) < 50000u) {
    }
    detachInterrupt(digitalPinToInterrupt(p));
    ch32rv_pwm_level(p, 0);         /* analogWrite(p, 0), but on a DAC pad too */
    pinMode(p, INPUT);
    return {::edges, highs, samples};
}

/* PWM on one pad: analogWrite at hz, 8-bit duty. */
static void pwm(int pin, int duty, unsigned long hz)
{
    const pin_size_t p = (pin_size_t)pin;
#ifdef CH32RV_PWM_PIN_COUNT
    const unsigned timer = (unsigned)CH32RV_PWM_PIN_TO_TIMER(p);
    const unsigned channel = (unsigned)CH32RV_PWM_PIN_TO_CHANNEL(p);
#else
    const unsigned timer = 0, channel = 0;
#endif
    /* analogWrite() on a DAC pad sets the DAC, not a timer (V307's PA4 read a
     * steady 0.8 V at 64 and stayed driven): no PWM to see there. */
    bool dac = false;
#ifdef CH32RV_DAC1_PIN
    dac = dac || p == (pin_size_t)CH32RV_DAC1_PIN;
#endif
#ifdef CH32RV_DAC2_PIN
    dac = dac || p == (pin_size_t)CH32RV_DAC2_PIN;
#endif
    if (!timer || dac) {
        CONSOLE.printf("PWM %d NONE\r\n", pin);
        return;
    }
    int up, down;
    if (held(p, &up, &down)) {
        CONSOLE.printf("PWM %d HELD\r\n", pin);
        return;
    }
    analogWriteFrequency(p, hz);
    analogWrite(p, duty);
    const PwmRead r = pwm_read(p);
    CONSOLE.printf("PWM %d %u %u %lu %lu %lu\r\n", pin, timer, channel, r.edges, r.highs, r.samples);
}

/* PWM on the pad's n-th row of the pad table, started as analogWrite() does
 * once it has picked a row. analogWrite() takes the first that fits, so the
 * others are not reached by it alone. */
static void pwm_way(int pin, int n, int duty, unsigned long hz)
{
    const pin_size_t p = (pin_size_t)pin;
    CH32RVTimerPad pad;
    if (!ch32rv_timer_pad_find(p, CH32RV_TIMER_ROLE(CH32RV_TIMER_PAD_CH) | CH32RV_TIMER_ROLE(CH32RV_TIMER_PAD_CHN),
                               (uint8_t)n, &pad)) {
        CONSOLE.printf("PWMWAY %d NONE\r\n", pin);
        return;
    }
    int up, down;
    if (held(p, &up, &down)) {
        CONSOLE.printf("PWMWAY %d HELD\r\n", pin);
        return;
    }
    analogWriteFrequency(p, hz);
    ch32rv_pwm_start(p, duty, &pad, ch32rv_timer_index(pad.timer));
    const PwmRead r = pwm_read(p);
    CONSOLE.printf("PWMWAY %d %u %u %u %u %lu %lu %lu\r\n", pin, (unsigned)pad.timer, (unsigned)pad.channel,
                   (unsigned)(pad.role == CH32RV_TIMER_PAD_CHN), (unsigned)pad.route, r.edges, r.highs, r.samples);
}

static void reply(char *command)
{
    /* The whole line, for UNKNOWN: on H417's V3F build a "ready <nonce>" came
     * back as UNKNOWN ready now and then (2026-11-12), and argv[0] alone did
     * not say whether a word was lost or one too many came. */
    char whole[sizeof line];
    strncpy(whole, command, sizeof whole - 1u);
    whole[sizeof whole - 1u] = 0;
    char *argv[5];
    int argc = 0;
    for (char *t = strtok(command, " "); t && argc < 5; t = strtok(nullptr, " ")) {
        argv[argc++] = t;
    }
    if (!argc) {
        return;
    }
    if (!strcmp(argv[0], "ready") && argc == 2) {
        CONSOLE.printf("READY %s %s\r\n", argv[1], BENCH_BUILD_ID);
    } else if (!strcmp(argv[0], "clocks")) {
        const uint32_t cfgr0 = CH32RV_RCC_CFGR0;
        CONSOLE.printf("CLOCKS %lu %lu %lu %lu %08lx %lu %lu\r\n", (unsigned long)F_CPU,
                           (unsigned long)CH32RV_HCLK_HZ, (unsigned long)CH32RV_PCLK1_HZ,
                           (unsigned long)CH32RV_PCLK2_HZ, (unsigned long)cfgr0,
                           (unsigned long)pclk2_from_register(cfgr0),
                           (unsigned long)pclk1_from_register(cfgr0));
    } else if (!strcmp(argv[0], "source")) {
        /* CH32RV.getClockSource() says HSE only when SystemInit() switched to
         * the crystal; the PLL flag is the setting it then ran. */
        const int on_hse = CH32RV.getClockSource() == CH32RVClockSource::Hse;
#ifdef CH32RV_CLOCK_HSE_HZ
        const int asked = 1;
        const int use_pll = on_hse ? CH32RV_CLOCK_HSE_USE_PLL : CH32RV_CLOCK_USE_PLL;
#else
        const int asked = 0;
        const int use_pll = CH32RV_CLOCK_USE_PLL;
#endif
        CONSOLE.printf("SOURCE %d %d %d %lu %d\r\n", asked, on_hse, use_pll,
                           (unsigned long)((CH32RV_RCC_CFGR0 & CH32RV_RCC_CFGR0_SWS_MASK) >> 2),
                           (CH32RV_RCC_CTLR & CH32RV_RCC_CTLR_HSERDY) ? 1 : 0);
    } else if (!strcmp(argv[0], "rtcsrc")) {
#ifdef CH32RV_RTC_LSE
        const int asked = 1;
#else
        const int asked = 0;
#endif
        CONSOLE.printf("RTCSRC %d %d\r\n", asked, (int)CH32RV.getRtcClock());
#if defined(CH32RV_HAS_RTC)
    } else if (!strcmp(argv[0], "hsical")) {
        /* From three steps off, calibrateHsi(); then the error of the trim it
         * chose and of its two neighbours, measured the same way. */
        const uint8_t start = CH32RV.getHsiTrim();
        CH32RV.setHsiTrim(start + 3u <= 31u ? (uint8_t)(start + 3u) : (uint8_t)(start - 3u));
        delay(2);
        int32_t err = 0;
        const bool ok = CH32RV.calibrateHsi(&err);
        const uint8_t trim = CH32RV.getHsiTrim();
        int32_t side[2] = {0, 0};
        for (int k = 0; k < 2 && ok; k++) {
            const int other = (int)trim + (k ? 1 : -1);
            if (other < 0 || other > 31) {
                side[k] = 999999;
                continue;
            }
            CH32RV.setHsiTrim((uint8_t)other);
            delay(2);
            side[k] = hsi_error(500);
        }
        CH32RV.setHsiTrim(trim);
        CONSOLE.printf("HSICAL %d %u %ld %ld %ld\r\n", ok ? 1 : 0, trim, (long)err, (long)side[0], (long)side[1]);
    } else if (!strcmp(argv[0], "rtccal") && argc == 3) {
        /* setRtcCalibration(ppm), then the RTC against micros() over ms:
         * RTCCAL <ok> <ppm the RTC runs off micros()> */
        const bool ok = CH32RV.setRtcCalibration((int32_t)num(argv[1]));
        uint32_t s0, u0, s1, u1;
        /* A new prescaler counts from the next second on: two go by first. */
        ch32rv_rtc_raw_us(&s0, &u0);
        for (const uint32_t start = s0, t = millis(); s0 < start + 2u && millis() - t < 3000u;) {
            ch32rv_rtc_raw_us(&s0, &u0);
        }
        uint32_t irq = ch32rv_irq_save();
        ch32rv_rtc_raw_us(&s0, &u0);
        const uint32_t t0 = micros();
        ch32rv_irq_restore(irq);
        while (micros() - t0 < (uint32_t)num(argv[2]) * 1000u) {
        }
        irq = ch32rv_irq_save();
        ch32rv_rtc_raw_us(&s1, &u1);
        const uint32_t t1 = micros();
        ch32rv_irq_restore(irq);
        const int64_t rtc_us = (int64_t)(s1 - s0) * 1000000 + ((int32_t)u1 - (int32_t)u0);
        const int64_t dt = (int64_t)(t1 - t0);
        CONSOLE.printf("RTCCAL %d %ld\r\n", ok ? 1 : 0, (long)((rtc_us - dt) * 1000000 / dt));
    } else if (!strcmp(argv[0], "rtcout")) {
        /* The RTC clock / 64 on the TAMPER pad (PC13), its rising edges read
         * back from the pad for one second: RTCOUT <ok> <edges> */
        int edges = -1;
        const bool ok = CH32RV.setRtcOutput(CH32RVRtcOutput::Clock);
#ifdef PC13
        if (ok) {
            pinMode(PC13, INPUT);
            edges = 0;
            int last = digitalRead(PC13);
            const uint32_t t0 = micros();
            while (micros() - t0 < 1000000u) {
                const int now = digitalRead(PC13);
                edges += now && !last;
                last = now;
            }
        }
#endif
        CH32RV.setRtcOutput(CH32RVRtcOutput::None);
        CONSOLE.printf("RTCOUT %d %d\r\n", ok ? 1 : 0, edges);
#endif
    } else if (!strcmp(argv[0], "ports")) {
        CONSOLE.printf("PORTS %d\r\n", PORT_COUNT);
    } else if (!strcmp(argv[0], "tx") && argc == 4 && num(argv[1]) < PORT_COUNT) {
        transmit(num(argv[1]), (unsigned long)num(argv[2]), num(argv[3]));
    } else if (!strcmp(argv[0], "rx") && argc == 3 && num(argv[1]) < PORT_COUNT) {
        receive(num(argv[1]), num(argv[2]));
    } else if (!strcmp(argv[0], "spi") && argc == 3) {
#if SELFCHECK_SPI
        static uint8_t buf[256];
        const int n = num(argv[2]) < (int)sizeof buf ? num(argv[2]) : (int)sizeof buf;
        SPI.begin();
        SPI.beginTransaction(SPISettings((unsigned long)num(argv[1]), MSBFIRST, SPI_MODE0));
        const uint32_t t0 = micros();
        SPI.transfer(buf, (size_t)n);
        const uint32_t took = micros() - t0;
        SPI.endTransaction();
        const unsigned number = SPI.peripheral();
        const uint32_t base = number == 1 ? CH32RV_SPI1_BASE :
#ifdef CH32RV_SPI2_BASE
                              number == 2 ? CH32RV_SPI2_BASE :
#endif
#ifdef CH32RV_SPI3_BASE
                              number == 3 ? CH32RV_SPI3_BASE :
#endif
                              0;
        const unsigned br = base ? (CH32RV_SPI_CTLR1(base) >> CH32RV_SPI_CTLR1_BR_SHIFT) & 7u : 0;
        SPI.end();
        CONSOLE.printf("SPI %u %lu %u\r\n", number, (unsigned long)took, br);
#else
        CONSOLE.printf("SPI 0 NONE\r\n");
#endif
    } else if (!strcmp(argv[0], "allpins")) {
        all_pins();
    } else if (!strcmp(argv[0], "rxpin") && argc == 2 && num(argv[1]) < PORT_COUNT) {
        rx_pin_of(num(argv[1]));
    } else if (!strcmp(argv[0], "pwm") && argc == 4) {
        pwm(num(argv[1]), num(argv[2]), (unsigned long)num(argv[3]));
    } else if (!strcmp(argv[0], "pwmway") && argc == 5) {
        pwm_way(num(argv[1]), num(argv[2]), num(argv[3]), (unsigned long)num(argv[4]));
    } else if (!strcmp(argv[0], "gpio") && argc == 2) {
        gpio(num(argv[1]));
    } else if (!strcmp(argv[0], "time")) {
        noInterrupts();
        const uint32_t ms = millis();
        const uint32_t us = micros();
        interrupts();
        /* SysTick's control word and counter twice, for a clock that stands still. */
        const uint32_t ctlr = CH32RV_SYSTICK_CTLR, c0 = CH32RV_SYSTICK_CNT;
        for (volatile int i = 0; i < 1000; i++) {
        }
        const uint32_t c1 = CH32RV_SYSTICK_CNT;
        CONSOLE.printf("TIME %lu %lu %lx %lx %lx\r\n", (unsigned long)ms, (unsigned long)us, (unsigned long)ctlr,
                           (unsigned long)c0, (unsigned long)c1);
    } else if (!strcmp(argv[0], "vref")) {
#if defined(NUM_ANALOG_INPUTS) && defined(CH32RV_ADC_BITS) && CH32RV_ADC_CLOCK_OK
        analogReadResolution(CH32RV_ADC_BITS);
        CONSOLE.printf("VREF %d %d %lu\r\n", analogReadVref(), (1 << CH32RV_ADC_BITS) - 1,
                           (unsigned long)CH32RV.getVddMillivolts());
#else
        CONSOLE.printf("VREF -1 0 0\r\n");
#endif
    } else {
        CONSOLE.printf("UNKNOWN %d [%s]\r\n", argc, whole);
    }
}

void setup()
{
    CONSOLE_BEGIN(115200);
    CONSOLE.print("STARTUP ");  // a restart in the middle of a test shows (run_hardware.py)
    CONSOLE.println(CH32RV.getResetReasonName());
}

void loop()
{
    while (CONSOLE.available()) {
        const int c = CONSOLE.read();
        if (c == '\n') {
            line[used] = 0;
            if (used) {
                reply(line);
            }
            used = 0;
        } else if (c != '\r' && used < sizeof line - 1) {
            line[used++] = (char)c;
        }
    }
}
