/* The sizes CH32RV reports for this chip's memory (tests/instrumented/memory), no wiring. Console on CONSOLE
 * (bench_console.h):
 *
 *   ready <nonce>             READY <nonce> <build id>
 *   sizes                     SIZES <getRamSize()> <getRamChipSize()> <getStackSize()> <getFreeStack()>
 *                             <getHeapSize()> <getFreeHeap()> <getMaxAllocHeap()>
 *   min                       MIN <n> then getMinFreeHeap() at first, with n more bytes taken (half of what was
 *                             left), and with them given back, and getFreeHeap() at the second
 *   alloc                     ALLOC <the heap states where getMaxAllocHeap() was wrong> <states>: in each
 *                             (fresh, a hole, the top chunk free, almost full, full, a hole under a full top,
 *                             all freed) malloc(max) works (or max is 0 and nothing fits) and malloc(max + 1)
 *                             fails
 *
 * STARTUP comes first after every boot. */
#include <Arduino.h>
#include <CH32RV.h>
#include "bench_console.h"
#include <stdlib.h>
#include <string.h>

#ifndef BENCH_BUILD_ID
#define BENCH_BUILD_ID "unset"
#endif

static char line[48];
static uint8_t used;

/* Opaque to the compiler: an allocation it sees unused may be dropped with its free(). */
static void *volatile held[5];

static void take(int i, size_t n)
{
    held[i] = malloc(n);
}

static void give(int i)
{
    free(held[i]);
    held[i] = nullptr;
}

static uint32_t states;

/* 1 unless malloc(max) works and malloc(max + 1) fails. The one that fails comes first: it leaves the heap as it was,
 * while the other, once freed, joins the free block below it. */
static uint32_t wrong()
{
    states++;
    const uint32_t max = CH32RV.getMaxAllocHeap();
    take(4, max + 1u);
    bool ok = held[4] == nullptr;
    give(4);
    take(4, max);
    ok = ok && (held[4] != nullptr || max == 0u);
    give(4);
    return ok ? 0u : 1u;
}

static uint32_t alloc_states()
{
    states = 0;
    /* A freed block at the heap's top with room above it: malloc does not join the two. */
    take(0, CH32RV.getFreeHeap() / 2u);
    give(0);
    uint32_t bad = wrong();
    take(0, 1);
    take(1, 200);
    take(2, 13);
    give(1);
    bad += wrong();
    give(2);
    bad += wrong();
    take(1, CH32RV.getMaxAllocHeap() - 40u);
    bad += wrong();
    take(2, CH32RV.getMaxAllocHeap());
    bad += wrong();
    give(1);
    bad += wrong();
    give(2);
    give(0);
    bad += wrong();
    return bad;
}

static void reply(char *command)
{
    char *argv[3];
    int argc = 0;
    for (char *tok = strtok(command, " "); tok && argc < 3; tok = strtok(nullptr, " ")) {
        argv[argc++] = tok;
    }
    if (!argc) {
        return;
    }
    if (!strcmp(argv[0], "ready") && argc == 2) {
        CONSOLE.printf("READY %s %s\r\n", argv[1], BENCH_BUILD_ID);
    } else if (!strcmp(argv[0], "sizes")) {
        CONSOLE.printf("SIZES %lu %lu %lu %lu %lu %lu %lu\r\n", (unsigned long)CH32RV.getRamSize(),
                       (unsigned long)CH32RV.getRamChipSize(), (unsigned long)CH32RV.getStackSize(),
                       (unsigned long)CH32RV.getFreeStack(), (unsigned long)CH32RV.getHeapSize(),
                       (unsigned long)CH32RV.getFreeHeap(), (unsigned long)CH32RV.getMaxAllocHeap());
    } else if (!strcmp(argv[0], "min")) {
        const uint32_t first = CH32RV.getMinFreeHeap(), n = first / 2u;
        take(0, n);
        const uint32_t with = CH32RV.getMinFreeHeap(), now = CH32RV.getFreeHeap();
        give(0);
        CONSOLE.printf("MIN %lu %lu %lu %lu %lu\r\n", (unsigned long)n, (unsigned long)first, (unsigned long)with,
                       (unsigned long)CH32RV.getMinFreeHeap(), (unsigned long)now);
    } else if (!strcmp(argv[0], "alloc")) {
        const uint32_t bad = alloc_states();
        CONSOLE.printf("ALLOC %lu %lu\r\n", (unsigned long)bad, (unsigned long)states);
    }
}

void setup()
{
    CONSOLE_BEGIN(115200);
    CONSOLE.printf("STARTUP\r\n");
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
