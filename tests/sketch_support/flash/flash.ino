/* ch32rv_flash contracts (tests/instrumented/flash): every function and every
 * refusal on a scratch store, a value kept across a software reset, and how
 * writing a unit treats the CPU. No wiring. About 34 erases of the stores
 * at the end of flash per run. Console on CONSOLE (bench_console.h):
 *
 *   ready <nonce>  READY <nonce> <build id> <erase size> <write size> <erased word, hex>
 *   units          UNITS <steps> <failed-step bitmap, hex>
 *   save <value>   SAVE <0/1>: <value> into the kept store (CH32RV_FLASH_WRITE)
 *   restart        CH32RV.restart(); then
 *   boot           BOOT <0/1> <value>: what setup() found in the kept store
 *   far            FAR <far size> <steps> <failed-step bitmap, hex>: the flash
 *                  past the zero-wait part (CH32RV_FLASH_FAR_STORE; FAR 0 0 0
 *                  where the part has none): write_unit() of its last two
 *                  units, read back, a unit past its end refused, the reported
 *                  size; then a 4 KiB table placed there by CH32RV_FLASH_FAR_CONST
 *                  (written by the upload) at the start of FLASH_FAR and whole
 *   dual           DUAL <steps> <failed-step bitmap, hex>: CH32RV_FLASH_STORE_DUAL
 *                  - nothing found when both banks are erased, writes in
 *                  turn, a damaged or cut-off bank passed over, the
 *                  generation wrapping, one and a half units
 *   chip           CHIP <getFlashChipSize()> <steps> <failed-step bitmap, hex>:
 *                  the reported size is whole erase units and no less than
 *                  the build links; the unit just below it erases, programs
 *                  and reads back (then is erased again)
 *   time           TIME <us> <millis advance> <micros advance>: one
 *                  write_unit(), timed by the SysTick counter with
 *                  interrupts off, then the clock's advance across one with
 *                  them on */
#include <Arduino.h>
#include <CH32RV.h>
#include "bench_console.h"
#include <ch32rv_flash.h>
#include <internal/ch32rv_flash_ops.h>   /* chip: the steps past what the public functions allow */
#include <internal/ch32rv_flash_pages.h>   /* dual: a bank written by hand */
#include <internal/ch32rv_irq.h>
#include <internal/ch32rv_registers.h>
#include <stdlib.h>
#include <string.h>

#ifndef BENCH_BUILD_ID
#error BENCH_BUILD_ID must identify this compilation
#endif

#define EW (CH32RV_FLASH_UNIT_SIZE / sizeof(uint32_t))
#define WW (CH32RV_FLASH_WRITE_SIZE / sizeof(uint32_t))
#define KEPT_MAGIC 0x4B455054u

/* One and a half units: two units of flash, the second half left erased by CH32RV_FLASH_WRITE */
struct Scratch {
    uint8_t b[CH32RV_FLASH_UNIT_SIZE * 3u / 2u];
};
struct Kept {
    uint32_t magic, value, check;
};
CH32RV_FLASH_STORE(Scratch, scratch);
CH32RV_FLASH_STORE(Kept, kept);
static_assert(sizeof scratch == 2u * CH32RV_FLASH_UNIT_SIZE, "1.5 units take two");

#if CH32RV_FLASH_FAR_SIZE
/* Constant data in the far area (CH32RV_FLASH_FAR_CONST), first in it: the upload writes it. */
struct FarTable {
    uint32_t v[1024];
    constexpr FarTable() : v()
    {
        for (uint32_t i = 0; i < 1024u; i++) {
            v[i] = 0x9E3779B9u * (i + 1u);
        }
    }
};
static const FarTable farTable CH32RV_FLASH_FAR_CONST;
extern "C" char _ch32rv_flash_far_origin[];
/* The rest of the far area after the table, to its end (the store is linked after the constants). */
struct FarArea {
    uint8_t b[CH32RV_FLASH_FAR_SIZE - sizeof(FarTable)];
};
CH32RV_FLASH_FAR_STORE(FarArea, farArea);
#endif

struct Dual {
    uint32_t v[3];
};
CH32RV_FLASH_STORE_DUAL(Dual, dual);
CH32RV_FLASH_STORE_DUAL(Scratch, dualBig);

static ch32rv_flash_unit_t buf;   /* one unit (64 B to 8 KiB) */
static Scratch big;

/* chip: getFlashChipSize() against the flash itself. Its last unit is erased,
 * programmed and read back with the core's own steps: past FLASH and the far
 * area on parts that link less than they have (V407, X315), where the public
 * functions refuse. Run after the kept value is checked: on most parts that
 * unit is one of this sketch's stores. */
static void chipOne()
{
    const uint32_t size = CH32RV.getFlashChipSize();
    uint32_t failed = 0, n = 0;
    /* 0: a whole number of erase units; 1: no less than this build links */
    failed |= (uint32_t)(size == 0u || size % CH32RV_FLASH_ERASE_SIZE != 0u) << n++;
    failed |= (uint32_t)(size < ch32rv_flash_size() + ch32rv_flash_far_size()) << n++;
    if (!failed) {
        const uint32_t a = FLASH_MEM | (size - CH32RV_FLASH_ERASE_SIZE);
        for (uint32_t i = 0; i < WW; i++) {
            buf.words[i] = 0xC3000000u ^ (i * 0x01010101u) ^ (uint32_t)micros();
        }
        unlock();
        const bool erasedOk = erase_one(a);
        lock();
        /* 2: the erase; 3: it reads erased */
        failed |= (uint32_t)!erasedOk << n++;
        failed |= (uint32_t)(*(const volatile uint32_t *)(a + CH32RV_FLASH_ERASE_SIZE - 4u) != CH32RV_FLASH_ERASED_WORD) << n++;
        unlock();
        const bool wroteOk = write_one(a, buf.bytes, true);
        lock();
        /* 4: the program; 5: it reads back */
        failed |= (uint32_t)!wroteOk << n++;
        failed |= (uint32_t)(memcmp((const void *)(uintptr_t)a, buf.bytes, CH32RV_FLASH_WRITE_SIZE) != 0) << n++;
        unlock();
        erase_one(a);
        lock();
    }
    CONSOLE.print("CHIP ");
    CONSOLE.print((unsigned long)size);
    CONSOLE.print(' ');
    CONSOLE.print((unsigned long)n);
    CONSOLE.print(' ');
    CONSOLE.println((unsigned long)failed, HEX);
}
static bool bootFound;
static uint32_t bootValue;

static const volatile uint32_t *scratchWord(uint32_t i)
{
    return (const volatile uint32_t *)&scratch + i;
}

static bool erased(uint32_t from, uint32_t n)
{
    for (uint32_t i = from; i < from + n; i++) {
        if (*scratchWord(i) != CH32RV_FLASH_ERASED_WORD) {
            return false;
        }
    }
    return true;
}

static uint32_t pattern(uint32_t seed, uint32_t i)
{
    return seed * 0x9E3779B1u + i * 0x01010101u;
}

static void fill(uint32_t seed)
{
    for (uint32_t i = 0; i < EW; i++) {
        buf.words[i] = pattern(seed, i);
    }
}

/* The unit at word index `at` of scratch against pattern(seed). */
static bool same(uint32_t at, uint32_t seed)
{
    for (uint32_t i = 0; i < EW; i++) {
        if (*scratchWord(at + i) != pattern(seed, i)) {
            return false;
        }
    }
    return true;
}

static uint32_t steps, fails;

static void step(bool ok)
{
    if (!ok) {
        fails |= 1u << steps;
    }
    steps++;
}

static bool bufIs(uint32_t seed)
{
    for (uint32_t i = 0; i < EW; i++) {
        if (buf.words[i] != pattern(seed, i)) {
            return false;
        }
    }
    return true;
}

/* The unit at word index `at` of scratch reads erased. */
static bool erased(uint32_t at)
{
    for (uint32_t i = 0; i < EW; i++) {
        if (*scratchWord(at + i) != CH32RV_FLASH_ERASED_WORD) {
            return false;
        }
    }
    return true;
}

/* Every function turns addr down. */
static bool refused(uint32_t addr)
{
    fill(9);
    return !ch32rv_flash_write_unit(addr, &buf) && !ch32rv_flash_write_unit(addr, buf.bytes, 4u) &&
           !ch32rv_flash_erase_unit(addr) && !ch32rv_flash_read_unit(addr, &buf);
}

/* The unit at byte offset `at` of scratch after a write of len bytes from src: those bytes, the rest of
 * their last page 0xFF, the pages after it erased. */
static bool wroteLen(uint32_t at, const uint8_t *src, uint32_t len)
{
    const volatile uint8_t *f = (const volatile uint8_t *)&scratch + at;
    const uint32_t padded = (len + CH32RV_FLASH_WRITE_SIZE - 1u) / CH32RV_FLASH_WRITE_SIZE * CH32RV_FLASH_WRITE_SIZE;
    for (uint32_t i = 0; i < CH32RV_FLASH_UNIT_SIZE; i++) {
        const uint8_t want = i < len ? src[i] : i < padded ? 0xFFu : (uint8_t)(CH32RV_FLASH_ERASED_WORD >> (8u * (i % 4u)));
        if (f[i] != want) {
            return false;
        }
    }
    return true;
}

static void units()
{
    const uint32_t a = CH32RV_FLASH_ADDR(&scratch);
    steps = fails = 0;
    /* 0-1: a unit written and read back */
    fill(1);
    step(ch32rv_flash_write_unit(a, &buf));
    step(same(0, 1));
    /* 2-3: the next unit; the first is left as it was */
    fill(2);
    step(ch32rv_flash_write_unit(a + CH32RV_FLASH_UNIT_SIZE, &buf));
    step(same(EW, 2) && same(0, 1));
    /* 4-5: the first unit written again over what it held */
    fill(3);
    step(ch32rv_flash_write_unit(a, &buf));
    step(same(0, 3) && same(EW, 2));
    /* 6: read_unit copies the first unit */
    fill(9);
    step(ch32rv_flash_read_unit(a, &buf) && bufIs(3));
    /* 7-8: erase_unit erases the first unit alone */
    step(ch32rv_flash_erase_unit(a));
    step(erased(0) && same(EW, 2));
    /* Refused by all three: the program itself (where it runs from flash), not on a unit (a word,
     * half a unit), past the code flash, a link address (not the flash's own), RAM */
#if CH32RV_FLASH_SELF_WRITE
    step(true);
#else
    step(refused(CH32RV_FLASH_CODE_START));
#endif
    step(refused(a + 4));
    step(CH32RV_FLASH_UNIT_SIZE <= 8u || refused(a + CH32RV_FLASH_UNIT_SIZE / 2u));
    step(refused(CH32RV_FLASH_CODE_START + ch32rv_flash_size() + ch32rv_flash_far_size()));
    step(refused((uint32_t)(uintptr_t)&scratch));
    step(refused(0x20000000u));
    /* 15-16: len bytes from an odd address, past a page where the unit has more than one: those bytes, the
     * rest of their page 0xFF, the pages after erased; the next unit left as it was */
    fill(4);
    const uint32_t len = CH32RV_FLASH_UNIT_SIZE > CH32RV_FLASH_WRITE_SIZE ? CH32RV_FLASH_WRITE_SIZE + 5u
                                                                          : CH32RV_FLASH_UNIT_SIZE - 3u;
    step(ch32rv_flash_write_unit(a, buf.bytes + 1, len));
    step(wroteLen(0, buf.bytes + 1, len) && same(EW, 2));
    /* 17: more than a unit refused, the unit left as it was */
    step(!ch32rv_flash_write_unit(a, buf.bytes, CH32RV_FLASH_UNIT_SIZE + 1u) && wroteLen(0, buf.bytes + 1, len));
    /* 18: no bytes: the unit erased */
    step(ch32rv_flash_write_unit(a, buf.bytes, 0u) && erased(0));
    /* 19-21: CH32RV_FLASH_WRITE of one and a half units, what the flash holds, CH32RV_FLASH_READ of it */
    for (uint32_t i = 0; i < sizeof big.b; i++) {
        big.b[i] = (uint8_t)(pattern(6, i / 4u) >> (8u * (i % 4u)));
    }
    step(CH32RV_FLASH_WRITE(scratch, &big));
    step(memcmp(scratch.value.b, big.b, sizeof big.b) == 0 &&
         wroteLen(CH32RV_FLASH_UNIT_SIZE, big.b + CH32RV_FLASH_UNIT_SIZE, sizeof big.b - CH32RV_FLASH_UNIT_SIZE));
    memset(&big, 0, sizeof big);
    CH32RV_FLASH_READ(scratch, &big);
    step(memcmp(scratch.value.b, big.b, sizeof big.b) == 0 && big.b[1] == (uint8_t)(pattern(6, 0) >> 8));
    CONSOLE.print("UNITS ");
    CONSOLE.print((unsigned long)steps);
    CONSOLE.print(' ');
    CONSOLE.println((unsigned long)fails, HEX);
}

static uint32_t crcAdd(uint32_t c, const uint8_t *p, uint32_t n)
{
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) {
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
        }
    }
    return c;
}

/* Bank b of `dual` written by hand: generation gen, value v, the CRC right or not. */
static bool dualBank(int b, uint32_t gen, uint32_t v, bool crcOk)
{
    const Dual d = {{v, ~v, v * 3u}};
    ch32rv_flash_dual_head_t h;
    h.gen = gen;
    h.crc = ~crcAdd(crcAdd(0xFFFFFFFFu, (const uint8_t *)&h.gen, 4u), (const uint8_t *)&d, sizeof d) ^ (crcOk ? 0u : 1u);
    return ch32rv_flash_write_unit_parts(CH32RV_FLASH_ADDR(&dual.bank[b]), &h, sizeof h, &d, sizeof d);
}

/* READ finds v (and its other words) */
static bool dualIs(uint32_t v)
{
    Dual d = {{0, 0, 0}};
    return CH32RV_FLASH_READ(dual, &d) && d.v[0] == v && d.v[1] == ~v && d.v[2] == v * 3u;
}

/* A word of the flash read now (not one the compiler kept from before a write) */
static uint32_t vr(const void *p)
{
    return *(const volatile uint32_t *)p;
}

static bool dualWrite(uint32_t v)
{
    const Dual d = {{v, ~v, v * 3u}};
    return CH32RV_FLASH_WRITE(dual, &d);
}

static void dualSteps()
{
    steps = fails = 0;
    const uint32_t b0 = CH32RV_FLASH_ADDR(&dual.bank[0]), b1 = CH32RV_FLASH_ADDR(&dual.bank[1]);
    /* 0: both banks erased: READ finds nothing and leaves t alone */
    Dual d = {{7, 7, 7}};
    step(ch32rv_flash_erase_unit(b0) && ch32rv_flash_erase_unit(b1) && !CH32RV_FLASH_READ(dual, &d) && d.v[0] == 7u);
    /* 1-3: three writes go to bank 0, 1, 0; READ finds the last each time */
    step(dualWrite(1) && dualIs(1) && vr(&dual.bank[0].is.head.gen) == 1u);
    step(dualWrite(2) && dualIs(2) && vr(&dual.bank[1].is.head.gen) == 2u && vr(&dual.bank[0].is.value.v[0]) == 1u);
    step(dualWrite(3) && dualIs(3) && vr(&dual.bank[0].is.head.gen) == 3u && vr(&dual.bank[1].is.value.v[0]) == 2u);
    /* 4: the newer bank damaged (erased): READ finds the other */
    step(ch32rv_flash_erase_unit(b0) && dualIs(2));
    /* 5: the next write goes over the damaged one */
    step(dualWrite(4) && dualIs(4) && vr(&dual.bank[0].is.head.gen) == 3u && vr(&dual.bank[1].is.value.v[0]) == 2u);
    /* 6: a newer generation whose CRC does not match (a write cut off) is passed over */
    step(dualBank(1, 9, 9, false) && dualIs(4));
    /* 7: the generation wraps: 0 is newer than 0xFFFFFFFF */
    step(dualBank(0, 0xFFFFFFFFu, 5, true) && dualBank(1, 0, 6, true) && dualIs(6));
    /* 8: the next write goes over 0xFFFFFFFF, as generation 1 */
    step(dualWrite(7) && dualIs(7) && vr(&dual.bank[0].is.head.gen) == 1u && vr(&dual.bank[1].is.value.v[0]) == 6u);
    /* 9-10: one and a half units, written twice (both banks) and read back */
    for (int round = 0; round < 2; round++) {
        for (uint32_t i = 0; i < sizeof big.b; i++) {
            big.b[i] = (uint8_t)(pattern(10u + (uint32_t)round, i / 4u) >> (8u * (i % 4u)));
        }
        bool ok = CH32RV_FLASH_WRITE(dualBig, &big);
        const uint8_t first = big.b[1], last = big.b[sizeof big.b - 1u];
        memset(&big, 0, sizeof big);
        ok = ok && CH32RV_FLASH_READ(dualBig, &big) && big.b[1] == first && big.b[sizeof big.b - 1u] == last;
        for (uint32_t i = 0; ok && i < sizeof big.b; i++) {
            ok = big.b[i] == (uint8_t)(pattern(10u + (uint32_t)round, i / 4u) >> (8u * (i % 4u)));
        }
        step(ok);
    }
    CONSOLE.print("DUAL ");
    CONSOLE.print((unsigned long)steps);
    CONSOLE.print(' ');
    CONSOLE.println((unsigned long)fails, HEX);
}

static void save(uint32_t value)
{
    const Kept k = {KEPT_MAGIC, value, ~value};
    CONSOLE.print("SAVE ");
    CONSOLE.println(CH32RV_FLASH_WRITE(kept, &k) ? 1 : 0);
}

static void timeOne()
{
    const uint32_t a = CH32RV_FLASH_ADDR(&scratch);
    fill(5);
    const uint32_t irq = ch32rv_irq_save();
    const uint32_t c0 = CH32RV_SYSTICK_CNT;
    ch32rv_flash_write_unit(a, &buf);
    const uint32_t c1 = CH32RV_SYSTICK_CNT;
    ch32rv_irq_restore(irq);
    delay(2);
    const uint32_t m0 = millis(), u0 = micros();
    ch32rv_flash_write_unit(a, &buf);
    const uint32_t u1 = micros(), m1 = millis();
    CONSOLE.print("TIME ");
    CONSOLE.print((unsigned long)((c1 - c0) / (F_CPU / 1000000u)));
    CONSOLE.print(' ');
    CONSOLE.print((unsigned long)(m1 - m0));
    CONSOLE.print(' ');
    CONSOLE.println((unsigned long)(u1 - u0));
}

static char line[48];
static uint8_t used;

void setup()
{
    Kept k;
    CH32RV_FLASH_READ(kept, &k);
    bootFound = k.magic == KEPT_MAGIC && k.check == ~k.value;
    bootValue = bootFound ? k.value : 0;
    CONSOLE_BEGIN(115200);
    CONSOLE.print("STARTUP ");  // a restart in the middle of a test shows (run_hardware.py)
    CONSOLE.println(CH32RV.getResetReasonName());
}

void loop()
{
    while (CONSOLE.available()) {
        const int ch = CONSOLE.read();
        if (ch != '\n') {
            if (ch != '\r' && used < sizeof line - 1) {
                line[used++] = (char)ch;
            }
            continue;
        }
        line[used] = 0;
        used = 0;
        if (strncmp(line, "ready ", 6) == 0) {
            CONSOLE.print("READY ");
            CONSOLE.print(line + 6);
            CONSOLE.print(' ');
            CONSOLE.print(BENCH_BUILD_ID);
            CONSOLE.print(' ');
            CONSOLE.print((unsigned long)CH32RV_FLASH_ERASE_SIZE);
            CONSOLE.print(' ');
            CONSOLE.print((unsigned long)CH32RV_FLASH_WRITE_SIZE);
            CONSOLE.print(' ');
            CONSOLE.println((unsigned long)CH32RV_FLASH_ERASED_WORD, HEX);
        } else if (strcmp(line, "units") == 0) {
            units();
        } else if (strncmp(line, "save ", 5) == 0) {
            save(strtoul(line + 5, nullptr, 10));
        } else if (strcmp(line, "restart") == 0) {
            CH32RV.restart();
        } else if (strcmp(line, "boot") == 0) {
            CONSOLE.print("BOOT ");
            CONSOLE.print(bootFound ? 1 : 0);
            CONSOLE.print(' ');
            CONSOLE.println((unsigned long)bootValue);
        } else if (strcmp(line, "far") == 0) {
#if CH32RV_FLASH_FAR_SIZE
            uint32_t failed = 0, n = 0;
            /* link addresses: read through them, pass CH32RV_FLASH_ADDR() of them */
            const uint32_t end = (uint32_t)(uintptr_t)&farArea + sizeof farArea;
            const uint32_t last = end - CH32RV_FLASH_UNIT_SIZE, before = last - CH32RV_FLASH_UNIT_SIZE;
            for (uint32_t i = 0; i < EW; i++) {
                buf.words[i] = 0x5A000000u ^ (i * 0x01010101u) ^ (uint32_t)micros();
            }
            /* 0: write_unit() of the last unit; 1: it reads back */
            failed |= (uint32_t)!ch32rv_flash_write_unit(CH32RV_FLASH_ADDR(last), &buf) << n++;
            failed |= (uint32_t)(memcmp((const void *)(uintptr_t)last, buf.bytes, CH32RV_FLASH_UNIT_SIZE) != 0) << n++;
            /* 2: write_unit() of the one before; 3: it reads back */
            buf.words[0] ^= 0xFFFFu;
            failed |= (uint32_t)!ch32rv_flash_write_unit(CH32RV_FLASH_ADDR(before), &buf) << n++;
            failed |= (uint32_t)(memcmp((const void *)(uintptr_t)before, buf.bytes, CH32RV_FLASH_UNIT_SIZE) != 0) << n++;
            /* 4: the unit past the end refused; 5: the reported size is the build's */
            failed |= (uint32_t)ch32rv_flash_write_unit(CH32RV_FLASH_ADDR(end), &buf) << n++;
            failed |= (uint32_t)(ch32rv_flash_far_size() != CH32RV_FLASH_FAR_SIZE) << n++;
            /* 6: the table is at the start of FLASH_FAR; 7: it reads as built */
            failed |= (uint32_t)((uintptr_t)&farTable != (uintptr_t)_ch32rv_flash_far_origin) << n++;
            uint32_t wrong = 0;
            for (uint32_t i = 0; i < 1024u; i++) {
                wrong += farTable.v[i] != 0x9E3779B9u * (i + 1u);
            }
            failed |= (uint32_t)(wrong != 0) << n++;
            CONSOLE.print("FAR ");
            CONSOLE.print((unsigned long)CH32RV_FLASH_FAR_SIZE);
            CONSOLE.print(' ');
            CONSOLE.print((unsigned long)n);
            CONSOLE.print(' ');
            CONSOLE.println((unsigned long)failed, HEX);
#else
            CONSOLE.println("FAR 0 0 0");
#endif
        } else if (strcmp(line, "dual") == 0) {
            dualSteps();
        } else if (strcmp(line, "chip") == 0) {
            chipOne();
        } else if (strcmp(line, "time") == 0) {
            timeOne();
        } else if (line[0]) {
            CONSOLE.println("ERROR COMMAND");
        }
    }
}
