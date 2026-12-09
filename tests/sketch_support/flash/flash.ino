/* ch32rv_flash contracts (tests/instrumented/flash): every function and every
 * refusal on a scratch store, a value kept across a software reset, and how
 * one rewrite_page() treats the CPU. No wiring. About 16 erases of the stores
 * at the end of flash per run. Console on CONSOLE (bench_console.h):
 *
 *   ready <nonce>  READY <nonce> <build id> <erase size> <write size> <erased word, hex>
 *   units          UNITS <steps> <failed-step bitmap, hex>
 *   save <value>   SAVE <0/1>: <value> into the kept store, rewrite_page()
 *   restart        CH32RV.restart(); then
 *   boot           BOOT <0/1> <value>: what setup() found in the kept store
 *   far            FAR <far size> <steps> <failed-step bitmap, hex>: the flash
 *                  past the zero-wait part (CH32RV_FLASH_FAR_STORE; FAR 0 0 0
 *                  where the part has none): rewrite_page(), erase() + write()
 *                  of its last two units, read back, and a unit past its end
 *                  refused
 *   chip           CHIP <getFlashChipSize()> <steps> <failed-step bitmap, hex>:
 *                  the reported size is whole erase units and no less than
 *                  the build links; the unit just below it erases, programs
 *                  and reads back (then is erased again)
 *   time           TIME <us> <millis advance> <micros advance>: one rewrite_page()
 *                  timed by the SysTick counter with interrupts off, then the
 *                  clock's advance across one with them on */
#include <Arduino.h>
#include <CH32RV.h>
#include "bench_console.h"
#include <ch32rv_flash.h>
#include <internal/ch32rv_flash_ops.h>   /* chip: the steps past what the public functions allow */
#include <internal/ch32rv_irq.h>
#include <internal/ch32rv_registers.h>
#include <stdlib.h>
#include <string.h>

#ifndef BENCH_BUILD_ID
#error BENCH_BUILD_ID must identify this compilation
#endif

#define EW (CH32RV_FLASH_ERASE_SIZE / 4u)
#define WW (CH32RV_FLASH_WRITE_SIZE / 4u)
#define KEPT_MAGIC 0x4B455054u

CH32RV_FLASH_STORE(scratch, 2 * CH32RV_FLASH_ERASE_SIZE);
CH32RV_FLASH_STORE(kept, CH32RV_FLASH_ERASE_SIZE);

#if CH32RV_FLASH_FAR_SIZE
/* The last units of the far area, where its end is (the store is linked at its start). */
CH32RV_FLASH_FAR_STORE(farArea, CH32RV_FLASH_FAR_SIZE);
#endif

static uint32_t buf[WW + 1];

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
            buf[i] = 0xC3000000u ^ (i * 0x01010101u) ^ (uint32_t)micros();
        }
        unlock();
        const bool erasedOk = erase_one(a);
        lock();
        /* 2: the erase; 3: it reads erased */
        failed |= (uint32_t)!erasedOk << n++;
        failed |= (uint32_t)(*(const volatile uint32_t *)(a + CH32RV_FLASH_ERASE_SIZE - 4u) != CH32RV_FLASH_ERASED_WORD) << n++;
        unlock();
        const bool wroteOk = write_one(a, (const uint8_t *)buf, true);
        lock();
        /* 4: the program; 5: it reads back */
        failed |= (uint32_t)!wroteOk << n++;
        failed |= (uint32_t)(memcmp((const void *)(uintptr_t)a, buf, CH32RV_FLASH_WRITE_SIZE) != 0) << n++;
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
    return (const volatile uint32_t *)scratch + i;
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

static void fill(uint32_t seed)
{
    for (uint32_t i = 0; i < WW + 1; i++) {
        buf[i] = seed * 0x9E3779B1u + i * 0x01010101u;
    }
}

/* The WW words at word index `at` against src (any alignment). */
static bool same(uint32_t at, const uint8_t *src)
{
    for (uint32_t i = 0; i < WW; i++) {
        uint32_t w;
        memcpy(&w, src + 4u * i, 4);
        if (*scratchWord(at + i) != w) {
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

static void units()
{
    const uint32_t off = CH32RV_FLASH_OFFSET(scratch);
    steps = fails = 0;
    step(ch32rv_flash_erase_page(off));
    step(erased(0, EW));
    fill(1);
    step(ch32rv_flash_write_page(off, buf));
    step(same(0, (const uint8_t *)buf));
    fill(2);
    step(ch32rv_flash_rewrite_page(off, buf));
    step(same(0, (const uint8_t *)buf) && erased(WW, EW - WW));
    step(ch32rv_flash_erase(off, 2 * CH32RV_FLASH_ERASE_SIZE));
    step(erased(0, 2 * EW));
    fill(3);
    step(ch32rv_flash_write(off + CH32RV_FLASH_ERASE_SIZE, (const uint8_t *)buf + 1, CH32RV_FLASH_WRITE_SIZE));
    step(same(EW, (const uint8_t *)buf + 1));
    fill(4);
    step(ch32rv_flash_erase_page(off + CH32RV_FLASH_ERASE_SIZE) &&
         ch32rv_flash_write_page(off + 2 * CH32RV_FLASH_ERASE_SIZE - CH32RV_FLASH_WRITE_SIZE, buf));
    step(same(2 * EW - WW, (const uint8_t *)buf) && erased(EW, EW - WW));
    /* Refused: the program itself (where it runs from flash), unaligned, past FLASH, empty. */
#if CH32RV_FLASH_SELF_WRITE
    step(true);
#else
    step(!ch32rv_flash_erase_page(0));
#endif
    step(!ch32rv_flash_erase_page(off + 4));
    step(!ch32rv_flash_erase(off, 3 * CH32RV_FLASH_ERASE_SIZE + 0x100000u));
    step(!ch32rv_flash_write(off, buf, 0));
    CONSOLE.print("UNITS ");
    CONSOLE.print((unsigned long)steps);
    CONSOLE.print(' ');
    CONSOLE.println((unsigned long)fails, HEX);
}

static void save(uint32_t value)
{
    for (uint32_t i = 0; i < WW; i++) {
        buf[i] = 0xFFFFFFFFu;
    }
    buf[0] = KEPT_MAGIC;
    buf[1] = value;
    buf[2] = ~value;
    CONSOLE.print("SAVE ");
    CONSOLE.println(ch32rv_flash_rewrite_page(CH32RV_FLASH_OFFSET(kept), buf) ? 1 : 0);
}

static void timeOne()
{
    const uint32_t off = CH32RV_FLASH_OFFSET(scratch);
    fill(5);
    const uint32_t irq = ch32rv_irq_save();
    const uint32_t c0 = CH32RV_SYSTICK_CNT;
    ch32rv_flash_rewrite_page(off, buf);
    const uint32_t c1 = CH32RV_SYSTICK_CNT;
    ch32rv_irq_restore(irq);
    delay(2);
    const uint32_t m0 = millis(), u0 = micros();
    ch32rv_flash_rewrite_page(off, buf);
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
    const uint32_t *k = (const uint32_t *)kept;
    bootFound = k[0] == KEPT_MAGIC && k[2] == ~k[1];
    bootValue = bootFound ? k[1] : 0;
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
            const uint32_t end = CH32RV_FLASH_OFFSET(farArea) + sizeof farArea;
            const uint32_t last = end - CH32RV_FLASH_ERASE_SIZE, before = last - CH32RV_FLASH_ERASE_SIZE;
            for (uint32_t i = 0; i < WW; i++) {
                buf[i] = 0x5A000000u ^ (i * 0x01010101u) ^ (uint32_t)micros();
            }
            /* 0: rewrite_page() of the last unit; 1: it reads back */
            failed |= (uint32_t)!ch32rv_flash_rewrite_page(last, buf) << n++;
            failed |= (uint32_t)(memcmp((const void *)(uintptr_t)last, buf, CH32RV_FLASH_WRITE_SIZE) != 0) << n++;
            /* 2: erase() of the one before; 3: it reads erased; 4: write(); 5: it reads back */
            failed |= (uint32_t)!ch32rv_flash_erase(before, CH32RV_FLASH_ERASE_SIZE) << n++;
            failed |= (uint32_t)(*(const volatile uint32_t *)(uintptr_t)before != CH32RV_FLASH_ERASED_WORD) << n++;
            failed |= (uint32_t)!ch32rv_flash_write(before, buf, CH32RV_FLASH_WRITE_SIZE) << n++;
            failed |= (uint32_t)(memcmp((const void *)(uintptr_t)before, buf, CH32RV_FLASH_WRITE_SIZE) != 0) << n++;
            /* 6: the unit past the end refused; 7: the reported size is the build's */
            failed |= (uint32_t)ch32rv_flash_erase_page(end) << n++;
            failed |= (uint32_t)(ch32rv_flash_far_size() != CH32RV_FLASH_FAR_SIZE) << n++;
            CONSOLE.print("FAR ");
            CONSOLE.print((unsigned long)CH32RV_FLASH_FAR_SIZE);
            CONSOLE.print(' ');
            CONSOLE.print((unsigned long)n);
            CONSOLE.print(' ');
            CONSOLE.println((unsigned long)failed, HEX);
#else
            CONSOLE.println("FAR 0 0 0");
#endif
        } else if (strcmp(line, "chip") == 0) {
            chipOne();
        } else if (strcmp(line, "time") == 0) {
            timeOne();
        } else if (line[0]) {
            CONSOLE.println("ERROR COMMAND");
        }
    }
}
