/* The code flash the chip really has, measured by reading past the program
 * (ch32rv_flash.h). Linked only into sketches that call it: the fault handler
 * below comes with it. */
#include <stdbool.h>
#include <stdint.h>

#include "ch32rv_flash.h"
#include "internal/ch32rv_irq.h"

extern const char _ch32rv_image_end[];

/* 1 while a load below may fault; the fault handler clears it and skips the
 * load. */
volatile uint32_t ch32rv_fault_skip;

/* A load fault while armed: disarm, step over the 4-byte load, return. Any
 * other exception goes on to the Stack Check menu's handler (ch32rv_stack.c:
 * this takes the place of its weak ch32rv_fault_entry) or as the default
 * handler does.
 * Only t0 is used, kept in mscratch: nothing else to save. */
#if CH32RV_STACK_CHECK
#define FAULT_ENTRY ch32rv_fault_entry
#else
#define FAULT_ENTRY HardFault_Handler
#endif
/* `used` and default visibility: only crt0's vector table or ch32rv_stack.c's
 * assembly reach it, which LTO does not see (as ch32rv_stack_overflow). */
__attribute__((naked, used, visibility("default"))) void FAULT_ENTRY(void)
{
    __asm__ volatile(
        "csrw mscratch, t0\n\t"
        "csrr t0, mcause\n\t"
        "addi t0, t0, -5\n\t"             /* load access fault */
        "bnez t0, 1f\n\t"
        "la t0, ch32rv_fault_skip\n\t"
        "lw t0, 0(t0)\n\t"
        "beqz t0, 1f\n\t"
        "la t0, ch32rv_fault_skip\n\t"
        "sw zero, 0(t0)\n\t"
        "csrr t0, mepc\n\t"
        "addi t0, t0, 4\n\t"
        "csrw mepc, t0\n\t"
        "csrr t0, mscratch\n\t"
        "mret\n"
        "1:\n\t"
        "csrr t0, mscratch\n\t"
#if CH32RV_STACK_CHECK
        "j ch32rv_stack_fault\n");
#else
        "j ch32rv_irq_unhandled\n");
#endif
}

#define FLASH_MEM 0x08000000u
/* Far beyond any part: no end found below it is reported as 0. */
#define SCAN_LIMIT (16u * 1024u * 1024u)

static inline uint32_t rd(uint32_t a)
{
    uint32_t v;
    __asm__ volatile("lw %0, 0(%1)" : "=r"(v) : "r"(a) : "memory");
    return v;
}

/* One word, or false when the read faults. A 4-byte lw (no compressed form):
 * the handler steps over 4 bytes. */
static bool rd_or_fault(uint32_t a)
{
    uint32_t v = 0;
    ch32rv_fault_skip = 1u;
    __asm__ volatile(".option push\n\t.option norvc\n\tlw %0, 0(%1)\n\t.option pop" : "+r"(v) : "r"(a) : "memory");
    const bool ok = ch32rv_fault_skip != 0u;
    ch32rv_fault_skip = 0u;
    return ok;
}

/* Past the end of its flash a chip does one of three things (measured on
 * V003, V006, V103, V203, V205, V307, V407, X035, X315, L103, H417, M030):
 * - the read faults (all but V103 and H417);
 * - it reads the start of the flash again (V103: every 64 KiB);
 * - it returns whatever the flash read before (H417).
 * Walk up from the program's end by erase units until one of them. The
 * mirror is taken only when all of [0, n) reads again at n, the echo only
 * when two different words read before come back: flash that happens to hold
 * the same words is not mistaken for either. */
static uint32_t measure(void)
{
    const uint32_t unit = ch32rv_flash_erase_size();
    uint32_t end = (uint32_t)(uintptr_t)_ch32rv_image_end;
    if (end >= FLASH_MEM) {
        end -= FLASH_MEM;
    }
    for (uint32_t n = (end + unit - 1u) / unit * unit; n < SCAN_LIMIT; n += unit) {
        if (!rd_or_fault(FLASH_MEM + n)) {
            return n;
        }
        /* No interrupt between: its reads would change what echoes. */
        const uint32_t irq = ch32rv_irq_save();
        const uint32_t a = rd(FLASH_MEM);
        const uint32_t x = rd(FLASH_MEM + n);
        const uint32_t b = rd(FLASH_MEM + 4u);
        const uint32_t y = rd(FLASH_MEM + n);
        ch32rv_irq_restore(irq);
        if (a != b && x == a && y == b) {
            return n;
        }
        if (x == a) {
            uint32_t k = 4u;
            while (k < n && rd(FLASH_MEM + n + k) == rd(FLASH_MEM + k)) {
                k += 4u;
            }
            if (k >= n) {
                return n;
            }
        }
    }
    return 0u;
}

uint32_t ch32rv_flash_chip_size(void)
{
    static uint32_t size;
    if (size == 0u) {
        size = measure();
    }
    return size;
}
