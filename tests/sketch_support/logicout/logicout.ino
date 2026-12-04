/* CH32RVLogicOutput contracts (tests/instrumented/logicout): a counter put on
 * up to four pins of one port, which the probe captures and WireSkein judges
 * (pin k: a square at rate / 2^(k+1), half duty). Console on CONSOLE
 * (bench_console.h):
 *
 *   ready <nonce>              READY <nonce> <build id> <timer>
 *   lout <port> <mask> <rate>  LOUT <ok> <rate got>: the counter, 64 samples
 *                              round and round (startContinuous); bit k of the
 *                              counter on the k-th pin of mask (hex, bit n = Pxn)
 *   loutref <port> <mask> <rate>  LOUTREF <ok> <rate got>: the same counter,
 *                              its halves refilled by loop() (writeBuffer)
 *   loutstat                   LOUTSTAT <halves sent> <underruns>
 *   pace <port> <mask> <rate>  PACE <rate got> <samples moved in 200 ms x 5>:
 *                              the DMA's own count of what it sent, the
 *                              pattern left as it is
 *   burst <port> <mask>        BURST <rate>: playBurst() of 64 samples
 *   loutoff                    LOUTOFF: end(), the pins inputs again */
#include <Arduino.h>
#include <CH32RV.h>
#include "bench_console.h"
#include <CH32RVLogicOutput.h>
#include <stdlib.h>
#include <string.h>

#ifndef BENCH_BUILD_ID
#error BENCH_BUILD_ID must identify this compilation
#endif

#define SAMPLES 64u
static CH32RVLogicOutput out;
static uint32_t buf[SAMPLES];
static uint8_t pinsOf[4], nPins, portOf;
static uint16_t maskOf;
static bool refill;
static uint8_t next;
static char line[64];
static uint8_t used;

/* The counter's value on the chosen pins: bit k on the k-th pin. */
static uint32_t word(uint8_t value)
{
    uint16_t v = 0;
    for (uint8_t k = 0; k < nPins; k++) {
        if (value >> k & 1u) {
            v |= (uint16_t)(1u << pinsOf[k]);
        }
    }
    return out.sample(v);
}

static bool setup_pins(char *args, uint32_t *rate)
{
    char *end;
    const unsigned long port = strtoul(args, &end, 10);
    maskOf = (uint16_t)strtoul(end, &end, 16);
    if (rate) {
        *rate = strtoul(end, nullptr, 10);
    }
    portOf = (uint8_t)port;
    nPins = 0;
    for (uint8_t n = 0; n < 16u && nPins < 4u; n++) {
        if (maskOf >> n & 1u) {
            pinsOf[nPins++] = n;
        }
    }
    return port <= 5u && nPins;
}

static void reply(char *command)
{
    uint32_t rate = 0;
    if (strncmp(command, "ready ", 6) == 0) {
        CONSOLE.print("READY ");
        CONSOLE.print(command + 6);
        CONSOLE.print(' ');
        CONSOLE.print(BENCH_BUILD_ID);
        CONSOLE.print(' ');
        CONSOLE.println(CH32RVLogicOutput::timer());
    } else if (strncmp(command, "lout ", 5) == 0 || strncmp(command, "loutref ", 8) == 0) {
        refill = command[4] == 'r';
        if (!setup_pins(command + (refill ? 8 : 5), &rate)) {
            CONSOLE.println("ERROR ARGS");
            return;
        }
        const bool ok = out.begin((CH32RVLogicPort)portOf, rate, maskOf);
        for (uint32_t i = 0; i < SAMPLES; i++) {
            buf[i] = word((uint8_t)i);
        }
        next = (uint8_t)SAMPLES;
        const bool started = ok && out.startContinuous(buf, SAMPLES);
        CONSOLE.print(refill ? "LOUTREF " : "LOUT ");
        CONSOLE.print(started ? 1 : 0);
        CONSOLE.print(' ');
        CONSOLE.println(out.sampleRate());
    } else if (strcmp(command, "loutstat") == 0) {
        CONSOLE.print("LOUTSTAT ");
        CONSOLE.print(out.halvesSent());
        CONSOLE.print(' ');
        CONSOLE.println(out.underruns());
    } else if (strncmp(command, "pace ", 5) == 0) {
        if (!setup_pins(command + 5, &rate) || !out.begin((CH32RVLogicPort)portOf, rate, maskOf)) {
            CONSOLE.println("PACE 0 0");
            return;
        }
        for (uint32_t i = 0; i < SAMPLES; i++) {
            buf[i] = word((uint8_t)i);
        }
        refill = false;
        out.startContinuous(buf, SAMPLES);
        const uint32_t h0 = out.halvesSent(), t0 = millis();
        while (millis() - t0 < 200u) {
        }
        const uint32_t moved = (out.halvesSent() - h0) * (SAMPLES / 2u) * 5u;
        out.end();
        CONSOLE.print("PACE ");
        CONSOLE.print(out.sampleRate());
        CONSOLE.print(' ');
        CONSOLE.println(moved);
    } else if (strncmp(command, "burst ", 6) == 0) {
        if (!setup_pins(command + 6, nullptr) || !out.begin((CH32RVLogicPort)portOf, 1000, maskOf)) {
            CONSOLE.println("BURST 0");
            return;
        }
        for (uint32_t i = 0; i < SAMPLES; i++) {
            buf[i] = word((uint8_t)i);
        }
        const uint32_t r = out.playBurst(buf, (uint16_t)SAMPLES);
        out.end();
        CONSOLE.print("BURST ");
        CONSOLE.println(r);
    } else if (strcmp(command, "loutoff") == 0) {
        out.end();
        for (uint8_t k = 0; k < nPins; k++) {
            pinMode((pin_size_t)CH32RV_PIN(portOf, pinsOf[k]), INPUT);
        }
        CONSOLE.println("LOUTOFF");
    } else {
        CONSOLE.println("ERROR COMMAND");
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
    if (refill) {
        if (uint32_t *half = out.writeBuffer()) {
            for (uint32_t i = 0; i < SAMPLES / 2u; i++) {
                half[i] = word(next++);
            }
        }
    }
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
