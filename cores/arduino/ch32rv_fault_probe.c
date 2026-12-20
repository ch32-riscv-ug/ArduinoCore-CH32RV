/* internal/ch32rv_fault_probe.h: the access a caller expects may fault, and
 * the handler that steps over it. Linked only with a caller. */
#include "internal/ch32rv_fault_probe.h"

/* 1 while the access below may fault; the handler clears it and steps over
 * the access. `used` and default visibility: the handler's assembly names it,
 * which LTO does not see (with -fvisibility=hidden it left the symbol
 * undefined: ld.lld "undefined hidden symbol"). */
__attribute__((used, visibility("default"))) volatile uint32_t ch32rv_fault_skip;

/* A load or store access fault (mcause 5 / 7) while armed: disarm, step over
 * the 4-byte access, return. Any other exception goes on to the Stack Check
 * menu's handler (ch32rv_stack.c: this takes the place of its weak
 * ch32rv_fault_entry) or as the default handler does. Only t0 is used, kept
 * in mscratch: nothing else to save. */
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
        "beqz t0, 2f\n\t"
        "addi t0, t0, -2\n\t"             /* store access fault */
        "bnez t0, 1f\n"
        "2:\n\t"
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

/* 4-byte lw / sw (no compressed form): the handler steps over 4 bytes. */
bool ch32rv_fault_probe_load(uint32_t addr, uint32_t *v)
{
    uint32_t w = *v;
    ch32rv_fault_skip = 1u;
    __asm__ volatile(".option push\n\t.option norvc\n\tlw %0, 0(%1)\n\t.option pop" : "+r"(w) : "r"(addr) : "memory");
    const bool ok = ch32rv_fault_skip != 0u;
    ch32rv_fault_skip = 0u;
    *v = w;
    return ok;
}

bool ch32rv_fault_probe_store(uint32_t addr, uint32_t v)
{
    ch32rv_fault_skip = 1u;
    __asm__ volatile(".option push\n\t.option norvc\n\tsw %0, 0(%1)\n\t.option pop" :: "r"(v), "r"(addr) : "memory");
    const bool ok = ch32rv_fault_skip != 0u;
    ch32rv_fault_skip = 0u;
    return ok;
}
