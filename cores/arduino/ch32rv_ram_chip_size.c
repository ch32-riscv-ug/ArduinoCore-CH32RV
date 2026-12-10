/* The SRAM the chip really has (internal/ch32rv_ram.h). Linked only into
 * sketches that call it, with the fault handler of ch32rv_fault_probe.c. */
#include <stdbool.h>
#include <stdint.h>

#include "internal/ch32rv_fault_probe.h"
#include "internal/ch32rv_irq.h"
#include "internal/ch32rv_ram.h"

#if defined(CH32RV_SERIES_CH32H417) || defined(CH32RV_SERIES_CH32H416) || defined(CH32RV_SERIES_CH32H415)

/* CH32H41x: the same 896 KiB on every part of the family (ITCM 128 KiB at
 * 0x200A0000, DTCM 256 KiB at 0x200C0000, the shared 512 KiB at 0x20100000).
 * Not measured: below the ITCM the bus faults, but above the shared SRAM it
 * reads the shared SRAM again, which the cache hides from a word written and
 * read back. */
uint32_t ch32rv_ram_chip_size(void)
{
    return 896u * 1024u;
}

#else

extern char _ch32rv_ram_end[];

#define SRAM_BASE 0x20000000u
/* Far beyond any part: no end found below it is reported as 0. */
#define SCAN_LIMIT (16u * 1024u * 1024u)
/* No part's SRAM ends between two of these. */
#define UNIT 1024u

/* Past the end of its SRAM a chip does one of three things (measured on
 * V003, V006, V103, V203, V205, V307, V407, X035, X315, L103, M030):
 * - the access faults (all but V103);
 * - a write is lost and the read returns something else (V103);
 * - it may reach the start of the SRAM again (none of those; looked for all
 *   the same: SRAM past what the variant links is not trusted to be there).
 * Walk up from the linked end by UNIT. Each word written is put back before
 * anything else runs, so a write that lands in the SRAM's start (or in RAM
 * nothing links, if the chip has more than the variant) changes nothing. */
static uint32_t measure(void)
{
    for (uint32_t a = (uint32_t)(uintptr_t)_ch32rv_ram_end; a - SRAM_BASE < SCAN_LIMIT; a += UNIT) {
        uint32_t v = 0;
        if (!ch32rv_fault_probe_load(a, &v)) {
            return a - SRAM_BASE;
        }
        volatile uint32_t *const base = (volatile uint32_t *)SRAM_BASE;
        volatile uint32_t *const p = (volatile uint32_t *)a;
        const uint32_t irq = ch32rv_irq_save();
        const uint32_t b = *base;
        const uint32_t m = ~b;
        bool end = !ch32rv_fault_probe_store(a, m);
        if (!end) {
            const uint32_t at_base = *base;
            const uint32_t at_a = *p;
            *p = v;
            *base = b;
            end = at_base != b || at_a != m;
        }
        ch32rv_irq_restore(irq);
        if (end) {
            return a - SRAM_BASE;
        }
    }
    return 0u;
}

uint32_t ch32rv_ram_chip_size(void)
{
    static uint32_t size;
    if (size == 0u) {
        size = measure();
    }
    return size;
}

#endif
