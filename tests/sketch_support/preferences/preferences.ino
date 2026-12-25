/* libraries/Preferences on the chip (tests/instrumented/preferences), no wiring. About 90 writes of the set per run,
 * spread over the area by the library. Console on CONSOLE (bench_console.h):
 *
 *   ready <nonce>    READY <nonce> <build id> <the area's bytes> <the unit's>
 *   order            ORDER <0/1>: the area, named a_prefs, lies before the CH32RV_FLASH_STOREs, which end the flash as
 *                    they would without it
 *   types            TYPES <steps> <failed-step bitmap, hex>: each type put and read back, what is refused, a namespace
 *                    apart from the other, an unchanged put that leaves the flash as it is
 *   rand <n> <seed>  RAND <puts> <wrong> <average put, us> <longest put, us> <longest get, us>: n random puts and
 *                    removes of 8 keys, all of them read back after each and compared with a copy in RAM; the
 *                    CH32RV_FLASH_STOREs beside the area unchanged at the end
 *   save <value>     SAVE <0/1>
 *   restart          CH32RV.restart(); then
 *   boot             BOOT <0/1> <value>: what setup() found
 *
 * STARTUP comes first after every boot. */
#include <Arduino.h>
#include <CH32RV.h>
#include <Preferences.h>
#include "bench_console.h"
#include <ch32rv_crc.h>

#ifndef BENCH_BUILD_ID
#define BENCH_BUILD_ID "unset"
#endif

struct Beside {
    uint32_t v[5];
};
CH32RV_FLASH_STORE(Beside, beside);
CH32RV_FLASH_STORE(Beside, last);
PREFERENCES_AREA(CH32RV_PREFERENCES_DEFAULT_SIZE, a_prefs);

static Preferences prefs;
static bool found;
static uint32_t atBoot;
static char line[48];
static uint8_t used;

/* The flash from the area on to the end of the stores, as it is now. */
static uint32_t crcOf(const void *from, uint32_t len)
{
    __asm__ volatile("" : "+r"(from) : : "memory");
    return ch32rv_crc32(from, len);
}

static bool ordered()
{
    const uint32_t area = CH32RV_FLASH_ADDR(a_prefs), b = CH32RV_FLASH_ADDR(&beside), l = CH32RV_FLASH_ADDR(&last);
    return area + sizeof a_prefs == b && b + sizeof beside == l &&
           l + sizeof last == CH32RV_FLASH_CODE_START + ch32rv_flash_size() &&
           ch32rv_preferences_area.unit == a_prefs && ch32rv_preferences_area.units * sizeof a_prefs[0] == sizeof a_prefs;
}

static uint32_t failed, steps;

static void step(bool ok)
{
    failed |= (uint32_t)!ok << steps++;
}

static void types()
{
    Preferences p, q;
    char text[8];
    failed = steps = 0;
    step(!p.begin("sixteen-letters.") && p.begin("types") && p.clear());                                         /* 0 */
    step(p.putChar("c", -5) == 1 && p.getChar("c") == -5 && p.putUChar("uc", 250) == 1 && p.getUChar("uc") == 250);
    step(p.putShort("s", -30000) == 2 && p.getShort("s") == -30000);
    step(p.putUShort("us", 65000) == 2 && p.getUShort("us") == 65000 && p.getType("us") == PT_U16);              /* 3 */
    step(p.putInt("i", -7) == 4 && p.getInt("i") == -7 && p.getLong("i") == -7);
    step(p.putLong64("l", -1234567890123LL) == 8 && p.getLong64("l") == -1234567890123LL);
    step(p.putFloat("f", 1.5f) == 4 && p.getFloat("f") == 1.5f && p.putBool("b", true) == 1 && p.getBool("b"));  /* 6 */
    step(p.putString("t", "hello") == 5 && p.getString("t") == "hello");
    step(p.getString("t", text, sizeof text) == 6 && !strcmp(text, "hello") && p.getString("t", text, 5) == 0);
    step(p.putBytes("y", "\0\1\2", 3) == 3 && p.getBytesLength("y") == 3 && p.getBytes("y", text, 3) == 3 && text[2] == 2);
    step(p.getInt("us", 7) == 7 && p.getInt("none", 7) == 7 && p.getType("none") == PT_INVALID);                 /* 10 */
    step(p.putUInt("sixteen-letters.", 1) == 0 && p.putUInt("", 1) == 0);
    const uint32_t before = crcOf(a_prefs, sizeof a_prefs);
    step(p.putInt("i", -7) == 4 && p.putString("t", "hello") == 5 && crcOf(a_prefs, sizeof a_prefs) == before);  /* 12 */
    step(q.begin("other") && q.putInt("i", 1) == 4 && p.getInt("i") == -7 && q.getInt("i") == 1);
    step(q.clear() && !q.isKey("i") && p.getInt("i") == -7);
    q.end();
    step(!q.begin("other", true) && q.begin("types", true) && q.getInt("i") == -7 && q.putInt("i", 2) == 0);     /* 15 */
    step(p.remove("i") && !p.isKey("i") && !p.remove("i") && p.getUShort("us") == 65000);
    step(p.clear() && !p.isKey("us"));
}

static uint32_t seed;

static uint32_t next()
{
    seed = seed * 1103515245u + 12345u;
    return seed >> 16;
}

static void randomOps(uint32_t n)
{
    Beside want;
    for (uint32_t i = 0; i < 5; i++) want.v[i] = next();
    CH32RV_FLASH_WRITE(beside, &want);
    const uint32_t neighbours = crcOf(&beside, sizeof beside + sizeof last);
    uint32_t value[8], puts = 0, total = 0, longest = 0, get = 0, wrong = 0;
    uint8_t has = 0;
    Preferences p;
    wrong += !p.begin("rand") || !p.clear();
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t k = next() % 8u;
        char key[3] = {'k', (char)('0' + k), 0};
        if (next() % 5u == 0u) {
            wrong += p.remove(key) != ((has >> k & 1u) != 0u);
            has &= ~(1u << k);
        } else {
            value[k] = next() << 16 | next();
            const uint32_t t = micros();
            wrong += p.putUInt(key, value[k]) != 4;
            const uint32_t took = micros() - t;
            puts++;
            total += took;
            if (took > longest) longest = took;
            has |= 1u << k;
        }
        for (uint32_t j = 0; j < 8; j++) {
            key[1] = '0' + j;
            const bool there = has >> j & 1u;
            const uint32_t t = micros();
            const uint32_t v = p.getUInt(key, 0xDEADBEEFu);
            const uint32_t took = micros() - t;
            if (took > get) get = took;
            wrong += v != (there ? value[j] : 0xDEADBEEFu) || p.isKey(key) != there;
        }
    }
    wrong += !p.clear();
    wrong += crcOf(&beside, sizeof beside + sizeof last) != neighbours;
    const uint32_t out[5] = {puts, wrong, puts ? total / puts : 0u, longest, get};
    CONSOLE.print("RAND");
    for (uint32_t v : out) {
        CONSOLE.print(' ');
        CONSOLE.print((unsigned long)v);
    }
    CONSOLE.println();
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
        CONSOLE.print("READY ");
        CONSOLE.print(argv[1]);
        CONSOLE.print(" " BENCH_BUILD_ID " ");
        CONSOLE.print((unsigned long)sizeof a_prefs);
        CONSOLE.print(' ');
        CONSOLE.println((unsigned long)CH32RV_FLASH_UNIT_SIZE);
    } else if (!strcmp(argv[0], "order")) {
        CONSOLE.print("ORDER ");
        CONSOLE.println(ordered() ? 1 : 0);
    } else if (!strcmp(argv[0], "types")) {
        types();
        CONSOLE.print("TYPES ");
        CONSOLE.print((unsigned long)steps);
        CONSOLE.print(' ');
        CONSOLE.println((unsigned long)failed, HEX);
    } else if (!strcmp(argv[0], "rand") && argc == 3) {
        seed = bench_ulong(argv[2], nullptr, 10);
        randomOps(bench_ulong(argv[1], nullptr, 10));
    } else if (!strcmp(argv[0], "save") && argc == 2) {
        const bool ok = prefs.begin("kept") && prefs.putUInt("value", bench_ulong(argv[1], nullptr, 10)) == 4;
        prefs.end();
        CONSOLE.print("SAVE ");
        CONSOLE.println(ok ? 1 : 0);
    } else if (!strcmp(argv[0], "restart")) {
        CONSOLE.flush();
        CH32RV.restart();
    } else if (!strcmp(argv[0], "boot")) {
        CONSOLE.print("BOOT ");
        CONSOLE.print(found ? 1 : 0);
        CONSOLE.print(' ');
        CONSOLE.println((unsigned long)atBoot);
    }
}

void setup()
{
    CONSOLE_BEGIN(115200);
    found = prefs.begin("kept", true);
    atBoot = prefs.getUInt("value");
    prefs.end();
    CONSOLE.println("STARTUP");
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
