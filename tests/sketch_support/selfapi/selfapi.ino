/* The core's utility APIs with no wiring (tests/instrumented/selfapi), beside selfcheck, selfbus and selfsys (on
 * V003 none of those has room for them). Console on CONSOLE (bench_console.h):
 *
 *   ready <nonce>             READY <nonce> <build id>
 *   crc                       CRC <block 1/0> <crc32("123456789")> <crc32 of the bytes 1..128>
 *                             <the same in pieces of 1, 2, 3, 5, 7, ...> <crc32 of bytes 2..127 (unaligned)>
 *   rng                       RNG <generator 1/0> <8 ch32rv_random() words, hex> <ch32rv_fill_random() of 7 bytes, hex>
 *   rngmany                   RNGMANY <of 2048 words of ch32rv_rng_read(), those equal to another>; NONE without a generator
 *   rngboots                  32 restarts, the first word of each kept: RNGBOOTS <those equal to another>, ahead of STARTUP
 *   adcpins                   ADCPINS <pin> ...: every bonded pad with an ADC channel
 *   fast <a> <b>              CH32RVAdcStream on the two pads at its fastest step, a driven 1 and b 0 by this chip:
 *                             FAST <begin() 1/0> <rate> <step> <rounds> <a's lowest> <b's highest> <full scale>
 *   four free <a> <b> <c> <d> X305 / X315, a pad of each ADC, driven by this chip: a stream on each at once, at three
 *                             rates and a timer's: FOUR <begun 1/0> then <samples below 90 % at 1 or above 10 % at 0> x4
 *                             <overruns> x4
 *   four follow <a> .. <d> <delay> <timer 1/0>  the four begun, b, c, d following one another (delay 0: all follow a),
 *                             the pads toggled together: FOUR <ok 1/0> <a's rate> then for b, c, d <edges compared>
 *                             <mean sample index of its edges less a's, x 1000> and <edges out of place, all three>;
 *                             with the timer (100 kHz): FOUR <ok> <rate> <rounds of a b c d in 10 ms>
 *   four inj <a> .. <d>       CH32RVAdcInjected on each: FOUR <ok 1/0> <a.convert()'s rounds of each with follow()>
 *                             <wrong values> <a.convert()'s rounds with alternate()> <startTimer(8000)'s rate> <rounds
 *                             of each in 50 ms> <the first 12 turns, 1..4>
 *   four scan <a>             setScanOutput(3) with beginTimer(1000): FOUR <ok 1/0> <PA12..PA10 as each round lands,
 *                             20 of them> <restarted: 3 more>
 *   logic <pin>              V006 / V007 / M007: CH32RVLogicOutput and CH32RVLogicCapture on TIM3 and TIM2 (logic_two()):
 *                             LOGIC <the output's timer> <the capture's, both running> <edges it saw in 64 samples>
 *                             <the capture's with TIM2 taken> <a second one then 1/0> <at 500 Hz> <at the end>
 *   mv <pin>                  the pad driven 1 then 0 as an output, converted by analogReadMilliVolts()'s own path
 *                             (ch32rv_adc_millivolts(): it leaves the pad as it is):
 *                             MV <pin> <channel> <mV at 1> <mV at 0> <CH32RV.getVddMillivolts()>,
 *                             MV <pin> HELD / NONE
 *   prio                      two timers' update interrupts, a slow one (every 2 ms, its handler 300 us long) and a
 *                             fast one (every 100 us), 50 ms in each of three settings - slow less urgent than fast,
 *                             both the same, slow more urgent: PRIO <preemption levels> then <slow handlers run>
 *                             <of them interrupted by the fast one> for each setting; PRIO NONE without two timers
 *   dma                       CH32RVDma: DMA <dma> <channel> <bytes, shifted 251> <words 256> <fill 250> <async with
 *                             onDone()> <callbacks> <CPU turns meanwhile> <66001 bytes in two parts: 1 / 0, 2 without the
 *                             RAM>, each 1 right (neighbours untouched) / 0; DMA NONE when begin() found no channel
 *   dmareq                    CH32RVDma.beginRequest(): a timer's update requests at 10 kHz move a free-running
 *                             timer's count into a 64-halfword ring: DMAREQ <timer> <counting timer> <dma> <channel>
 *                             <copy() refused 1> <startOnce() 1> <it ended 1> <its halves> <its onDone()s> <step wanted>
 *                             <least step> <most> <steps off by more than 2> <startCircular() 1> <halves in 50 ms>
 *                             <onHalf()s> <onDone()s> <steps off in the ring> <a burst: 8 updates writing
 *                             CH1CVR..CH3CVR through DMAADR by startOnce(), the last three in place 1>; DMAREQ NONE
 *                             without two timers;
 *                             not on CH32V003
 *   rvv                       ch32rv_vector.h (V407 / V467): a CH32RV_VECTOR function's intrinsics - vadd over 1024
 *                             words, vrev8 (Zvbb) over 64 - against the CPU's own, both timed, then vector loops for
 *                             50 ms under a 20 kHz timer interrupt: RVV <vlenb> <add 1> <rev8 1> <100 scalar adds, us>
 *                             <100 vector adds, us> <loops> <interrupts> <wrong words>; RVV NONE without the unit
 *   irqattach                 ch32rv_irq_attach(): a vector nothing links a handler for (the last below 128 whose entry
 *                             is Default_Handler) attached, raised by its pending bit, detached, raised again:
 *                             IRQATTACH <irqn> <attach 1/0> <runs> <arg seen 1/0> <a linked vector (timer 1's update)
 *                             refused 1/0> <runs after detach>; IRQATTACH NONE with no such vector
 *   vtf                       ch32rv_irq_set_fast(): a timer's update interrupt at its full clock, 300 entries with the
 *                             vector table and 300 with a VTF slot, the counter read first thing in the handler:
 *                             VTF <slots> <set 1/0> <is_fast() after 1/0> <least count, table> <least count, VTF>
 *                             <entries, table> <entries, VTF> <is_fast() after it is given back 1/0>, VTF NONE without
 *                             a free timer
 *   cores                     CORES V5F <ports> (CH32H41x, the sketch on the V5F and the V3F to start: the commands
 *                             below), CORES V3F (H41x with CPU Core = V3F: hsem and ipc alone), CORES NONE
 *   hsem                      the HSEM between the cores, step by step (hsem_check(): the reply's fields), or on one
 *                             core with CPU Core = V3F
 *   heap                      HEAP <V5F rounds> <V5F bad> <V3F rounds> <V3F bad>: both cores allocate and free (8 to
 *                             256 B, a pattern checked before each free) for a second; HEAP NONE without the V3F
 *   ipc <n>                   n round trips V5F -> V3F (its handler answers m + 1) -> V5F, then one message the V5F
 *                             polls for; IPC V3F 0 0 0 with CPU Core = V3F (no other core)
 *   v3fport <k>               V3FPORT <USARTn> <RX pin>: port k (Serial, Serial1, ...)
 *   v3fser <k>                port k begun and used on the V3F: 64 bytes sent at 115200, then 16 received at 9600
 *                             from its own RX pad driven as a GPIO, its interrupt allocated to the V3F
 *   opapads                   CH32RVOpamp OPA1's pads: OPAPADS <role>:<pin> ... (role 0 +, 1 -, 2 output), OPAPADS NONE
 *                             where the variant names none
 *   opa <+> <-> <out>         OPA1 open loop on those pins, + and - driven as GPIOs (<-> g<gain>: beginPga()):
 *                             OPA <begun 1/0> <out with + high> <out with + low> (analogRead() of the output)
 *   cmppads                   CH32RVComparator CMP1's pads: CMPPADS <role>:<pin> ... (0 +, 1 -, 2 output), CMPPADS NONE
 *   pmp                       ch32rv_pmp.h on a 64-byte buffer, each access through ch32rv_fault_probe: PMP <free>
 *                             <protect READ> <load there> <store there refused> <unprotect> <store after> <protect 0>
 *                             <load refused> <ranges taken, 8 bytes each, until false> <after unprotecting the first:
 *                             it reads, the last still refuses> <all unprotected: every one reads>; PMP NONE without
 *   adcavg                    M030's moving average (CH32RVAdcStream): a stream begun on PA8 (ch7, 0 V on the motor
 *                             board), setMovingAverage(32) settled there, onAverageOutside(1000, 3000) counting each
 *                             side; its sequence then pointed at ch4 (PB6, the console's TX, idle high; the pad left
 *                             as it is) for 30 ms, back to ch7 for 30 ms: ADCAVG <set 1/0> <armed 1/0> <average on ch4>
 *                             <average on ch7> <callbacks above> <below> <rate>, then window 1024 the same (120 ms
 *                             each): <average on ch4> <on ch7>, and the callbacks (above * 10 + below) 5 ms after
 *                             arming and before going back to ch7; ADCAVG NONE elsewhere
 *   cmpwake <+> <->           CMP1 on those pins, driven as GPIOs (+ low, - high to start), for RISING, FALLING and
 *                             CHANGE in turn: setWakeupEdge(mode) with a callback on the comparators' EXTI line, five
 *                             cycles of + high / - low and back: CMPWAKE <set 1/0>:<callbacks> x3 (5, 5, 10 wanted),
 *                             CMPWAKE NONE where no comparator wakes the chip
 *   cmp <+> <-> <out or -1>   CMP1 on those pins (- -3: the inner REFERENCE), + and - driven as GPIOs: CMP <begun 1/0> <read() with + high>
 *                             <read() with + low> <edges on the output pad (attachInterrupt CHANGE)>
 *   canlb <bitrate>           CAN (Arduino_CAN) in silent loopback: 20 frames - standard and extended identifiers in
 *                             turn, 0 .. 8 bytes - each read back: CANLB <begun 1/0> <right> <tx errors> <rx errors>,
 *                             CANLB NONE without a CAN
 *   ecdc                      CH32RVEcdc against the standards' vectors - FIPS-197 C.1 / C.2 / C.3 (AES-128 / 192 /
 *                             256), GB/T 32907 A.1 (SM4), each encrypted and decrypted back, AES-128 over three blocks
 *                             (a pair memory to memory, one through the registers), and NIST SP 800-38A F.5.1
 *                             (AES-128 CTR, 64 bytes) on 32-byte boundaries (memory to memory), one byte off and 16
 *                             bytes off (block by block, nothing around it touched), 50 bytes (three blocks and a
 *                             tail) and in place: ECDC <right> <of> <the wrong ones' names>,
 *                             ECDC NONE without the module
 *   gpha                      CH32RVGpha against the CPU's own reckoning: fill() into RGB565 and ARGB8888, copy()
 *                             ARGB8888 -> RGB565, RGB565 -> ARGB8888 and L8 through a 256-colour setPalette() ->
 *                             RGB565, A8 with setLayerColor() -> ARGB8888 (exact), blend() of ARGB8888 layers with their
 *                             own alpha and a global one (each channel 3 below .. 1 above the exact mix), each with
 *                             the pixels around the rectangle untouched; copyAsync() / blendAsync() as copy() / blend(),
 *                             a 160 x 120 fillAsync() with onDone() once, pause() / resume() and abort():
 *                             GPHA <right> <of> <the wrong ones' names>,
 *                             GPHA NONE without the block */
#include <Arduino.h>
#include <CH32RV.h>
#include <CH32RVTimer.h>
#include "bench_console.h"
#include <ch32rv_option.h>
#include <ch32rv_pmp.h>
#include "internal/ch32rv_fault_probe.h"
#include <ch32rv_crc.h>
#include <ch32rv_priority.h>
#include <internal/ch32rv_vector.h>
#include <Arduino_CAN.h>
#include <CH32RVOpamp.h>
#include <CH32RVComparator.h>
#include "internal/ch32rv_adc_run.h"     /* CH32RV_ADC_AVERAGE: adcavg */
#if defined(CH32RV_ADC_AVERAGE)
#include <CH32RVAdcStream.h>
static volatile uint16_t avg_above, avg_below;
static void avg_outside(bool above)
{
    if (above) {
        avg_above++;
    } else {
        avg_below++;
    }
}
#endif
#include <CH32RVEcdc.h>
#include <CH32RVGpha.h>
#include <CH32RVDma.h>
#include <ch32rv_vector.h>
#include <stdlib.h>
#include <string.h>
#include "internal/ch32rv_ticks.h"

#ifndef BENCH_BUILD_ID
#error BENCH_BUILD_ID must identify this compilation
#endif

/* wiring_analog.c: analogReadMilliVolts() for a channel, the pad left as it is. */
extern "C" uint32_t ch32rv_adc_millivolts(uint8_t index, uint32_t channel);

static char line[64];

static volatile uint16_t cmp_edges;
static void cmp_edge()
{
    cmp_edges++;
}
static uint8_t used;

static void crc_check()
{
    uint8_t buf[128];
    for (unsigned i = 0; i < sizeof buf; i++) {
        buf[i] = (uint8_t)(i + 1u);
    }
    /* Pieces of 1, 2, 3, 5, 7, 9, ...: the block's path from a running CRC (its seed word) and the table's. */
    uint32_t pieces = CH32RV_CRC32_INIT;
    for (unsigned at = 0, step = 1; at < sizeof buf; step = step < 3 ? step + 1 : step + 2) {
        const unsigned n = at + step <= sizeof buf ? step : sizeof buf - at;
        pieces = ch32rv_crc32_update(pieces, buf + at, n);
        at += n;
    }
#ifdef CH32RV_HAS_CRC_HARDWARE
    const int block = 1;
#else
    const int block = 0;
#endif
    CONSOLE.printf("CRC %d %08lx %08lx %08lx %08lx\r\n", block, (unsigned long)ch32rv_crc32("123456789", 9),
                       (unsigned long)CH32RV.crc32(buf, sizeof buf), (unsigned long)pieces,
                       (unsigned long)ch32rv_crc32(buf + 1, sizeof buf - 2u));
}

static void rng_check()
{
#ifdef CH32RV_RNG_BASE
    CONSOLE.printf("RNG 1");
#else
    CONSOLE.printf("RNG 0");
#endif
    for (int i = 0; i < 8; i++) {
        CONSOLE.printf(" %08lx", (unsigned long)ch32rv_random());
    }
    uint8_t b[7];
    ch32rv_fill_random(b, sizeof b);
    CONSOLE.printf(" ");
    for (unsigned i = 0; i < sizeof b; i++) {
        CONSOLE.printf("%02x", b[i]);
    }
    CONSOLE.printf("\r\n");
}

#ifdef CH32RV_RNG_BASE
#include <ch32rv_rng.h>
#define RNG_BOOTS 32u
#define RNG_BOOTS_ON 0x52B00752u
static uint32_t rng_boots_on CH32RV_NOINIT, rng_boots_n CH32RV_NOINIT, rng_boots[RNG_BOOTS] CH32RV_NOINIT;

static int by_value(const void *a, const void *b)
{
    const uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

static uint32_t same_words(uint32_t *w, uint32_t n)
{
    qsort(w, n, sizeof *w, by_value);
    uint32_t same = 0;
    for (uint32_t i = 1; i < n; i++) {
        same += w[i] == w[i - 1];
    }
    return same;
}

static void rng_many()
{
    const uint32_t n = 2048;
    uint32_t *w = (uint32_t *)malloc(n * sizeof *w);
    if (!w || !ch32rv_rng_read(w, n * sizeof *w)) {
        CONSOLE.println(w ? "RNGMANY FAILED" : "RNGMANY NORAM");
    } else {
        CONSOLE.printf("RNGMANY %lu\r\n", (unsigned long)same_words(w, n));
    }
    free(w);
}

/* In setup(), before the console: true once the last of the restarts is here. */
static bool rng_boot()
{
    if (rng_boots_on != RNG_BOOTS_ON || rng_boots_n >= RNG_BOOTS) {
        rng_boots_on = 0;
        return false;
    }
    (void)ch32rv_rng_read(&rng_boots[rng_boots_n], sizeof rng_boots[0]);
    if (++rng_boots_n < RNG_BOOTS) {
        CH32RV.restart();
    }
    rng_boots_on = 0;
    return true;
}
#endif

#if defined(NUM_ANALOG_INPUTS) && CH32RV_ADC_CLOCK_OK
#define SELFAPI_ADC 1
#ifdef CH32RV_PIN_TO_ADC_INSTANCE
#define SELFAPI_ADC_INSTANCE(p) CH32RV_PIN_TO_ADC_INSTANCE(p)
#else
#define SELFAPI_ADC_INSTANCE(p) ((void)(p), 1u)
#endif

static void adc_pins()
{
    CONSOLE.printf("ADCPINS");
    for (uint8_t port = 0; port < CH32RV_PORT_COUNT; port++) {
        const uint32_t mask = CH32RV_PORT_MASK(port);
        for (uint8_t bit = 0; bit < 32; bit++) {
            const pin_size_t p = (pin_size_t)CH32RV_PIN(port, bit);
            if ((mask & (1ul << bit)) && CH32RV_PIN_TO_ADC_CHANNEL(p) != NOT_AN_ANALOG_PIN) {
                CONSOLE.printf(" %d", (int)p);
            }
        }
    }
    CONSOLE.printf("\r\n");
}

static void mv_check(int pin)
{
    const pin_size_t p = (pin_size_t)pin;
    const uint32_t channel = CH32RV_PIN_TO_ADC_CHANNEL(p);
    if (!digitalPinIsValid(p) || channel == NOT_AN_ANALOG_PIN) {
        CONSOLE.printf("MV %d NONE\r\n", pin);
        return;
    }
    pinMode(p, INPUT_PULLUP);
    delay(1);
    const int up = digitalRead(p);
    pinMode(p, INPUT_PULLDOWN);
    delay(1);
    const int down = digitalRead(p);
    pinMode(p, INPUT);
    if (up == down) {                            /* held by the board: never driven */
        CONSOLE.printf("MV %d HELD\r\n", pin);
        return;
    }
    (void)analogReadMilliVolts(p);               /* the ADC started and calibrated */
    uint32_t mv[2];
    for (int v = 1; v >= 0; v--) {
        digitalWrite(p, v ? HIGH : LOW);
        pinMode(p, OUTPUT);
        digitalWrite(p, v ? HIGH : LOW);
        delayMicroseconds(50);
        mv[v] = ch32rv_adc_millivolts((uint8_t)(SELFAPI_ADC_INSTANCE(p) - 1u), channel);
    }
    pinMode(p, INPUT);
    CONSOLE.printf("MV %d %lu %lu %lu %lu\r\n", pin, (unsigned long)channel, (unsigned long)mv[1], (unsigned long)mv[0],
                       (unsigned long)CH32RV.getVddMillivolts());
}
#endif

/* Not on the 16 KB parts: V003 passed it by 1.7 KB. */
#if SELFAPI_ADC && !defined(CH32RV_SERIES_CH32V003) && !defined(CH32RV_SERIES_CH32V002) && !defined(CH32RV_SERIES_CH32V004)
#define SELFAPI_ADC_FAST 1
#include <CH32RVAdcStream.h>
/* CH32RVAdcStream on two pads at its fastest step, this chip driving the first 1 and the second 0 meanwhile. */
static void adc_fast(int a, int b)
{
    static CH32RVAdcStream adc;
    static uint16_t buf[64];
    const pin_size_t pins[2] = {(pin_size_t)a, (pin_size_t)b};
    uint32_t low1 = 0xFFFFu, high0 = 0, rounds = 0;
    (void)analogReadVref();                      /* its reference must be off again: on, V203 converts these wrong */
    const bool ok = adc.begin(pins, 2, 0xFFFFFFFFu);
    if (ok) {
        for (uint8_t i = 0; i < 2; i++) {        /* begin() left them inputs */
            digitalWrite(pins[i], i ? LOW : HIGH);
            pinMode(pins[i], OUTPUT);
            digitalWrite(pins[i], i ? LOW : HIGH);
        }
        delay(1);
        adc.startContinuous(buf, 32);
        const uint32_t t0 = millis();
        for (uint8_t half = 0; half < 8 && millis() - t0 < 100u;) {
            const uint16_t *v = adc.readBuffer();
            if (!v) {
                continue;
            }
            for (uint8_t i = 0; half && i < 32; i += 2, rounds++) {   /* not the first: the start's */
                low1 = v[i] < low1 ? v[i] : low1;
                high0 = v[i + 1] > high0 ? v[i + 1] : high0;
            }
            half++;
        }
        adc.stop();
        pinMode(pins[0], INPUT);
        pinMode(pins[1], INPUT);
    }
    CONSOLE.printf("FAST %d %lu %u %lu %lu %lu %lu\r\n", ok ? 1 : 0, (unsigned long)adc.sampleRate(), adc.sampleTimeStep(),
                   (unsigned long)rounds, (unsigned long)low1, (unsigned long)high0, (1ul << CH32RV_ADC_BITS) - 1u);
    adc.end();
}
#endif

#if defined(CH32RV_ADC_UNITS)
#define SELFAPI_ADC_FOUR 1
#include <CH32RVAdcInjected.h>
/* CH32X305 / X315: the four ADCs, a pad each, no wiring - this chip drives the pads it converts. */
static void adc_four(int argc, char **argv)
{
    static CH32RVAdcStream adc[4];
    static uint16_t buf[4][1024];
    pin_size_t pads[4] = {};
    const char what = argv[1][0] == 'f' && argv[1][1] == 'r' ? 'r' : argv[1][0];
    for (uint8_t k = 0; k < 4 && k + 2 < argc; k++) {
        pads[k] = CH32RV_PIN_RESOLVE(atoi(argv[k + 2]));
    }
    const auto drive = [&pads](uint8_t k, bool level) {
        digitalWrite(pads[k], level ? HIGH : LOW);
        pinMode(pads[k], OUTPUT);
        digitalWrite(pads[k], level ? HIGH : LOW);
    };
    bool ok = true;
    if (what == 'r') {
        static const uint32_t rates[] = {200000, 0, 500000, 1000000};   /* 0: beginTimer(20000) */
        uint32_t bad[4] = {};
        for (uint8_t k = 0; k < 4; k++) {
            ok = (rates[k] ? adc[k].begin(pads[k], rates[k]) : adc[k].beginTimer(pads[k], 20000)) && ok;
        }
        for (uint8_t k = 0; k < 4; k++) {
            drive(k, k & 1);
        }
        delay(1);
        for (uint8_t k = 0; k < 4; k++) {
            ok = adc[k].startContinuous(buf[k], 512) && ok;
        }
        const uint32_t t0 = millis();
        uint8_t halves[4] = {};
        while (millis() - t0 < 200u) {
            for (uint8_t k = 0; k < 4; k++) {
                const uint16_t *v = adc[k].readBuffer();
                for (uint16_t i = 0; v && i < 512; i++) {
                    bad[k] += (k & 1) ? v[i] < 3686 : v[i] > 409;
                }
                halves[k] += v && halves[k] < 255;
            }
        }
        CONSOLE.printf("FOUR %d", ok && halves[0] && halves[1] && halves[2] && halves[3] ? 1 : 0);
        for (uint8_t k = 0; k < 4; k++) {
            CONSOLE.printf(" %lu", (unsigned long)bad[k]);
        }
        for (uint8_t k = 0; k < 4; k++) {
            CONSOLE.printf(" %lu", (unsigned long)adc[k].overruns());
        }
        CONSOLE.printf("\r\n");
    } else if (what == 'f') {
        const uint8_t delay_clocks = (uint8_t)atoi(argv[6]);
        const bool timer = argv[7][0] == '1';
        (void)analogReadVref();                 /* its reference must be off again: on, ADC1 is 3 clocks behind */
        ok = timer ? adc[0].beginTimer(pads[0], 100000) : adc[0].begin(pads[0], 0xFFFFFFFFu);
        for (uint8_t k = 1; k < 4; k++) {
            ok = ok && adc[k].begin(pads[k], 0xFFFFFFFFu) && adc[k].follow(adc[delay_clocks ? k - 1 : 0], delay_clocks);
        }
        for (uint8_t k = 0; k < 4; k++) {
            drive(k, false);
        }
        CONSOLE.printf("FOUR ");
        if (timer) {
            for (int8_t k = 3; k >= 0; k--) {
                ok = ok && adc[k].startContinuous(buf[k], 512);
            }
            delay(10);
            uint32_t rounds[4];
            noInterrupts();                     /* conversions() lets them in again: the first is the oldest */
            for (uint8_t k = 0; k < 4; k++) {
                rounds[k] = adc[k].conversions();
            }
            interrupts();
            CONSOLE.printf("%d %lu %lu %lu %lu %lu\r\n", ok ? 1 : 0, (unsigned long)adc[0].sampleRate(),
                           (unsigned long)rounds[0], (unsigned long)rounds[1], (unsigned long)rounds[2],
                           (unsigned long)rounds[3]);
        } else {
            int32_t sum[4] = {}, count[4] = {}, wrong = 0;
            uint32_t random = 12345, masks[CH32RV_PORT_COUNT] = {};
            for (const pin_size_t p : pads) {
                masks[CH32RV_PIN_PORT(p)] |= 1u << CH32RV_PIN_BIT(p);
            }
            for (uint8_t run = 0; ok && run < 40; run++) {
                for (int8_t k = 3; k >= 0; k--) {
                    ok = ok && adc[k].startContinuous(buf[k], 512);
                }
                bool level = false;
                const uint32_t t0 = millis();
                while (adc[3].buffersFilled() == 0u && millis() - t0 < 10u) {
                    /* the ports in either order, all the pads of one in one write: the time between the writes drops
                     * out of the mean */
                    level = !level;
                    noInterrupts();
                    for (uint8_t i = 0; i < CH32RV_PORT_COUNT; i++) {
                        const uint8_t port = random & 0x10000u ? i : (uint8_t)(CH32RV_PORT_COUNT - 1 - i);
                        if (masks[port]) {
                            CH32RV_GPIO_BSHR(port) = level ? masks[port] : masks[port] << 16;
                        }
                    }
                    interrupts();
                    random = random * 1103515245u + 12345u;
                    for (volatile uint32_t w = 40u + ((random >> 20) & 31u); w; w = w - 1u) {   /* some samples */
                    }
                }
                adc[0].stop();                  /* and the others with it */
                uint16_t edges[4][100];
                uint8_t n[4] = {};
                for (uint8_t k = 0; k < 4; k++) {
                    for (uint16_t i = 1; i < 512; i++) {
                        if ((buf[k][i] > 2048) != (buf[k][i - 1] > 2048) && n[k] < 100) {
                            edges[k][n[k]++] = i;
                        }
                    }
                }
                for (uint8_t k = 1; k < 4; k++) {
                    for (uint8_t i = 1; i + 1 < n[0] && i + 1 < n[k]; i++) {
                        const int32_t d = (int32_t)edges[k][i] - edges[0][i];
                        if (d > 3 || d < -3) {
                            wrong++;
                            break;
                        }
                        sum[k] += d;
                        count[k]++;
                    }
                }
            }
            CONSOLE.printf("%d %lu", ok ? 1 : 0, (unsigned long)adc[0].sampleRate());
            for (uint8_t k = 1; k < 4; k++) {
                CONSOLE.printf(" %ld %ld", (long)count[k], (long)(count[k] ? sum[k] * 1000 / count[k] : 0));
            }
            CONSOLE.printf(" %ld\r\n", (long)wrong);
        }
    } else if (what == 'i') {
        static CH32RVAdcInjected inj[4];
        static volatile uint8_t turns;
        static char order[13];
        uint32_t rounds[4];
        uint8_t wrong = 0;
        for (uint8_t k = 0; k < 4; k++) {
            ok = inj[k].begin(pads[k]) && (k == 0 || inj[k].follow(inj[0])) && ok;
        }
        for (uint8_t k = 0; k < 4; k++) {
            drive(k, k & 1);
        }
        delay(1);
        uint16_t v[4] = {};
        const bool refused = !inj[1].convert(&v[1]) && !inj[2].startTimer(1000);
        ok = refused && inj[0].convert(v) && ok;
        CONSOLE.printf("FOUR %d", ok ? 1 : 0);
        for (uint8_t k = 0; k < 4; k++) {
            CONSOLE.printf(" %lu", (unsigned long)inj[k].rounds());
            v[k] = inj[k].value(0);
            wrong += (k & 1) ? v[k] < 3686 : v[k] > 409;
        }
        CONSOLE.printf(" %u", wrong);
        for (int8_t k = 3; k >= 0; k--) {
            inj[k].end();
        }
        for (uint8_t k = 0; k < 4; k++) {
            ok = inj[k].begin(pads[k]) && (k == 0 || inj[k].alternate(inj[0])) && ok;
        }
        ok = inj[0].convert(nullptr) && ok;
        for (uint8_t k = 0; k < 4; k++) {
            CONSOLE.printf(" %lu", (unsigned long)inj[k].rounds());
            rounds[k] = inj[k].rounds();
        }
        turns = 0;
        inj[0].onRound([](const uint16_t *, uint8_t) { if (turns < 12) order[turns++] = '1'; });
        inj[1].onRound([](const uint16_t *, uint8_t) { if (turns < 12) order[turns++] = '2'; });
        inj[2].onRound([](const uint16_t *, uint8_t) { if (turns < 12) order[turns++] = '3'; });
        inj[3].onRound([](const uint16_t *, uint8_t) { if (turns < 12) order[turns++] = '4'; });
        ok = inj[0].startTimer(8000) && ok;
        CONSOLE.printf(" %lu", (unsigned long)inj[0].rate());
        delay(50);
        inj[0].stop();
        for (uint8_t k = 0; k < 4; k++) {
            CONSOLE.printf(" %lu", (unsigned long)(inj[k].rounds() - rounds[k]));
            inj[k].onRound(nullptr);
        }
        for (uint8_t k = 0; k < 4; k++) {
            inj[k].end();
        }
        CONSOLE.printf(" %s %d\r\n", turns ? order : "-", ok ? 1 : 0);
    } else {
        ok = !adc[0].setScanOutput(3) && adc[0].beginTimer(pads[0], 1000) && adc[0].setScanOutput(3);
        char seen[24] = {};
        uint8_t n = 0;
        for (uint8_t start = 0; ok && start < 2; start++) {
            ok = adc[0].startContinuous(buf[0], 512);
            const uint32_t t0 = millis();
            const uint8_t until = start ? 23 : 20;
            for (uint32_t last = 0; n < until && millis() - t0 < 100u;) {
                const uint32_t now = adc[0].conversions();
                if (now != last) {
                    last = now;
                    delayMicroseconds(20);
                    seen[n++] = (char)('0' + digitalRead(PA10) + 2 * digitalRead(PA11) + 4 * digitalRead(PA12));
                }
            }
            adc[0].stop();
        }
        CONSOLE.printf("FOUR %d %s\r\n", ok ? 1 : 0, n ? seen : "-");
    }
    for (uint8_t k = 0; k < 4; k++) {
        adc[k].end();
        if (pads[k]) {
            pinMode(pads[k], INPUT);
        }
    }
}
#endif

#if defined(CH32RV_SLTIM_BASE)
#include <CH32RVLogicCapture.h>
#include <CH32RVLogicOutput.h>
/* CH32V006 / V007 / M007: CH32RVLogicCapture and CH32RVLogicOutput pace with TIM3 and leave TIM2 - or have it, the
 * second of the two and a rate TIM3 has no prescaler for. The output plays 0 1 on one pad, the capture reads it. */
static void logic_two(int pin)
{
    static CH32RVLogicOutput play;
    static CH32RVLogicCapture capture;
    static uint32_t wave[2];
    static uint16_t got[128];
    const pin_size_t pad = CH32RV_PIN_RESOLVE(pin);
    const CH32RVLogicPort port = (CH32RVLogicPort)CH32RV_PIN_PORT(pad);
    const uint16_t bit = (uint16_t)(1u << CH32RV_PIN_BIT(pad));
    uint8_t timers[5] = {}, edges = 0;
    if (play.begin(port, 10000, bit)) {
        timers[0] = play.timer();
        wave[0] = play.sample(0);
        wave[1] = play.sample(0xFFFF);
        play.startContinuous(wave, 2);
    }
    if (capture.begin(port, 100000)) {
        timers[1] = capture.timer();
        capture.startContinuous(got, 128);
        const uint32_t t0 = millis();
        const uint16_t *half = nullptr;
        for (uint8_t n = 0; n < 3 && millis() - t0 < 50u;) {
            const uint16_t *h = capture.readBuffer();
            if (h) {
                half = h;
                n++;
            }
        }
        capture.stop();
        for (uint8_t i = 1; half && i < 64; i++) {      /* 64 samples of 10 us, an edge every 100 us */
            edges += ((half[i] ^ half[i - 1]) & bit) != 0;
        }
    }
    capture.end();
    play.end();
    const CH32RVTimerOwner owner = {&owner, nullptr, nullptr};
    const CH32RVTimerRequest whole = {2, CH32RV_TIMER_WHOLE, {0, 999, 0}};
    CH32RVTimerLease tim2 = ch32rv_timer_try_acquire(&whole, &owner);
    timers[2] = capture.begin(port, 100000) ? capture.timer() : 0;       /* TIM2 a PWM's */
    const bool second = play.begin(port, 10000, bit);                    /* nothing left */
    play.end();
    capture.end();
    ch32rv_timer_release(&tim2);
    timers[3] = capture.begin(port, 500) ? capture.timer() : 0;          /* below TIM3's 733 Hz */
    capture.end();
    timers[4] = capture.begin(port, 100000) ? capture.timer() : 0;       /* all given back */
    capture.end();
    pinMode(pad, INPUT);
    CONSOLE.printf("LOGIC %u %u %u %u %u %u %u\r\n", timers[0], timers[1], edges, timers[2], second ? 1 : 0, timers[3],
                   timers[4]);
}
#endif

/* The priority check: the slow handler spins and watches the fast one's count. */
static volatile uint32_t fast_count, slow_runs, slow_nested;
static uint32_t spin_ticks;

static void on_fast(void *)
{
    fast_count++;
}

static void on_slow(void *)
{
    const uint32_t seen = fast_count, t0 = ch32rv_ticks();
    while ((uint32_t)(ch32rv_ticks() - t0) < spin_ticks) {
    }
    slow_runs++;
    slow_nested += fast_count != seen;
}

static void on_quiesce(void *, uint8_t, uint8_t)
{
}

static uint8_t prio_identity[2];

static void prio_check()
{
    const CH32RVTimerOwner owners[2] = {{&prio_identity[0], on_quiesce, nullptr},
                                        {&prio_identity[1], on_quiesce, nullptr}};
    CH32RVTimerLease lease[2];
    uint32_t irq[2];
    int got = 0;
    /* 1 us counts: the slow one every 2 ms, the fast one every 100 us. */
    for (size_t i = 0; i < ch32rv_timer_count() && got < 2; i++) {
        const CH32RVTimerCapability *cap = ch32rv_timer_capability(i);
        const CH32RVTimerRequest request = {cap->number, CH32RV_TIMER_WHOLE,
                                            {(uint16_t)(ch32rv_timer_clock_hz(cap->number) / 1000000u - 1u),
                                             got == 0 ? 1999u : 99u, 0u}};
        lease[got] = ch32rv_timer_try_acquire(&request, &owners[got]);
        if (ch32rv_timer_lease_valid(&lease[got])) {
            irq[got] = cap->update_irq;
            got++;
        }
    }
    if (got < 2) {
        for (int k = 0; k < got; k++) {
            ch32rv_timer_release(&lease[k]);
        }
        CONSOLE.printf("PRIO NONE\r\n");
        return;
    }
    spin_ticks = CH32RV_SYSTICK_HZ / 1000000u * 300u;
    const uint8_t settings[3][2] = {{CH32RV_IRQ_PRIORITY(1), CH32RV_IRQ_PRIORITY(0)},
                                    {CH32RV_IRQ_PRIORITY(0), CH32RV_IRQ_PRIORITY(0)},
                                    {CH32RV_IRQ_PRIORITY(0), CH32RV_IRQ_PRIORITY(1)}};
    uint32_t runs[3], nested[3];
    ch32rv_timer_apply_base(&lease[0]);
    ch32rv_timer_apply_base(&lease[1]);
    ch32rv_timer_attach_update_interrupt(&lease[0], on_slow, nullptr);
    ch32rv_timer_attach_update_interrupt(&lease[1], on_fast, nullptr);
    for (int s = 0; s < 3; s++) {
        ch32rv_irq_set_priority(irq[0], settings[s][0]);
        ch32rv_irq_set_priority(irq[1], settings[s][1]);
        slow_runs = 0;
        slow_nested = 0;
        ch32rv_timer_start(&lease[0]);
        ch32rv_timer_start(&lease[1]);
        delay(50);
        ch32rv_timer_stop(&lease[0]);
        ch32rv_timer_stop(&lease[1]);
        runs[s] = slow_runs;
        nested[s] = slow_nested;
    }
    for (int k = 0; k < 2; k++) {
        ch32rv_timer_detach_update_interrupt(&lease[k]);
        ch32rv_irq_set_priority(irq[k], CH32RV_IRQ_PRIORITY_CORE);
        ch32rv_timer_release(&lease[k]);
    }
    CONSOLE.printf("PRIO %u %lu %lu %lu %lu %lu %lu\r\n", (unsigned)CH32RV_IRQ_PREEMPT_LEVELS,
                       (unsigned long)runs[0], (unsigned long)nested[0], (unsigned long)runs[1],
                       (unsigned long)nested[1], (unsigned long)runs[2], (unsigned long)nested[2]);
}


/* VTF: the counter as the handler first sees it, after the update that raised it (counts at the timer's clock). */
static volatile uint32_t vtf_base, vtf_least, vtf_entries;

static void on_vtf(void *)
{
    const uint32_t c = CH32RV_TIM_CNT(vtf_base);
    vtf_least = c < vtf_least ? c : vtf_least;
    vtf_entries++;
}

/* ---- CH32RVDma ---- */
static volatile uint32_t dma_callbacks;

static void dma_done(volatile uint32_t *arg)
{
    dma_callbacks = dma_callbacks + (arg == &dma_callbacks ? 1u : 100u);
}

/* dst[0 .. n) against want(i), and the guard bytes around it untouched (0xEE). */
static bool dma_same(const uint8_t *dst, size_t n, uint8_t (*want)(size_t))
{
    if (dst[-1] != 0xEE || dst[n] != 0xEE) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        if (dst[i] != want(i)) {
            return false;
        }
    }
    return true;
}

static uint8_t dma_src_at(size_t i) { return (uint8_t)(i * 7u + 3u); }
static uint8_t dma_shift3(size_t i) { return dma_src_at(i + 3u); }
static uint8_t dma_5a(size_t) { return 0x5A; }

static void dma_check()
{
    CH32RVDma dma;
    if (!dma.begin()) {
        CONSOLE.printf("DMA NONE\r\n");
        return;
    }
    alignas(4) static uint8_t src[256], dst[264];     /* small enough for the 2 KiB parts */
    for (size_t i = 0; i < sizeof src; i++) {
        src[i] = dma_src_at(i);
    }
    memset(dst, 0xEE, sizeof dst);
    const bool odd = dma.copy(dst + 5, src + 3, 251) && dma_same(dst + 5, 251, dma_shift3);
    memset(dst, 0xEE, sizeof dst);
    const bool words = dma.copy(dst + 4, src, 256) && dma_same(dst + 4, 256, dma_src_at);
    memset(dst, 0xEE, sizeof dst);
    const bool filled = dma.fill(dst + 7, 0x5A, 250) && dma_same(dst + 7, 250, dma_5a);
    memset(dst, 0xEE, sizeof dst);
    dma_callbacks = 0;
    dma.onDone([] { dma_done(&dma_callbacks); });
    uint32_t turns = 0;
    const bool started = dma.copyAsync(dst + 4, src, 256);
    while (dma.busy()) {
        turns++;
    }
    const bool async = started && dma_same(dst + 4, 256, dma_src_at);
    dma.onDone(nullptr);
    /* More units than CNTR holds: bytes (an odd length), two parts. */
    int chunk = 2;
    uint8_t *big = (uint8_t *)malloc(66001u + 2u);
    if (big) {
        memset(big, 0xEE, 66003u);
        chunk = dma.fill(big + 1, 0x5A, 66001u) && dma_same(big + 1, 66001u, dma_5a) ? 1 : 0;
        free(big);
    }
    CONSOLE.printf("DMA %u %u %d %d %d %d %lu %lu %d\r\n", dma.dma(), dma.channel(), odd ? 1 : 0, words ? 1 : 0,
                       filled ? 1 : 0, async ? 1 : 0, (unsigned long)dma_callbacks, (unsigned long)turns, chunk);
    dma.end();
}

/* CH32RVDma's request form: a timer's update requests, each moving a free-running timer's count into a ring
 * (not on CH32V003: its 16 KiB holds the rest; V006 runs it). */
#if !defined(CH32RV_VARIANT_CH32V003)
static uint8_t dmareq_identity;
static volatile uint32_t dmareq_half_runs, dmareq_done_runs;

struct DmaReqTimer {
    uint8_t timer;
    ch32rv_dma_line_t line;
};

static const DmaReqTimer dmareq_timers[] = {
#ifdef CH32RV_TIM2_DMA_UP
    {2, CH32RV_TIM2_DMA_UP},
#endif
#ifdef CH32RV_TIM3_DMA_UP
    {3, CH32RV_TIM3_DMA_UP},
#endif
#ifdef CH32RV_TIM1_DMA_UP
    {1, CH32RV_TIM1_DMA_UP},
#endif
#ifdef CH32RV_TIM4_DMA_UP
    {4, CH32RV_TIM4_DMA_UP},
#endif
};

/* Least and most step between neighbours of r[0 .. n), and how many steps are off `want` by more than 2. */
static void dmareq_steps(const uint16_t *r, size_t n, uint16_t want, uint32_t *least, uint32_t *most, uint32_t *off)
{
    *least = 0xFFFFu;
    *most = 0u;
    *off = 0u;
    for (size_t i = 1; i < n; i++) {
        const uint16_t d = (uint16_t)(r[i] - r[i - 1u]);
        *least = d < *least ? d : *least;
        *most = d > *most ? d : *most;
        if ((uint16_t)(d - want + 2u) > 4u) {
            *off = *off + 1u;
        }
    }
}

static void dmareq_check()
{
    const CH32RVTimerOwner owner = {&dmareq_identity, on_quiesce, nullptr};
    CH32RVTimerLease trig = {}, run = {};
    const DmaReqTimer *t = nullptr;
    const CH32RVTimerCapability *tc = nullptr, *rc = nullptr;
    for (const DmaReqTimer &c : dmareq_timers) {
        tc = ch32rv_timer_capability_for(c.timer);
        if (!tc) {
            continue;
        }
        const uint32_t steps = ch32rv_timer_clock_hz(c.timer) / 10000u;     /* 10 kHz */
        const CH32RVTimerRequest request = {c.timer, CH32RV_TIMER_WHOLE, {0u, steps - 1u, 0u}};
        trig = ch32rv_timer_try_acquire(&request, &owner);
        if (ch32rv_timer_lease_valid(&trig)) {
            t = &c;
            break;
        }
    }
    for (size_t i = 0; t && i < ch32rv_timer_count(); i++) {
        const CH32RVTimerCapability *c = ch32rv_timer_capability(i);
        if (c->number == t->timer) {
            continue;
        }
        const CH32RVTimerRequest request = {c->number, CH32RV_TIMER_WHOLE,
                                            {0u, c->counter_bits == 32u ? 0xFFFFFFFFu : 0xFFFFu, 0u}};
        run = ch32rv_timer_try_acquire(&request, &owner);
        if (ch32rv_timer_lease_valid(&run)) {
            rc = c;
            break;
        }
    }
    CH32RVDma dma;
    if (!t || !rc || !dma.beginRequest(t->line)) {
        ch32rv_timer_release(&trig);
        ch32rv_timer_release(&run);
        CONSOLE.printf("DMAREQ NONE\r\n");
        return;
    }
    ch32rv_timer_apply_base(&trig);
    ch32rv_timer_apply_base(&run);
    /* the update's period in the free-running timer's counts */
    const uint16_t want = (uint16_t)((uint64_t)ch32rv_timer_clock_hz(rc->number) *
                                     (ch32rv_timer_clock_hz(t->timer) / 10000u) / ch32rv_timer_clock_hz(t->timer));
    const uint32_t tb = tc->register_base;
    volatile uint16_t *count = &CH32RV_REG16(rc->register_base + 0x24u);  /* CNT */
    CH32RV_REG16(tb + 0x0Cu) |= 1u << 8;                                     /* UDE */
    ch32rv_timer_start(&run);
    ch32rv_timer_start(&trig);

    static uint16_t ring[64];
    memset(ring, 0, sizeof ring);
    dmareq_done_runs = 0;
    dmareq_half_runs = 0;
    dma.onDone([] { dmareq_done_runs = dmareq_done_runs + 1u; });
    const bool refused = !dma.copy(ring, ring + 32, 8);                      /* copy() on a request channel */
    const bool once = dma.startOnce(ring, count, 64, 2);
    const uint32_t t0 = millis();
    while (dma.busy() && millis() - t0 < 100u) {
    }
    uint32_t least, most, off;
    dmareq_steps(ring, 64, want, &least, &most, &off);
    const uint32_t onceHalves = dma.halvesFilled(), onceDone = dmareq_done_runs;
    const bool onceEnded = !dma.busy();

    dmareq_done_runs = 0;
    dma.onHalf([] { dmareq_half_runs = dmareq_half_runs + 1u; });
    const bool circ = dma.startCircular(ring, count, 64, 2);
    delay(50);                                                               /* ~500 requests, ~15 halves */
    dma.abort();
    const uint32_t halves = dma.halvesFilled(), halfRuns = dmareq_half_runs, doneRuns = dmareq_done_runs;
    uint32_t cl, cm, coff;
    dmareq_steps(ring, 64, want, &cl, &cm, &coff);                           /* the write head one step off */

    /* A burst: each update writes CH1CVR..CH3CVR through DMAADR (DMACFGR: DBA CH1CVR, DBL 3), 8 updates. */
    dma.onHalf(nullptr);
    dma.onDone(nullptr);
    static uint16_t triples[24];
    for (unsigned i = 0; i < 24u; i++) {
        triples[i] = (uint16_t)((i % 3u + 1u) * 100u + i / 3u);                /* 100 200 300, 101 201 301 ... */
    }
    for (unsigned c = 0; c < 3u; c++) {
        CH32RV_REG16(tb + 0x34u + 4u * c) = 0;
    }
    CH32RV_REG16(tb + 0x48u) = (uint16_t)(2u << 8 | (0x34u / 4u));
    const bool burstStarted = dma.startOnce(&CH32RV_REG16(tb + 0x4Cu), triples, 24, 2);
    const uint32_t t1 = millis();
    while (dma.busy() && millis() - t1 < 100u) {
    }
    bool burst = burstStarted && !dma.busy();
    for (unsigned c = 0; c < 3u; c++) {
        burst = burst && CH32RV_REG16(tb + 0x34u + 4u * c) == triples[21u + c];
    }
    CH32RV_REG16(tb + 0x48u) = 0;

    CH32RV_REG16(tb + 0x0Cu) &= (uint16_t)~(1u << 8);
    ch32rv_timer_stop(&trig);
    ch32rv_timer_stop(&run);
    const uint8_t d = dma.dma(), ch = dma.channel();
    dma.end();
    ch32rv_timer_release(&trig);
    ch32rv_timer_release(&run);
    CONSOLE.printf("DMAREQ %u %u %u %u %d %d %d %lu %lu %lu %lu %lu %lu %d %lu %lu %lu %lu %d\r\n", t->timer, rc->number, d, ch,
                   refused ? 1 : 0, once ? 1 : 0, onceEnded ? 1 : 0, (unsigned long)onceHalves,
                   (unsigned long)onceDone, (unsigned long)want, (unsigned long)least, (unsigned long)most,
                   (unsigned long)off, circ ? 1 : 0, (unsigned long)halves, (unsigned long)halfRuns,
                   (unsigned long)doneRuns, (unsigned long)coff, burst ? 1 : 0);
}
#endif

/* ---- ch32rv_vector.h (QingKe V3V) ---- */
#if CH32RV_HAS_VECTOR
CH32RV_VECTOR static void rvv_add(int32_t *a, const int32_t *b, size_t n)
{
    while (n) {
        const size_t vl = __riscv_vsetvl_e32m8(n);
        const vint32m8_t x = __riscv_vle32_v_i32m8(a, vl), y = __riscv_vle32_v_i32m8(b, vl);
        __riscv_vse32_v_i32m8(a, __riscv_vadd_vv_i32m8(x, y, vl), vl);
        a += vl;
        b += vl;
        n -= vl;
    }
}

CH32RV_VECTOR static void rvv_rev8(uint32_t *a, size_t n)
{
    while (n) {
        const size_t vl = __riscv_vsetvl_e32m8(n);
        __riscv_vse32_v_u32m8(a, __riscv_vrev8_v_u32m8(__riscv_vle32_v_u32m8(a, vl), vl), vl);
        a += vl;
        n -= vl;
    }
}

CH32RV_VECTOR static uint32_t rvv_vlenb()
{
    uint32_t v;
    __asm__ volatile("csrr %0, 0xC22" : "=r"(v));   /* vlenb */
    return v;
}

__attribute__((noinline)) static void scalar_add(int32_t *a, const int32_t *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        a[i] += b[i];
        __asm__ volatile("" ::: "memory");          /* kept a plain loop */
    }
}

static volatile uint32_t rvv_isr_runs;
static uint8_t rvv_identity;

struct RvvBlock {
    uint32_t w[8];
};

static void rvv_isr(void *)
{
    /* a scalar handler using the registers a vector loop would: a struct copy and arithmetic */
    static RvvBlock a, b;
    a.w[rvv_isr_runs & 7u] = rvv_isr_runs;
    b = a;
    rvv_isr_runs = rvv_isr_runs + 1u + (b.w[0] & 0u);
}
#endif

static void rvv_check()
{
#if CH32RV_HAS_VECTOR
    static int32_t a[1024], b[1024], want[1024];
    uint32_t seed = 99;
    for (size_t i = 0; i < 1024; i++) {
        seed = seed * 1103515245u + 12345u;
        a[i] = (int32_t)seed;
        b[i] = (int32_t)(seed >> 7);
        want[i] = (int32_t)((uint32_t)a[i] + (uint32_t)b[i]);
    }
    rvv_add(a, b, 1024);
    const bool added = !memcmp(a, want, sizeof a);
    static uint32_t r[64];
    bool rev = true;
    for (size_t i = 0; i < 64; i++) {
        r[i] = 0x01020304u * (uint32_t)(i + 1);
    }
    rvv_rev8(r, 64);
    for (size_t i = 0; i < 64; i++) {
        rev &= r[i] == __builtin_bswap32(0x01020304u * (uint32_t)(i + 1));
    }
    uint32_t t0 = micros();
    for (int k = 0; k < 100; k++) {
        scalar_add(a, b, 1024);
    }
    const uint32_t scalarUs = micros() - t0;
    t0 = micros();
    for (int k = 0; k < 100; k++) {
        rvv_add(a, b, 1024);
    }
    const uint32_t vectorUs = micros() - t0;

    /* Vector loops for 50 ms under a timer's update interrupt at 20 kHz: every result right. */
    const CH32RVTimerOwner owner = {&rvv_identity, on_quiesce, nullptr};
    CH32RVTimerLease lease = {};
    bool leased = false;
    for (size_t i = 0; i < ch32rv_timer_count() && !leased; i++) {
        const CH32RVTimerCapability *c = ch32rv_timer_capability(i);
        const CH32RVTimerRequest request = {c->number, CH32RV_TIMER_WHOLE,
                                            {0u, ch32rv_timer_clock_hz(c->number) / 20000u - 1u, 0u}};
        lease = ch32rv_timer_try_acquire(&request, &owner);
        leased = ch32rv_timer_lease_valid(&lease);
    }
    uint32_t loops = 0, wrong = 0;
    rvv_isr_runs = 0;
    if (leased) {
        ch32rv_timer_apply_base(&lease);
        ch32rv_timer_attach_update_interrupt(&lease, rvv_isr, nullptr);
        ch32rv_timer_start(&lease);
        const uint32_t t1 = millis();
        while (millis() - t1 < 50u) {
            for (size_t i = 0; i < 256; i++) {
                a[i] = (int32_t)(i * 3u + loops);
                b[i] = (int32_t)(i * 5u);
            }
            rvv_add(a, b, 256);
            for (size_t i = 0; i < 256; i++) {
                wrong += a[i] != (int32_t)(i * 8u + loops);
            }
            loops++;
        }
        ch32rv_timer_stop(&lease);
        ch32rv_timer_detach_update_interrupt(&lease);
        ch32rv_timer_release(&lease);
    }
    CONSOLE.printf("RVV %lu %d %d %lu %lu %lu %lu %lu\r\n", (unsigned long)rvv_vlenb(), added ? 1 : 0, rev ? 1 : 0,
                   (unsigned long)scalarUs, (unsigned long)vectorUs, (unsigned long)loops,
                   (unsigned long)rvv_isr_runs, (unsigned long)wrong);
#else
    CONSOLE.printf("RVV NONE\r\n");
#endif
}

/* ---- ch32rv_irq_attach() ---- */
static volatile uint32_t attach_runs;
static volatile bool attach_arg_seen;
static uint8_t attach_identity;

static void attach_fn(void *arg)
{
    attach_runs = attach_runs + 1;
    attach_arg_seen = arg == &attach_identity;
}

extern "C" void Default_Handler(void);

static void attach_raise(uint32_t irqn)
{
    CH32RV_REG32(CH32RV_PFIC_BASE + 0x200u + 4u * (irqn >> 5)) = 1u << (irqn & 31u);   /* IPSR: set pending */
    delay(2);
}

static void irq_attach_check()
{
    uint32_t irqn = 0;
    for (uint32_t n = 127; n >= 16u && !irqn; n--) {
        if (ch32rv_vector_handler(n) == (uint32_t)(uintptr_t)Default_Handler) {
            irqn = n;
        }
    }
    if (!irqn) {
        CONSOLE.printf("IRQATTACH NONE\r\n");
        return;
    }
    attach_runs = 0;
    attach_arg_seen = false;
    const bool ok = ch32rv_irq_attach(irqn, attach_fn, &attach_identity);
    attach_raise(irqn);
    const uint32_t runs = attach_runs;
    const uint32_t linked = ch32rv_timer_capability(0)->update_irq;
    const bool refused = !ch32rv_irq_attach(linked, attach_fn, &attach_identity);
    ch32rv_irq_detach(irqn);
    attach_raise(irqn);
    const uint32_t after = attach_runs;
    ch32rv_irq_clear_pending(irqn);
    CONSOLE.printf("IRQATTACH %lu %d %lu %d %d %lu\r\n", (unsigned long)irqn, ok ? 1 : 0, (unsigned long)runs,
                       attach_arg_seen ? 1 : 0, refused ? 1 : 0, (unsigned long)after);
}

static uint8_t vtf_identity;

static void vtf_check()
{
    const CH32RVTimerOwner owner = {&vtf_identity, on_quiesce, nullptr};
    CH32RVTimerLease lease;
    const CH32RVTimerCapability *cap = nullptr;
    for (size_t i = 0; i < ch32rv_timer_count(); i++) {
        const CH32RVTimerCapability *c = ch32rv_timer_capability(i);
        const CH32RVTimerRequest request = {c->number, CH32RV_TIMER_WHOLE, {0u, 9999u, 0u}};   /* full clock */
        lease = ch32rv_timer_try_acquire(&request, &owner);
        if (ch32rv_timer_lease_valid(&lease)) {
            cap = c;
            break;
        }
    }
    if (!cap) {
        CONSOLE.printf("VTF NONE\r\n");
        return;
    }
    vtf_base = cap->register_base;
    ch32rv_timer_apply_base(&lease);
    ch32rv_timer_attach_update_interrupt(&lease, on_vtf, nullptr);
    uint32_t least[2], entries[2];
    bool set = false, fastAfter = false;
    for (int k = 0; k < 2; k++) {
        if (k == 1) {
            set = ch32rv_irq_set_fast(cap->update_irq, true);
            fastAfter = ch32rv_irq_is_fast(cap->update_irq);
        }
        vtf_least = 0xFFFFFFFFu;
        vtf_entries = 0;
        ch32rv_timer_start(&lease);
        const uint32_t t0 = millis();
        while (vtf_entries < 300u && millis() - t0 < 500u) {
        }
        ch32rv_timer_stop(&lease);
        least[k] = vtf_least;
        entries[k] = vtf_entries;
    }
    ch32rv_irq_set_fast(cap->update_irq, false);
    const bool stillFast = ch32rv_irq_is_fast(cap->update_irq);
    ch32rv_timer_detach_update_interrupt(&lease);
    ch32rv_timer_release(&lease);
    CONSOLE.printf("VTF %u %d %d %lu %lu %lu %lu %d\r\n", (unsigned)CH32RV_IRQ_FAST_SLOTS, set ? 1 : 0,
                       fastAfter ? 1 : 0, (unsigned long)least[0], (unsigned long)least[1],
                       (unsigned long)entries[0], (unsigned long)entries[1], stillFast ? 1 : 0);
}

/* ---- CH32H41x's two cores: the HSEM, the IPC, and the V3F's own peripherals and interrupts ---- */
#if defined(CH32RV_HAS_HSEM)
#define CORES_HSEM_CH    5u        /* the channel the steps pass between the cores */
#define CORES_COUNT_CH   6u        /* the one guarding the shared count */
#define CORES_RAW_CH     7u        /* the one read raw once */

/* One read of a free channel's RLR (the 1-step lock): what it returns when it locks - 0 by the RM, this core's
 * LOCK | CID by the EVT's HSEM_FastTake() - then the channel released. Recorded, not judged. */
static uint32_t cores_raw_lock()
{
    const uint32_t raw = CH32RV_HSEM_RLR(CORES_RAW_CH);
    ch32rv_hsem_unlock(CORES_RAW_CH);
    return raw;
}

#if defined(CH32RV_HAS_V3F)
#define CORES_ADDS       20000u    /* each core's additions under CORES_COUNT_CH */

static uint8_t cores_stack[4096] __attribute__((aligned(16)));
static volatile uint32_t cores_step;          /* the V5F's: the step the V3F is to do next */
static volatile uint32_t cores_done;          /* the V3F's: the last step it did */
static volatile uint32_t cores_result[8];     /* the V3F's answers */
static volatile uint32_t cores_count;         /* added to by both, under CORES_COUNT_CH */

/* A wait of the V5F's for a word the V3F writes: never back to back (wiring_time.c's pause). */
static bool cores_wait(volatile uint32_t *word, uint32_t want, uint32_t ms)
{
    const uint32_t start = millis();
    while (*word != want) {
        if ((uint32_t)(millis() - start) >= ms) {
            return false;
        }
        delayMicroseconds(2);
    }
    return true;
}

static bool cores_start(void (*fn)(void *))
{
    cores_step = 0;
    cores_done = 0;
    for (unsigned i = 0; i < 8; i++) {
        cores_result[i] = 0;
    }
    return CH32RV.startV3F(fn, nullptr, cores_stack, sizeof cores_stack);
}

/* The V5F's end of a V3F function: up to ms for it to return. */
static bool cores_finish(uint32_t ms)
{
    const uint32_t start = millis();
    while (CH32RV.isV3FRunning()) {
        if ((uint32_t)(millis() - start) >= ms) {
            return false;
        }
        delay(1);
    }
    return true;
}

/* The V3F's wait for the V5F's next step (at most 2 s: a lost step still ends the function). */
static void v3f_await(uint32_t step)
{
    const uint32_t start = millis();
    while (cores_step != step && (uint32_t)(millis() - start) < 2000u) {
    }
}

static void cores_add(uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        CH32RV.hsemTake(CORES_COUNT_CH);
        cores_count = cores_count + 1;          /* a plain read and write: only the semaphore keeps it whole */
        CH32RV.hsemRelease(CORES_COUNT_CH);
    }
}

static void hsem_v3f(void *)
{
    v3f_await(1);
    cores_result[0] = CH32RV.hsemTryTake(CORES_HSEM_CH);    /* the V5F holds it: 0 */
    cores_result[1] = CH32RV.hsemRelease(CORES_HSEM_CH);    /* not the V3F's: 0, and it stays taken */
    cores_done = 1;
    v3f_await(2);
    cores_result[2] = CH32RV.hsemTryTake(CORES_HSEM_CH);    /* released: 1, kept */
    cores_done = 2;
    v3f_await(3);
    cores_result[3] = CH32RV.hsemRelease(CORES_HSEM_CH);    /* 1 */
    cores_done = 3;
    v3f_await(4);
    cores_add(CORES_ADDS);
    cores_done = 4;
}

/* HSEM V5F <V5F take> <V5F again> <V3F take while the V5F holds> <V3F release of the V5F's> <V5F release>
 *          <V3F take after it> <V5F try while the V3F holds> <V5F take(20 ms)> <ms it waited> <V3F release>
 *          <V5F take after the V3F's release> <count> <expected> <raw read, hex> */
static void hsem_check()
{
    cores_count = 0;
    const uint32_t raw = cores_raw_lock();
    if (!cores_start(hsem_v3f)) {
        CONSOLE.printf("HSEM V5F BUSY\r\n");
        return;
    }
    const int a = CH32RV.hsemTryTake(CORES_HSEM_CH);
    const int b = CH32RV.hsemTryTake(CORES_HSEM_CH);
    cores_step = 1;
    cores_wait(&cores_done, 1, 1000);
    const int e = CH32RV.hsemRelease(CORES_HSEM_CH);
    cores_step = 2;
    cores_wait(&cores_done, 2, 1000);
    const int g = CH32RV.hsemTryTake(CORES_HSEM_CH);
    const uint32_t t0 = millis();
    const int h = CH32RV.hsemTake(CORES_HSEM_CH, 20);
    const uint32_t waited = millis() - t0;
    cores_step = 3;
    cores_wait(&cores_done, 3, 1000);
    const int i = CH32RV.hsemTake(CORES_HSEM_CH, 100);
    CH32RV.hsemRelease(CORES_HSEM_CH);
    cores_step = 4;
    cores_add(CORES_ADDS);
    cores_finish(5000);
    CONSOLE.printf("HSEM V5F %d %d %lu %lu %d %lu %d %d %lu %lu %d %lu %lu %08lx\r\n", a, b,
                       (unsigned long)cores_result[0], (unsigned long)cores_result[1], e,
                       (unsigned long)cores_result[2], g, h, (unsigned long)waited, (unsigned long)cores_result[3],
                       i, (unsigned long)cores_count, (unsigned long)(2u * CORES_ADDS), (unsigned long)raw);
}

/* The heap from both cores (ch32rv_heap_lock.c): 16 slots each, malloc'd 8 to 256 B with a pattern, checked
 * and freed at random, for heap_ms. */
struct HeapChurn {
    uint8_t *slot[16];
    uint16_t size[16];
    uint8_t tag[16];
    uint32_t seed, rounds, bad;
    void step()
    {
        seed = seed * 1103515245u + 12345u;
        const unsigned k = (seed >> 16) & 15u;
        if (slot[k]) {
            for (unsigned i = 0; i < size[k]; i++) {
                if (slot[k][i] != (uint8_t)(tag[k] + i)) {
                    bad++;
                    break;
                }
            }
            free(slot[k]);
            slot[k] = nullptr;
        } else {
            size[k] = (uint16_t)(8u + ((seed >> 8) & 0xF8u));
            slot[k] = (uint8_t *)malloc(size[k]);
            if (!slot[k]) {
                return;
            }
            tag[k] = (uint8_t)seed;
            for (unsigned i = 0; i < size[k]; i++) {
                slot[k][i] = (uint8_t)(tag[k] + i);
            }
        }
        rounds++;
    }
    void clear()
    {
        for (unsigned k = 0; k < 16u; k++) {
            free(slot[k]);
            slot[k] = nullptr;
        }
    }
};
static HeapChurn heap_v5f, heap_v3f_churn;

static void heap_v3f(void *)
{
    v3f_await(1);
    while (cores_step == 1u) {
        heap_v3f_churn.step();
    }
    heap_v3f_churn.clear();
}

static void heap_check()
{
    heap_v5f = HeapChurn{{}, {}, {}, 1u, 0u, 0u};
    heap_v3f_churn = HeapChurn{{}, {}, {}, 2u, 0u, 0u};
    if (!cores_start(heap_v3f)) {
        CONSOLE.printf("HEAP BUSY\r\n");
        return;
    }
    cores_step = 1;
    const uint32_t t0 = millis();
    while ((uint32_t)(millis() - t0) < 1000u) {
        heap_v5f.step();
    }
    cores_step = 2;
    cores_finish(2000);
    heap_v5f.clear();
    CONSOLE.printf("HEAP %lu %lu %lu %lu\r\n", (unsigned long)heap_v5f.rounds, (unsigned long)heap_v5f.bad,
                       (unsigned long)heap_v3f_churn.rounds, (unsigned long)heap_v3f_churn.bad);
}

/* ---- IPC ---- */
static volatile uint32_t ipc_v5f_last, ipc_v5f_cause, ipc_v5f_core, ipc_v3f_cause, ipc_v3f_core, ipc_v3f_count;

static uint32_t read_mcause()
{
    uint32_t c;
    __asm__ volatile ("csrr %0, mcause" : "=r"(c));   /* machine mode in a handler, on either core */
    return c;
}

static void ipc_on_v5f(uint32_t m)
{
    ipc_v5f_cause = read_mcause();
    ipc_v5f_core = ch32rv_core_id();
    ipc_v5f_last = m;
}

static void ipc_on_v3f(uint32_t m)
{
    ipc_v3f_cause = read_mcause();
    ipc_v3f_core = ch32rv_core_id();
    ipc_v3f_count = ipc_v3f_count + 1;
    CH32RV.ipcSend(m + 1u, 0);                        /* the answer, from the V3F's handler */
}

static void ipc_v3f(void *)
{
    CH32RV.onIpcReceive(ipc_on_v3f);
    cores_done = 1;
    v3f_await(5);
    cores_result[1] = CH32RV.ipcSend(0x11110000u, 100);   /* one way, to the V5F's handler */
    cores_done = 5;
    v3f_await(2);                                     /* the round trips run in the handler meanwhile */
    CH32RV.onIpcReceive(nullptr);
    cores_result[0] = CH32RV.ipcSend(0x5A5A1234u, 100);   /* to the V5F, which polls */
    cores_done = 2;
}

/* IPCREGS <CTLR> <ENA> <STS> <ISR> <ISM>, hex, read on the V5F (the ISM is the reading core's view)
 * IPC V5F <round trips asked> <answered> <microseconds for them> <V3F's mcause> <V3F's core> <V5F's mcause>
 *          <V5F's core> <V3F handler runs> <the polled message, hex> <V3F -> V5F one way: 1 reached its handler>
 * The registers are printed twice: after the one-way message and right after the first round trip's send,
 * before its answer - what the bench needs to see when an interrupt does not come. */
static void ipc_regs()
{
    CONSOLE.printf("IPCREGS %08lx %08lx %08lx %08lx %08lx\r\n", (unsigned long)CH32RV_REG32(0xE000D000u),
                       (unsigned long)CH32RV_REG32(0xE000D010u), (unsigned long)CH32RV_REG32(0xE000D014u),
                       (unsigned long)CH32RV_REG32(0xE000D004u), (unsigned long)CH32RV_REG32(0xE000D008u));
}

static void ipc_check(uint32_t n)
{
    ipc_v5f_last = ipc_v5f_cause = ipc_v5f_core = ipc_v3f_cause = ipc_v3f_core = ipc_v3f_count = 0;
    uint32_t stale;
    while (CH32RV.ipcReceive(stale)) {
    }
    if (!cores_start(ipc_v3f)) {
        CONSOLE.printf("IPC V5F BUSY\r\n");
        return;
    }
    cores_wait(&cores_done, 1, 1000);
    CH32RV.onIpcReceive(ipc_on_v5f);
    cores_step = 5;
    const bool to_v5f = cores_wait(&ipc_v5f_last, 0x11110000u, 200);
    cores_wait(&cores_done, 5, 1000);
    ipc_regs();
    uint32_t ok = 0;
    uint32_t took_first = 0;
    const uint32_t t0 = micros();
    for (uint32_t i = 1; i <= n; i++) {
        const uint32_t m = i * 2u;
        if (!CH32RV.ipcSend(m, 100)) {
            break;
        }
        if (i == 1u) {
            const uint32_t r0 = micros();
            ipc_regs();     /* before its answer can matter; its time is taken out of the total */
            took_first = micros() - r0;
        }
        if (!cores_wait(&ipc_v5f_last, m + 1u, 100)) {
            break;
        }
        ok++;
    }
    const uint32_t took = micros() - t0 - took_first;
    CH32RV.onIpcReceive(nullptr);
    cores_step = 2;
    cores_wait(&cores_done, 2, 1000);
    uint32_t polled = 0;
    const uint32_t start = millis();
    while (!CH32RV.ipcReceive(polled) && (uint32_t)(millis() - start) < 100u) {
        delayMicroseconds(2);
    }
    cores_finish(1000);
    CONSOLE.printf("IPC V5F %lu %lu %lu %08lx %lu %08lx %lu %lu %08lx %d\r\n", (unsigned long)n,
                       (unsigned long)ok, (unsigned long)took, (unsigned long)ipc_v3f_cause,
                       (unsigned long)ipc_v3f_core, (unsigned long)ipc_v5f_cause, (unsigned long)ipc_v5f_core,
                       (unsigned long)ipc_v3f_count, (unsigned long)polled, to_v5f ? 1 : 0);
}

/* ---- a USART on the V3F: begun there, its interrupts taken there ---- */
static arduino::CH32RVHardwareSerial *const cores_ports[] = {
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
    nullptr,
};
static const int CORES_PORTS = (int)(sizeof cores_ports / sizeof cores_ports[0]) - 1;

static int usart_irqn(uint8_t n)
{
    switch (n) {
#ifdef CH32RV_IRQN_USART1
    case 1: return CH32RV_IRQN_USART1;
#endif
#ifdef CH32RV_IRQN_USART2
    case 2: return CH32RV_IRQN_USART2;
#endif
#ifdef CH32RV_IRQN_USART3
    case 3: return CH32RV_IRQN_USART3;
#endif
#ifdef CH32RV_IRQN_USART4
    case 4: return CH32RV_IRQN_USART4;
#endif
#ifdef CH32RV_IRQN_USART5
    case 5: return CH32RV_IRQN_USART5;
#endif
#ifdef CH32RV_IRQN_USART6
    case 6: return CH32RV_IRQN_USART6;
#endif
#ifdef CH32RV_IRQN_USART7
    case 7: return CH32RV_IRQN_USART7;
#endif
#ifdef CH32RV_IRQN_USART8
    case 8: return CH32RV_IRQN_USART8;
#endif
    default: return -1;
    }
}

static int usart_rx_pin(uint8_t n)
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

static uint8_t cores_pattern(int i) { return (uint8_t)(0x55u ^ (uint8_t)(i * 37u)); }

static int cores_port;     /* the port the V3F function works on */

/* Receive on the V3F what this side sends on the RX pad, as selfcheck's receive() does; counts into
 * cores_result[5] (received) and [6] (matching). */
static void serial_v3f_take(arduino::CH32RVHardwareSerial &port, bool &synced)
{
    while (port.available()) {
        const int c = port.read();
        if (!synced && c == 0xFF) {
            synced = true;
            continue;
        }
        synced = true;
        cores_result[6] = cores_result[6] + (c == (int)cores_pattern((int)cores_result[5]) ? 1u : 0u);
        cores_result[5] = cores_result[5] + 1u;
    }
}

/* On the V3F: TX of 64 bytes at 115200 (the TXE interrupt drains the ring), which core the USART's interrupt is
 * allocated to, then RX of 16 bytes at 9600 sent on its own RX pad from here as a GPIO (selfcheck's receive(): the
 * RXNE interrupt fills the ring). cores_result: [0] USART number, [1] bytes sent, [2] us to the last stop bit,
 * [3] PFIC_IALLOCR's bit for its interrupt (0 = the V3F), [4] 1 when the RX pad is held (not driven),
 * [5] received, [6] matching, [7] takeErrors(). */
static void serial_v3f(void *)
{
    arduino::CH32RVHardwareSerial &port = *cores_ports[cores_port];
    port.begin(115200);
    const uint8_t number = port.peripheral();
    cores_result[0] = number;
    if (!port || !number) {
        port.end();
        return;
    }
    const int irqn = usart_irqn(number);
    cores_result[3] = irqn >= 0 ? (*(volatile uint8_t *)(0xE000E600u + (uint32_t)irqn) & 1u) : 9u;
    uint32_t sent = 0;
    const uint32_t t0 = micros();
    for (int i = 0; i < 64; i++) {
        sent += (uint32_t)port.write(cores_pattern(i));
    }
    port.flush();
    cores_result[2] = micros() - t0;
    cores_result[1] = sent;

    const int pin = usart_rx_pin(number);
    if (pin < 0) {
        cores_result[4] = 1;
        port.end();
        return;
    }
    const pin_size_t p = (pin_size_t)pin;
    pinMode(p, INPUT_PULLUP);
    delay(1);
    const int up = digitalRead(p);
    pinMode(p, INPUT_PULLDOWN);
    delay(1);
    const int down = digitalRead(p);
    pinMode(p, INPUT);
    if (up == down) {
        cores_result[4] = 1;
        port.end();
        return;
    }
    port.begin(9600);
    digitalWrite(p, HIGH);
    pinMode(p, OUTPUT);
    digitalWrite(p, HIGH);
    delay(5);
    while (port.available()) {
        port.read();
    }
    port.takeErrors();
    bool synced = false;
    for (int i = -1; i < 16; i++) {
        const uint16_t frame = i < 0 ? 0x3FEu : (uint16_t)(0x200u | ((uint16_t)cores_pattern(i) << 1));
        noInterrupts();
        const uint32_t s = micros();
        for (int b = 0; b < 10; b++) {
            digitalWrite(p, (frame >> b) & 1u ? HIGH : LOW);
            while ((uint32_t)(micros() - s) < (uint32_t)((b + 1) * 1000000UL / 9600UL)) {
            }
        }
        interrupts();
        delayMicroseconds(200);
        serial_v3f_take(port, synced);
        if (i < 0) {
            port.takeErrors();
        }
    }
    delay(5);
    serial_v3f_take(port, synced);
    cores_result[7] = port.takeErrors();
    pinMode(p, INPUT);
    port.end();
}

/* V3FPORT <USARTn> <its RX pin or -1>, learnt on the V5F (begin() and end()). */
static void v3f_port(int k)
{
    if (k < 0 || k >= CORES_PORTS) {
        CONSOLE.printf("V3FPORT 0 -1\r\n");
        return;
    }
    cores_ports[k]->begin(9600);
    const uint8_t number = cores_ports[k]->peripheral();
    cores_ports[k]->end();
    CONSOLE.printf("V3FPORT %u %d\r\n", number, number ? usart_rx_pin(number) : -1);
}

/* V3FSER <USARTn> CLOSED | <USARTn> <sent> <us> <IALLOC> HELD | <USARTn> <sent> <us> <IALLOC> <received>
 * <matching> <errors hex> | 0 BUSY (the V3F did not start or return) */
static void v3f_serial(int k)
{
    if (k < 0 || k >= CORES_PORTS) {
        CONSOLE.printf("V3FSER 0 CLOSED\r\n");
        return;
    }
    cores_port = k;
    if (!cores_start(serial_v3f) || !cores_finish(5000)) {
        CONSOLE.printf("V3FSER 0 BUSY\r\n");
        return;
    }
    const uint32_t r0 = cores_result[0], r1 = cores_result[1], r2 = cores_result[2], r3 = cores_result[3];
    if (!r1 && !r2) {
        CONSOLE.printf("V3FSER %lu CLOSED\r\n", (unsigned long)r0);
    } else if (cores_result[4]) {
        CONSOLE.printf("V3FSER %lu %lu %lu %lu HELD\r\n", (unsigned long)r0, (unsigned long)r1,
                           (unsigned long)r2, (unsigned long)r3);
    } else {
        CONSOLE.printf("V3FSER %lu %lu %lu %lu %lu %lu %lx\r\n", (unsigned long)r0, (unsigned long)r1,
                           (unsigned long)r2, (unsigned long)r3, (unsigned long)cores_result[5],
                           (unsigned long)cores_result[6], (unsigned long)cores_result[7]);
    }
}

#else   /* CPU Core = V3F: one core runs the sketch, the V5F sleeps */

/* HSEM V3F <take> <again> <release> <release again> <take(20 ms)> <raw read, hex> */
static void hsem_check()
{
    const uint32_t raw = cores_raw_lock();
    const int a = CH32RV.hsemTryTake(CORES_HSEM_CH);
    const int b = CH32RV.hsemTryTake(CORES_HSEM_CH);
    const int c = CH32RV.hsemRelease(CORES_HSEM_CH);
    const int d = CH32RV.hsemRelease(CORES_HSEM_CH);
    const int e = CH32RV.hsemTake(CORES_HSEM_CH, 20);
    CH32RV.hsemRelease(CORES_HSEM_CH);
    CONSOLE.printf("HSEM V3F %d %d %d %d %d %08lx\r\n", a, b, c, d, e, (unsigned long)raw);
}

/* IPC V3F <send> <onReceive> <receive>: no other core, all 0. */
static void ipc_check(uint32_t)
{
    uint32_t m;
    const int s = CH32RV.ipcSend(1, 10);
    const int o = CH32RV.onIpcReceive(nullptr);
    const int r = CH32RV.ipcReceive(m);
    CONSOLE.printf("IPC V3F %d %d %d\r\n", s, o, r);
}
#endif
#endif

/* CORES V5F <ports> (two cores: the sketch on the V5F, the V3F to start) | CORES V3F (CPU Core = V3F) | CORES NONE */
static void cores_mode()
{
#if defined(CH32RV_HAS_V3F)
    CONSOLE.printf("CORES V5F %d\r\n", CORES_PORTS);
#elif defined(CH32RV_HAS_HSEM)
    CONSOLE.printf("CORES V3F\r\n");
#else
    CONSOLE.printf("CORES NONE\r\n");
#endif
}

static void hexIn(const char *hex, uint8_t *out)
{
    for (size_t i = 0; hex[2 * i]; i++) {
        char two[3] = {hex[2 * i], hex[2 * i + 1], 0};
        out[i] = (uint8_t)strtoul(two, nullptr, 16);
    }
}

static void ecdcCheck()
{
    CH32RVEcdc ecdc;
    uint8_t probe[16] = {};
    if (!ecdc.begin(CH32RVEcdcAlgorithm::Aes, probe, 16)) {
        CONSOLE.printf("ECDC NONE\r\n");
        return;
    }
    static const struct {
        const char *name;
        CH32RVEcdcAlgorithm algorithm;
        const char *key, *plain, *cipher;
    } ecb[] = {
        {"aes128", CH32RVEcdcAlgorithm::Aes, "000102030405060708090a0b0c0d0e0f", "00112233445566778899aabbccddeeff",
         "69c4e0d86a7b0430d8cdb78070b4c55a"},
        {"aes192", CH32RVEcdcAlgorithm::Aes, "000102030405060708090a0b0c0d0e0f1011121314151617",
         "00112233445566778899aabbccddeeff", "dda97ca4864cdfe06eaf70a0ec0d7191"},
        {"aes256", CH32RVEcdcAlgorithm::Aes, "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f",
         "00112233445566778899aabbccddeeff", "8ea2b7ca516745bfeafc49904b496089"},
        {"sm4", CH32RVEcdcAlgorithm::Sm4, "0123456789abcdeffedcba9876543210", "0123456789abcdeffedcba9876543210",
         "681edf34d206965e86b3e94f536e4246"},
    };
    alignas(32) static uint8_t key[32], plain[96], cipher[96], out[96];
    int right = 0, total = 0;
    char wrong[160] = "";
    auto check = [&](const char *name, bool ok) {
        total++;
        if (ok) {
            right++;
        } else if (strlen(wrong) + strlen(name) + 2 < sizeof wrong) {
            strcat(wrong, " ");
            strcat(wrong, name);
        }
    };
    for (const auto &v : ecb) {
        hexIn(v.key, key);
        hexIn(v.plain, plain);
        hexIn(v.cipher, cipher);
        const bool begun = ecdc.begin(v.algorithm, key, strlen(v.key) / 2);
        memset(out, 0, 16);
        check(v.name, begun && ecdc.encrypt(plain, out, 16) && !memcmp(out, cipher, 16));
        memset(out, 0, 16);
        char back[16];
        snprintf(back, sizeof back, "%s-dec", v.name);
        check(back, begun && ecdc.decrypt(cipher, out, 16) && !memcmp(out, plain, 16));
    }
    /* ECB over three blocks: a pair memory to memory and one through the registers */
    hexIn(ecb[0].key, key);
    for (int k = 0; k < 3; k++) {
        hexIn(ecb[0].plain, plain + 16 * k);
        hexIn(ecb[0].cipher, cipher + 16 * k);
    }
    memset(out, 0xEE, sizeof out);
    check("ecb-48", ecdc.begin(CH32RVEcdcAlgorithm::Aes, key, 16) && ecdc.encrypt(plain, out, 48) && !memcmp(out, cipher, 48) &&
                        out[48] == 0xEE);
    /* SP 800-38A F.5.1 */
    uint8_t iv[16];
    hexIn("2b7e151628aed2a6abf7158809cf4f3c", key);
    hexIn("f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff", iv);
    hexIn("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51"
          "30c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710", plain);
    hexIn("874d6191b620e3261bef6864990db6ce9806f66b7970fdff8617187bb9fffdff"
          "5ae4df3edbd5d35e5b4f09020db03eab1e031dda2fbe03d1792170a0f3009cee", cipher);
    const bool begun = ecdc.begin(CH32RVEcdcAlgorithm::Aes, key, 16);
    memset(out, 0, sizeof out);
    check("ctr", begun && ecdc.ctr(iv, plain, out, 64) && !memcmp(out, cipher, 64));
    static uint8_t shifted[68];
    memcpy(shifted + 1, plain, 64);
    memset(out, 0, sizeof out);
    check("ctr-unaligned", begun && ecdc.ctr(iv, shifted + 1, out + 1, 64) && !memcmp(out + 1, cipher, 64));
    memset(out, 0xEE, sizeof out);
    check("ctr-16off", begun && ecdc.ctr(iv, plain, out + 16, 64) && !memcmp(out + 16, cipher, 64) && out[15] == 0xEE &&
                           out[80] == 0xEE);
    memset(out, 0xEE, sizeof out);
    check("ctr-50", begun && ecdc.ctr(iv, plain, out, 50) && !memcmp(out, cipher, 50) && out[50] == 0xEE);
    memcpy(out, cipher, 64);
    check("ctr-inplace", begun && ecdc.ctr(iv, out, out, 64) && !memcmp(out, plain, 64));
    ecdc.end();
    CONSOLE.printf("ECDC %d %d%s\r\n", right, total, wrong);
}

static uint16_t to565(uint32_t c)
{
    return (uint16_t)(((c >> 19) & 0x1Fu) << 11 | ((c >> 10) & 0x3Fu) << 5 | ((c >> 3) & 0x1Fu));
}

static uint32_t from565(uint16_t p)
{
    const uint32_t r = p >> 11, g = (p >> 5) & 0x3Fu, b = p & 0x1Fu;
    return 0xFF000000u | ((r << 3) | (r >> 2)) << 16 | ((g << 2) | (g >> 4)) << 8 | ((b << 3) | (b >> 2));
}

static void gphaCheck()
{
    CH32RVGpha gpha;
    alignas(4) static uint16_t fb16[16 * 8];
    alignas(4) static uint32_t fb32[16 * 8], src32[6 * 4], fg[16], bg[16];
    alignas(4) static uint16_t src16[6 * 4];
    CH32RVGpha::Surface s16{fb16, CH32RVGphaFormat::Rgb565, 16}, s32{fb32, CH32RVGphaFormat::Argb8888, 16};
    for (auto &v : fb16) {
        v = 0xEEEE;
    }
    if (!gpha.fill(s16, 3, 2, 5, 3, 0xFF2040C0)) {
        CONSOLE.printf("GPHA NONE\r\n");
        return;
    }
    int right = 0, total = 0;
    char wrong[160] = "";
    auto check = [&](const char *name, bool ok) {
        total++;
        if (ok) {
            right++;
        } else if (strlen(wrong) + strlen(name) + 2 < sizeof wrong) {
            strcat(wrong, " ");
            strcat(wrong, name);
        }
    };
    auto inside = [](int x, int y, int x0, int y0, int w, int h) { return x >= x0 && x < x0 + w && y >= y0 && y < y0 + h; };
    bool ok = true;
    for (int y = 0; y < 8; y++) {
        for (int x = 0; x < 16; x++) {
            ok &= fb16[y * 16 + x] == (inside(x, y, 3, 2, 5, 3) ? to565(0xFF2040C0) : 0xEEEE);
        }
    }
    check("fill565", ok);
    for (auto &v : fb32) {
        v = 0xEEEEEEEE;
    }
    ok = gpha.fill(s32, 0, 5, 16, 2, 0x80A0B0C0);
    for (int y = 0; y < 8; y++) {
        for (int x = 0; x < 16; x++) {
            ok &= fb32[y * 16 + x] == (inside(x, y, 0, 5, 16, 2) ? 0x80A0B0C0u : 0xEEEEEEEEu);
        }
    }
    check("fill8888", ok);
    uint32_t seed = 12345;
    auto next = [&]() { seed = seed * 1103515245u + 12345u; return seed; };
    for (auto &v : src32) {
        v = next();
    }
    for (auto &v : fb16) {
        v = 0xEEEE;
    }
    ok = gpha.copy(CH32RVGpha::Surface{src32, CH32RVGphaFormat::Argb8888, 6}, 1, 1, s16, 9, 4, 5, 3);
    for (int y = 0; y < 8; y++) {
        for (int x = 0; x < 16; x++) {
            const uint16_t want = inside(x, y, 9, 4, 5, 3) ? to565(src32[(y - 4 + 1) * 6 + (x - 9 + 1)]) : 0xEEEE;
            ok &= fb16[y * 16 + x] == want;
        }
    }
    check("copy8888to565", ok);
    for (auto &v : src16) {
        v = (uint16_t)next();
    }
    for (auto &v : fb32) {
        v = 0xEEEEEEEE;
    }
    ok = gpha.copy(CH32RVGpha::Surface{src16, CH32RVGphaFormat::Rgb565, 6}, 0, 0, s32, 2, 1, 6, 4);
    for (int y = 0; y < 8; y++) {
        for (int x = 0; x < 16; x++) {
            const uint32_t want = inside(x, y, 2, 1, 6, 4) ? from565(src16[(y - 1) * 6 + (x - 2)]) : 0xEEEEEEEEu;
            ok &= fb32[y * 16 + x] == want;
        }
    }
    check("copy565to8888", ok);
    {
        alignas(4) static uint32_t palette[256];
        alignas(4) static uint8_t idx[6 * 4];
        for (auto &v : palette) {
            v = next() | 0xFF000000u;
        }
        for (auto &v : idx) {
            v = (uint8_t)(next() >> 24);
        }
        for (auto &v : fb16) {
            v = 0xEEEE;
        }
        ok = gpha.setPalette(palette, 256) &&
             gpha.copy(CH32RVGpha::Surface{idx, CH32RVGphaFormat::L8, 6}, 0, 0, s16, 4, 2, 6, 4);
        for (int y = 0; y < 8; y++) {
            for (int x = 0; x < 16; x++) {
                const uint16_t want = inside(x, y, 4, 2, 6, 4) ? to565(palette[idx[(y - 2) * 6 + (x - 4)]]) : 0xEEEE;
                ok &= fb16[y * 16 + x] == want;
            }
        }
        check("copyL8to565", ok);
    }
    {
        alignas(4) static uint8_t alpha[8];
        for (auto &v : alpha) {
            v = (uint8_t)(next() >> 24);
        }
        for (auto &v : fb32) {
            v = 0xEEEEEEEE;
        }
        ok = gpha.setLayerColor(0x3366CC) &&
             gpha.copy(CH32RVGpha::Surface{alpha, CH32RVGphaFormat::A8, 8}, 0, 0, s32, 4, 6, 8, 1);
        for (int y = 0; y < 8; y++) {
            for (int x = 0; x < 16; x++) {
                const uint32_t want = inside(x, y, 4, 6, 8, 1) ? (uint32_t)alpha[x - 4] << 24 | 0x3366CCu : 0xEEEEEEEEu;
                ok &= fb32[y * 16 + x] == want;
            }
        }
        check("copyA8to8888", ok);
    }
    for (uint8_t global : {(uint8_t)255, (uint8_t)128}) {
        for (int i = 0; i < 16; i++) {
            fg[i] = next();
            bg[i] = next() | 0xFF000000u;
        }
        for (auto &v : fb32) {
            v = 0xEEEEEEEE;
        }
        ok = gpha.blend(CH32RVGpha::Surface{fg, CH32RVGphaFormat::Argb8888, 16}, 0, 0, CH32RVGpha::Surface{bg, CH32RVGphaFormat::Argb8888, 16},
                        0, 0, s32, 0, 3, 16, 1, global);
        for (int y = 0; y < 8; y++) {
            for (int x = 0; x < 16; x++) {
                const uint32_t got = fb32[y * 16 + x];
                if (y != 3) {
                    ok &= got == 0xEEEEEEEEu;
                    continue;
                }
                const uint32_t a = (fg[x] >> 24) * global / 255u;
                for (int sh = 0; sh < 24; sh += 8) {
                    const int f = (fg[x] >> sh) & 0xFF, b = (bg[x] >> sh) & 0xFF;
                    const int want = (int)((a * f + (255u - a) * b) / 255u), c = (got >> sh) & 0xFF;
                    ok &= c >= want - 3 && c <= want + 1;
                }
            }
        }
        check(global == 255 ? "blend" : "blend-global", ok);
    }
    /* The Async forms: copyAsync() / blendAsync() give what copy() / blend() gave; a 160 x 120 RGB565 fill (38 KB)
     * runs while the CPU counts, onDone() once; pause() holds it (busy, the last pixel not yet written, fill()
     * refused), resume() lets it end; abort() stops one with no onDone(). */
    {
        static volatile uint32_t done;
        gpha.onDone([] { done = done + 1u; });
        alignas(4) static uint32_t want32[16 * 8];
        CH32RVGpha::Surface fgs{fg, CH32RVGphaFormat::Argb8888, 16}, bgs{bg, CH32RVGphaFormat::Argb8888, 16};
        for (auto &v : fb32) {
            v = 0xEEEEEEEE;
        }
        gpha.blend(fgs, 0, 0, bgs, 0, 0, s32, 0, 3, 16, 1, 200);
        memcpy(want32, fb32, sizeof fb32);
        for (auto &v : fb32) {
            v = 0xEEEEEEEE;
        }
        done = 0;
        ok = gpha.blendAsync(fgs, 0, 0, bgs, 0, 0, s32, 0, 3, 16, 1, 200) && gpha.wait() &&
             !memcmp(want32, fb32, sizeof fb32) && done == 1u;
        check("blendAsync", ok);
        alignas(4) static uint16_t want16[16 * 8];
        CH32RVGpha::Surface src{src32, CH32RVGphaFormat::Argb8888, 6};
        for (auto &v : fb16) {
            v = 0xEEEE;
        }
        gpha.copy(src, 0, 0, s16, 5, 2, 6, 4);
        memcpy(want16, fb16, sizeof fb16);
        for (auto &v : fb16) {
            v = 0xEEEE;
        }
        ok = gpha.copyAsync(src, 0, 0, s16, 5, 2, 6, 4) && gpha.wait() && !memcmp(want16, fb16, sizeof fb16) &&
             done == 2u;
        check("copyAsync", ok);

        const size_t n = 160u * 120u;
        uint16_t *big = (uint16_t *)malloc(n * 2u);
        if (big) {
            CH32RVGpha::Surface sb{big, CH32RVGphaFormat::Rgb565, 160};
            memset(big, 0, n * 2u);
            done = 0;
            uint32_t turns = 0;
            ok = gpha.fillAsync(sb, 0, 0, 160, 120, 0xFF2040C0);
            while (gpha.busy()) {
                turns++;
            }
            bool all = true;
            for (size_t i = 0; i < n; i++) {
                all &= big[i] == to565(0xFF2040C0);
            }
            check("fillAsync", ok && all && done == 1u && turns > 100u && gpha.wait());

            ok = gpha.fillAsync(sb, 0, 0, 160, 120, 0xFFC04020) && gpha.pause();
            delayMicroseconds(1000);
            const bool held = gpha.busy() && big[n - 1u] == to565(0xFF2040C0) && done == 1u && !gpha.wait() &&
                              !gpha.fill(sb, 0, 0, 1, 1, 0) && !gpha.pause();
            ok = ok && held && gpha.resume() && gpha.wait() && done == 2u;
            all = true;
            for (size_t i = 0; i < n; i++) {
                all &= big[i] == to565(0xFFC04020);
            }
            check("pause", ok && all);

            ok = gpha.fillAsync(sb, 0, 0, 160, 120, 0xFF000000);
            gpha.abort();
            delayMicroseconds(1000);
            check("abort", ok && !gpha.busy() && done == 2u && big[n - 1u] == to565(0xFFC04020) &&
                               gpha.fill(sb, 0, 0, 2, 1, 0xFFFFFFFF) && big[0] == 0xFFFF);
            free(big);
        }
        gpha.onDone(nullptr);
    }
    CONSOLE.printf("GPHA %d %d%s\r\n", right, total, wrong);
}


#if defined(CH32RV_CMP_TARGETS)
/* cmptim: CMP1's output into a timer (setOutputTarget()). The first capture channel the variant
 * lists: its input capture times + driven high every 400 us (rising edges); then, where there is
 * one, a break input: MOE falls when + goes high. */
static void cmptim(int plus, int minus, int want_timer, int want_channel)
{
    struct T { uint8_t unit, timer, channel, value; };
    static const T targets[] = CH32RV_CMP_TARGETS;
    const T *cap = nullptr, *brk = nullptr;
    for (const T &t : targets) {
        if (t.unit != 1 || t.timer > 12 || !ch32rv_timer_capability_for(t.timer)) {
            continue;
        }
        if (want_timer >= 0 && t.channel && (t.timer != want_timer || t.channel != want_channel)) {
            continue;
        }
        if (t.channel && !cap) {
            cap = &t;
        }
        if (!t.channel && !brk) {
            brk = &t;
        }
    }
    if (!cap) {
        CONSOLE.printf("CMPTIM NONE\r\n");
        return;
    }
    const bool pad = minus >= 0;
    /* + high with - low, and the other way (a pad held still would leave + and - level at 0 V) */
    auto level = [&](bool high) {
        digitalWrite(plus, high ? HIGH : LOW);
        if (pad) {
            digitalWrite(minus, high ? LOW : HIGH);
        }
    };
    pinMode(plus, OUTPUT);
    if (pad) {
        pinMode(minus, OUTPUT);
    }
    level(false);
    CH32RVComparator cmp(1);
    bool ok = cmp.begin(plus, minus, -1) && cmp.setOutputTarget(cap->timer, cap->channel);
    const CH32RVTimerCapability *c = ch32rv_timer_capability_for(cap->timer);
    CH32RV_REG32(c->clock_enable_address) |= c->clock_enable_mask;
    const uint32_t b = c->register_base;
    const uint8_t ch = cap->channel;
    const uint32_t ccmr = b + (ch <= 2 ? 0x18 : 0x1C);
    /* the timer put back afterwards: a channel left as an input makes its CHxCVR read-only for the next test */
    const uint16_t saved[5] = {CH32RV_REG16(b + 0x00), CH32RV_REG16(ccmr), CH32RV_REG16(b + 0x20),
                               CH32RV_REG16(b + 0x28), CH32RV_REG16(b + 0x2C)};
    CH32RV_REG16(b + 0x00) = 0;
    CH32RV_REG16(b + 0x28) = (uint16_t)(ch32rv_timer_clock_hz(cap->timer) / 1000000u - 1u);   /* 1 us */
    CH32RV_REG16(b + 0x2C) = 0xFFFF;
    const unsigned at = (ch - 1u) % 2u * 8u;
    CH32RV_REG16(ccmr) = (uint16_t)((CH32RV_REG16(ccmr) & ~(0xFFu << at)) | 1u << at);   /* CCxS 01: TIx */
    CH32RV_REG16(b + 0x20) = (uint16_t)(1u << (4u * (ch - 1u)));                         /* CCxE, rising */
    CH32RV_REG16(b + 0x14) = 1;                                                          /* UG */
    CH32RV_REG16(b + 0x10) = 0;
    CH32RV_REG16(b + 0x00) = 1;                                                          /* CEN */
    uint16_t at_us[6];
    int got = 0;
    for (int k = 0; k < 6; k++) {
        level(true);
        delayMicroseconds(200);
        if (CH32RV_REG16(b + 0x10) & (1u << ch)) {
            at_us[got++] = CH32RV_REG16(b + 0x34 + 4u * (ch - 1u));   /* reading CHxCVR clears CCxIF */
        }
        level(false);
        delayMicroseconds(200);
    }
    CH32RV_REG16(b + 0x00) = 0;
    CH32RV_REG16(b + 0x20) = 0;
    CH32RV_REG16(ccmr) = saved[1];
    CH32RV_REG16(b + 0x20) = saved[2];
    CH32RV_REG16(b + 0x28) = saved[3];
    CH32RV_REG16(b + 0x2C) = saved[4];
    CH32RV_REG16(b + 0x14) = 1;
    CH32RV_REG16(b + 0x10) = 0;
    CH32RV_REG16(b + 0x00) = saved[0];
    CONSOLE.printf("CMPTIM %d %u %u %d", ok, cap->timer, ch, got);
    for (int k = 1; k < got; k++) {
        CONSOLE.printf(" %u", (uint16_t)(at_us[k] - at_us[k - 1]));
    }
    CONSOLE.printf("\r\n");
    /* break: TIM's BDTR (0x44) MOE 15, BKP 13 (high), BKE 12; BIF is INTFR bit 7 */
    if (brk && ok) {
        const CH32RVTimerCapability *bc = ch32rv_timer_capability_for(brk->timer);
        CH32RV_REG32(bc->clock_enable_address) |= bc->clock_enable_mask;
        const uint32_t bb = bc->register_base;
        ok = cmp.setOutputTarget(brk->timer, CH32RVComparator::BREAK);
        delayMicroseconds(50);
        CH32RV_REG16(bb + 0x10) = 0;
        CH32RV_REG16(bb + 0x44) = 0xB000;
        delayMicroseconds(50);
        const uint16_t before = CH32RV_REG16(bb + 0x44);
        level(true);
        delayMicroseconds(50);
        const uint16_t after = CH32RV_REG16(bb + 0x44), flags = CH32RV_REG16(bb + 0x10);
        level(false);
        CH32RV_REG16(bb + 0x44) = 0;
        CH32RV_REG16(bb + 0x10) = 0;
        CONSOLE.printf("CMPBRK %d %u %u %u %u\r\n", ok, brk->timer, (before >> 15) & 1u, (after >> 15) & 1u,
                       (flags >> 7) & 1u);
    } else {
        CONSOLE.printf("CMPBRK NONE\r\n");
    }
    cmp.end();
    pinMode(plus, INPUT);
    if (pad) {
        pinMode(minus, INPUT);
    }
}
#endif

static void reply(char *command)
{
    char *argv[8];
    int argc = 0;
    for (char *t = strtok(command, " "); t && argc < 8; t = strtok(nullptr, " ")) {
        argv[argc++] = t;
    }
    if (!argc) {
        return;
    }
    if (!strcmp(argv[0], "ready") && argc == 2) {
        CONSOLE.printf("READY %s %s\r\n", argv[1], BENCH_BUILD_ID);
    } else if (!strcmp(argv[0], "opapads")) {
#if defined(CH32RV_OPA_PADS) && defined(NUM_ANALOG_INPUTS)
        struct Pad { uint8_t unit, role, index, pin; };
        static const Pad table[] = CH32RV_OPA_PADS;
        CONSOLE.print("OPAPADS");
        for (const Pad &e : table) {
            if (e.unit == 1) {
                CONSOLE.printf(" %d:%d", e.role, e.pin);
            }
        }
        CONSOLE.print("\r\n");
#else
        CONSOLE.printf("OPAPADS NONE\r\n");
#endif
    } else if (!strcmp(argv[0], "opa") && argc == 4) {
        /* opa <+ pin> <- pin, or g<gain> for the PGA> <out pin> */
        const int plus = atoi(argv[1]), out = atoi(argv[3]);
        const bool pga = argv[2][0] == 'g';
        const int minus = pga ? -1 : atoi(argv[2]);
        CH32RVOpamp opa(1);
        pinMode(plus, OUTPUT);
        if (!pga) {
            pinMode(minus, OUTPUT);
        }
        const bool ok = pga ? opa.beginPga(plus, (uint8_t)atoi(argv[2] + 1), out) : opa.begin(plus, minus, out);
        int level[2];
        for (int k = 0; k < 2; k++) {
            digitalWrite(plus, k ? LOW : HIGH);
            if (!pga) {
                digitalWrite(minus, k ? HIGH : LOW);
            }
            delay(2);
            level[k] = analogRead(out);
        }
        opa.end();
        pinMode(plus, INPUT);
        if (!pga) {
            pinMode(minus, INPUT);
        }
        CONSOLE.printf("OPA %d %d %d\r\n", ok ? 1 : 0, level[0], level[1]);
    } else if (!strcmp(argv[0], "cmppads")) {
#if defined(CH32RV_CMP_PADS)
        struct Pad { uint8_t unit, role, value, af, pin; };
        static const Pad table[] = CH32RV_CMP_PADS;
        CONSOLE.print("CMPPADS");
        for (const Pad &e : table) {
            if (e.unit == 1) {
                CONSOLE.printf(" %d:%d", e.role, e.pin);
            }
        }
        CONSOLE.print("\r\n");
#else
        CONSOLE.printf("CMPPADS NONE\r\n");
#endif
#if defined(CH32RV_CMP_PADS)   /* the rest of the comparator's commands: cmppads says NONE without one */
    } else if (!strcmp(argv[0], "cmp") && argc == 4) {
        /* cmp <+ pin> <- pin> <out pin, -1 none> */
        const int plus = atoi(argv[1]), minus = atoi(argv[2]), out = atoi(argv[3]);
        CH32RVComparator cmp(1);
        const bool pad = minus >= 0;            /* - may be CH32RVComparator::REFERENCE (-3) */
        pinMode(plus, OUTPUT);
        digitalWrite(plus, LOW);
        if (pad) {
            pinMode(minus, OUTPUT);
            digitalWrite(minus, HIGH);
        }
        const bool ok = cmp.begin(plus, minus, out);
        cmp_edges = 0;
        if (ok && out >= 0) {
            attachInterrupt(digitalPinToInterrupt(out), cmp_edge, CHANGE);
        }
        int level[2];
        for (int k = 0; k < 2; k++) {
            delay(1);
            /* k 0: + high, - low; k 1: the other way */
            digitalWrite(plus, k ? LOW : HIGH);
            if (pad) {
                digitalWrite(minus, k ? HIGH : LOW);
            }
            delay(1);
            level[k] = cmp.read();
        }
        if (ok && out >= 0) {
            detachInterrupt(digitalPinToInterrupt(out));
        }
        cmp.end();
        pinMode(plus, INPUT);
        if (pad) {
            pinMode(minus, INPUT);
        }
        CONSOLE.printf("CMP %d %d %d %d\r\n", ok ? 1 : 0, level[0], level[1], (int)cmp_edges);
    } else if (!strcmp(argv[0], "cmpwake") && argc == 3) {
#if defined(CH32RV_EXTI_COMP_WAKEUP)
        const int plus = atoi(argv[1]), minus = atoi(argv[2]);
        static const int modes[3] = {RISING, FALLING, CHANGE};
        CH32RVComparator cmp(1);
        pinMode(plus, OUTPUT);
        pinMode(minus, OUTPUT);
        digitalWrite(plus, LOW);
        digitalWrite(minus, HIGH);
        const bool begun = cmp.begin(plus, minus, -1);
        CONSOLE.print("CMPWAKE");
        for (int mode : modes) {
            cmp_edges = 0;
            CH32RV.attachExtiLine(CH32RV_EXTI_COMP_WAKEUP, cmp_edge, RISING);
            const bool set = begun && cmp.setWakeupEdge(mode);
            delayMicroseconds(200);
            const uint16_t before = cmp_edges;      /* none from setting it up */
            for (int k = 0; k < 10; k++) {
                const bool up = !(k & 1);
                digitalWrite(plus, up ? HIGH : LOW);
                digitalWrite(minus, up ? LOW : HIGH);
                delayMicroseconds(200);
            }
            cmp.setWakeupEdge(0);
            CH32RV.detachExtiLine(CH32RV_EXTI_COMP_WAKEUP);
            CONSOLE.printf(" %d:%d", set ? 1 : 0, (int)(cmp_edges - before));
        }
        CONSOLE.print("\r\n");
        CH32RV.disableWakeup();
        cmp.end();
        pinMode(plus, INPUT);
        pinMode(minus, INPUT);
#else
        CONSOLE.printf("CMPWAKE NONE\r\n");
#endif
    } else if (!strcmp(argv[0], "cmptargets")) {
        /* CMP1's timer capture targets: CMPTARGETS <timer>.<channel>... (none: CMPTARGETS) */
        CONSOLE.printf("CMPTARGETS");
#if defined(CH32RV_CMP_TARGETS)
        struct T { uint8_t unit, timer, channel, value; };
        static const T targets[] = CH32RV_CMP_TARGETS;
        for (const T &t : targets) {
            if (t.unit == 1 && t.channel && t.timer <= 12 && ch32rv_timer_capability_for(t.timer)) {
                CONSOLE.printf(" %u.%u", t.timer, t.channel);
            }
        }
#endif
        CONSOLE.printf("\r\n");
    } else if (!strcmp(argv[0], "cmptim") && argc >= 3) {
#if defined(CH32RV_CMP_TARGETS)
        /* cmptim <+> <-> [timer.channel]: that capture target instead of the first */
        const char *dot = argc > 3 ? strchr(argv[3], '.') : nullptr;
        cmptim(atoi(argv[1]), atoi(argv[2]), dot ? atoi(argv[3]) : -1, dot ? atoi(dot + 1) : -1);
#else
        CONSOLE.printf("CMPTIM NONE\r\nCMPBRK NONE\r\n");
#endif
#endif
    } else if (!strcmp(argv[0], "pmp")) {
#if defined(CH32RV_IRQN_Ecall_U_Mode)
        alignas(64) static volatile uint32_t buf[16];
        const uint8_t free0 = ch32rv_pmp_free();
        if (!free0) {
            CONSOLE.printf("PMP NONE\r\n");
            return;
        }
        buf[0] = 0x1234u;
        uint32_t v = 0;
        const bool p1 = ch32rv_pmp_protect(buf, 64, CH32RV_PMP_READ);
        const bool r1 = ch32rv_fault_probe_load((uint32_t)(uintptr_t)&buf[0], &v) && v == 0x1234u;
        const bool w1 = !ch32rv_fault_probe_store((uint32_t)(uintptr_t)&buf[1], 5u);
        const bool u1 = ch32rv_pmp_unprotect(buf);
        const bool w2 = ch32rv_fault_probe_store((uint32_t)(uintptr_t)&buf[1], 5u) && buf[1] == 5u;
        const bool p2 = ch32rv_pmp_protect(buf, 64, 0);
        const bool r2 = !ch32rv_fault_probe_load((uint32_t)(uintptr_t)&buf[0], &v);
        ch32rv_pmp_unprotect(buf);
        /* 8-byte ranges, two words each, until protect() says false */
        unsigned taken = 0;
        while (taken < 8u && ch32rv_pmp_protect(&buf[2u * taken], 8, 0)) {
            taken++;
        }
        bool shift = taken > 0u;
        if (taken) {
            ch32rv_pmp_unprotect(&buf[0]);
            shift = ch32rv_fault_probe_load((uint32_t)(uintptr_t)&buf[0], &v) &&
                    (taken == 1u || !ch32rv_fault_probe_load((uint32_t)(uintptr_t)&buf[2u * (taken - 1u)], &v));
        }
        for (unsigned i = 1; i < taken; i++) {
            ch32rv_pmp_unprotect(&buf[2u * i]);
        }
        bool all = ch32rv_pmp_free() == free0;
        for (unsigned i = 0; i < 16u; i++) {
            all = ch32rv_fault_probe_load((uint32_t)(uintptr_t)&buf[i], &v) && all;
        }
        CONSOLE.printf("PMP %u %d %d %d %d %d %d %d %u %d %d\r\n", free0, p1, r1, w1, u1, w2, p2, r2, taken, shift, all);
#else
        CONSOLE.printf("PMP NONE\r\n");
#endif
    } else if (!strcmp(argv[0], "adcavg")) {
#if defined(CH32RV_ADC_AVERAGE)
        static uint16_t buf[2 * 64];
        CH32RVAdcStream adc;
        bool set = true, armed = false;
        uint16_t got[4] = {};
        uint32_t rate = 0;
        unsigned at0 = 0, mid = 0;          /* the callbacks: above * 10 + below */
        CONSOLE.flush();                    /* PB6 idle from here: the ADC reads it high */
        set = adc.begin(PA8, 100000) && adc.startContinuous(buf, 64);
        if (set) {
            rate = adc.sampleRate();
            for (int pass = 0; pass < 2; pass++) {
                set = adc.setMovingAverage(pass ? 1024 : 32) && set;
                if (!pass) {
                    delay(5);               /* settled on ch7 (0 V) */
                    avg_above = avg_below = 0;
                    armed = adc.onAverageOutside(1000, 3000, avg_outside);
                    delay(5);
                    at0 = avg_above * 10u + avg_below;
                }
                CH32RV_ADC_RSQR3 = 4u;      /* ch4, PB6: test only, its pad untouched */
                delay(pass ? 120 : 30);
                got[pass * 2] = adc.movingAverage();
                if (!pass) {
                    mid = avg_above * 10u + avg_below;
                }
                CH32RV_ADC_RSQR3 = 7u;      /* back to ch7, PA8 */
                delay(pass ? 120 : 30);
                got[pass * 2 + 1] = adc.movingAverage();
                if (!pass) {
                    adc.onAverageOutside(0, 0, nullptr);
                }
            }
        }
        adc.end();
        CONSOLE.printf("ADCAVG %d %d %u %u %u %u %lu %u %u %u %u\r\n", set ? 1 : 0, armed ? 1 : 0, got[0], got[1],
                       (unsigned)avg_above, (unsigned)avg_below, (unsigned long)rate, got[2], got[3], at0, mid);
#else
        CONSOLE.printf("ADCAVG NONE\r\n");
#endif
    } else if (!strcmp(argv[0], "optdata")) {
#if defined(CH32RV_VARIANT_CH32V003)
        CONSOLE.printf("OPTDATA NONE\r\n");   /* 16 KB: the bench's menus leave no room (84 B over) */
#else
        /* DATA1 written to 0x5A and read back, then put back as it was (0xFF unless a sketch wrote it) */
        const uint8_t was = ch32rv_option_data(1);
        const bool set = ch32rv_option_data_set(1, 0x5A);
        const uint8_t now = ch32rv_option_data(1);
        const bool back = ch32rv_option_data_set(1, was);
        CONSOLE.printf("OPTDATA %u %d %u %d %u %u\r\n", was, set, now, back, ch32rv_option_data(1),
                       ch32rv_option_user());
#endif
    } else if (!strcmp(argv[0], "gpha")) {
        gphaCheck();
    } else if (!strcmp(argv[0], "ecdc")) {
        ecdcCheck();
    } else if (!strcmp(argv[0], "canlb") && argc == 2) {
#if defined(CH32RV_CAN1_BASE)
        CAN.setLoopback(true, true);
        const bool ok = CAN.begin((uint32_t)atol(argv[1]));
        int right = 0;
        for (int i = 0; i < 20 && ok; i++) {
            uint8_t d[8];
            for (int k = 0; k < 8; k++) {
                d[k] = (uint8_t)(i * 31 + k);
            }
            const uint32_t id = (i & 1) ? CanExtendedId(0x1ABCDE0u + (uint32_t)i) : CanStandardId(0x100u + (uint32_t)i);
            const uint8_t len = (uint8_t)(i % 9);
            CAN.write(CanMsg(id, len, d));
            const uint32_t t0 = millis();
            while (!CAN.available() && millis() - t0 < 50u) {
            }
            if (CAN.available()) {
                const CanMsg m = CAN.read();
                right += m.id == id && m.data_length == len && !memcmp(m.data, d, len);
            }
        }
        CONSOLE.printf("CANLB %d %d %u %u\r\n", ok ? 1 : 0, right, CAN.txErrors(), CAN.rxErrors());
        CAN.end();
#else
        CONSOLE.printf("CANLB NONE\r\n");
#endif
    } else if (!strcmp(argv[0], "crc")) {
        crc_check();
    } else if (!strcmp(argv[0], "rng")) {
        rng_check();
#ifdef CH32RV_RNG_BASE
    } else if (!strcmp(argv[0], "rngmany")) {
        rng_many();
    } else if (!strcmp(argv[0], "rngboots")) {
        rng_boots_n = 0;
        rng_boots_on = RNG_BOOTS_ON;
        CONSOLE.flush();
        CH32RV.restart();
#else
    } else if (!strcmp(argv[0], "rngmany") || !strcmp(argv[0], "rngboots")) {
        CONSOLE.println("RNGMANY NONE");
#endif
#if SELFAPI_ADC
    } else if (!strcmp(argv[0], "adcpins")) {
        adc_pins();
    } else if (!strcmp(argv[0], "mv") && argc == 2) {
        mv_check(atoi(argv[1]));
#endif
#if defined(CH32RV_SLTIM_BASE)
    } else if (!strcmp(argv[0], "logic") && argc == 2) {
        logic_two(atoi(argv[1]));
#endif
#if SELFAPI_ADC_FAST
    } else if (!strcmp(argv[0], "fast") && argc == 3) {
        adc_fast(atoi(argv[1]), atoi(argv[2]));
#endif
#if SELFAPI_ADC_FOUR
    } else if (!strcmp(argv[0], "four") && (argc == 6 || argc == 8 || (argc == 3 && !strcmp(argv[1], "scan")))) {
        adc_four(argc, argv);
#endif
#if !SELFAPI_ADC
    } else if (!strcmp(argv[0], "adcpins")) {
        CONSOLE.printf("ADCPINS\r\n");
#endif
    } else if (!strcmp(argv[0], "dma")) {
        dma_check();
#if !defined(CH32RV_VARIANT_CH32V003)
    } else if (!strcmp(argv[0], "dmareq")) {
        dmareq_check();
#endif
    } else if (!strcmp(argv[0], "rvv")) {
        rvv_check();
    } else if (!strcmp(argv[0], "irqattach")) {
        irq_attach_check();
    } else if (!strcmp(argv[0], "vtf")) {
        vtf_check();
    } else if (!strcmp(argv[0], "prio")) {
        prio_check();
    } else if (!strcmp(argv[0], "cores")) {
        cores_mode();
#if defined(CH32RV_HAS_HSEM)
    } else if (!strcmp(argv[0], "hsem")) {
        hsem_check();
    } else if (!strcmp(argv[0], "ipc") && argc == 2) {
        ipc_check(strtoul(argv[1], nullptr, 10));
#endif
#if defined(CH32RV_HAS_V3F)
    } else if (!strcmp(argv[0], "heap")) {
        heap_check();
    } else if (!strcmp(argv[0], "v3fport") && argc == 2) {
        v3f_port(atoi(argv[1]));
    } else if (!strcmp(argv[0], "v3fser") && argc == 2) {
        v3f_serial(atoi(argv[1]));
#endif
    } else {
        CONSOLE.printf("UNKNOWN %s\r\n", argv[0]);
    }
}

void setup()
{
#ifdef CH32RV_RNG_BASE
    const bool boots = rng_boot();
#endif
    CONSOLE_BEGIN(115200);
#ifdef CH32RV_RNG_BASE
    if (boots) {
        CONSOLE.printf("RNGBOOTS %lu\r\n", (unsigned long)same_words(rng_boots, RNG_BOOTS));
    }
#endif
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
