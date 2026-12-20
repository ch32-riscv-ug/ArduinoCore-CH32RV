/* ch32rv_pmp.h: the sketch's PMP ranges. The sketch runs in user mode, where
 * the PMP's CSRs are out of reach, so the writes go through an ecall: its
 * vector (Ecall_U_Mode, and Ecall_M_Mode for a caller already in machine
 * mode) is this file's, linked only with these functions.
 *
 * The entries, in order (the lowest matching one decides): the Stack Check
 * menu's guard (0 and 1, locked, ch32rv_stack.c), the sketch's ranges, then
 * one NAPOT entry allowing everything - with any entry on, a user-mode access
 * that matches none is refused. The guard leaves its own allow-all in entry
 * 2; without it nothing is on until the first range. */
#include "Arduino.h"
#include "ch32rv_pmp.h"
#include "internal/ch32rv_registers.h"   /* CH32RV_IRQN_Ecall_U_Mode: the families with the vector */
#include "internal/ch32rv_stack.h"

#if defined(CH32RV_IRQN_Ecall_U_Mode)

#define ENTRIES   4u                    /* pmpcfg0's four: every QingKe core with PMP has them */
#define CFG_NAPOT 0x18u
#define CFG_ALL   (CFG_NAPOT | 0x07u)   /* the allow-all entry: NAPOT, R W X, not locked */

/* a0 0: is there a PMP - *a1 := pmpaddr3 after writing all ones (0: none);
 * a0 1: entry a1 := pmpaddr a2, its pmpcfg0 byte a3. Only t0..t3 used (and
 * named clobbered at the call); mepc past the 4-byte ecall. */
__attribute__((naked, used, visibility("default"))) void Ecall_U_Mode_Handler(void)
{
    __asm__ volatile(
        "csrr t0, mepc\n\t"
        "addi t0, t0, 4\n\t"
        "csrw mepc, t0\n\t"
        "bnez a0, 1f\n\t"
        "csrr t1, pmpaddr3\n\t"
        "li t2, -1\n\t"
        "csrw pmpaddr3, t2\n\t"
        "csrr t2, pmpaddr3\n\t"
        "csrw pmpaddr3, t1\n\t"
        "sw t2, 0(a1)\n\t"
        "mret\n"
        "1:\n\t"
        "andi t1, a1, 3\n\t"
        "beqz t1, 10f\n\t"
        "li t2, 1\n\t"
        "beq t1, t2, 11f\n\t"
        "li t2, 2\n\t"
        "beq t1, t2, 12f\n\t"
        "csrw pmpaddr3, a2\n\t"
        "j 20f\n"
        "10:\n\t"
        "csrw pmpaddr0, a2\n\t"
        "j 20f\n"
        "11:\n\t"
        "csrw pmpaddr1, a2\n\t"
        "j 20f\n"
        "12:\n\t"
        "csrw pmpaddr2, a2\n"
        "20:\n\t"
        "slli t1, t1, 3\n\t"
        "li t2, 0xFF\n\t"
        "sll t2, t2, t1\n\t"
        "not t2, t2\n\t"
        "csrr t3, pmpcfg0\n\t"
        "and t3, t3, t2\n\t"
        "andi t0, a3, 0xFF\n\t"
        "sll t0, t0, t1\n\t"
        "or t3, t3, t0\n\t"
        "csrw pmpcfg0, t3\n\t"
        "mret\n");
}
void Ecall_M_Mode_Handler(void) __attribute__((naked, alias("Ecall_U_Mode_Handler")));

static void call(uint32_t op, uint32_t a1, uint32_t a2, uint32_t a3)
{
    register uint32_t r0 __asm__("a0") = op;
    register uint32_t r1 __asm__("a1") = a1;
    register uint32_t r2 __asm__("a2") = a2;
    register uint32_t r3 __asm__("a3") = a3;
    __asm__ volatile(".option push\n\t.option norvc\n\tecall\n\t.option pop"
                     : : "r"(r0), "r"(r1), "r"(r2), "r"(r3) : "t0", "t1", "t2", "t3", "memory");
}

static uint8_t state;                   /* 0 not looked yet, 1 no PMP, 2 PMP */
static uint8_t count;                   /* the sketch's ranges */
static uint32_t range_addr[ENTRIES];    /* pmpaddr (NAPOT-encoded) */
static uint8_t range_cfg[ENTRIES];
static uintptr_t range_base[ENTRIES];   /* as given, for unprotect() */

static uint8_t first(void)
{
#if CH32RV_STACK_CHECK
    return ch32rv_stack_guarded ? 2u : 0u;
#else
    return 0u;
#endif
}

static bool present(void)
{
    if (state == 0u) {
        volatile uint32_t back = 0;
        call(0u, (uint32_t)(uintptr_t)&back, 0u, 0u);
        state = back ? 2u : 1u;
    }
    return state == 2u;
}

static void set(uint8_t entry, uint32_t addr, uint8_t cfg)
{
    call(1u, entry, addr, cfg);
}

uint8_t ch32rv_pmp_free(void)
{
    if (!present()) {
        return 0;
    }
    return (uint8_t)(ENTRIES - 1u - first() - count);
}

bool ch32rv_pmp_protect(const volatile void *addr, uint32_t size, uint8_t allow)
{
    const uintptr_t a = (uintptr_t)addr;
    if (size < 8u || (size & (size - 1u)) || (a & (size - 1u)) ||
        (allow & ~(CH32RV_PMP_READ | CH32RV_PMP_WRITE | CH32RV_PMP_EXEC | CH32RV_PMP_LOCK)) ||
        ch32rv_pmp_free() == 0u) {
        return false;
    }
    const uint8_t at = (uint8_t)(first() + count);
    range_addr[count] = (uint32_t)((a | (size / 2u - 1u)) >> 2);
    range_cfg[count] = (uint8_t)(CFG_NAPOT | allow);
    range_base[count] = a;
    /* The allow-all one place on first, then the range over its old place. */
    set((uint8_t)(at + 1u), 0xFFFFFFFFu, CFG_ALL);
    set(at, range_addr[count], range_cfg[count]);
    count++;
    return true;
}

bool ch32rv_pmp_unprotect(const volatile void *addr)
{
    if (!present()) {
        return false;
    }
    uint8_t j = 0;
    while (j < count && range_base[j] != (uintptr_t)addr) {
        j++;
    }
    if (j == count) {
        return false;
    }
    for (uint8_t i = j; i < count; i++) {
        if (range_cfg[i] & CH32RV_PMP_LOCK) {
            return false;               /* it, or one that would have to move down over it */
        }
    }
    const uint8_t base = first();
    for (uint8_t i = j; i + 1u < count; i++) {
        range_addr[i] = range_addr[i + 1u];
        range_cfg[i] = range_cfg[i + 1u];
        range_base[i] = range_base[i + 1u];
        set((uint8_t)(base + i), range_addr[i], range_cfg[i]);
    }
    count--;
    set((uint8_t)(base + count), 0xFFFFFFFFu, CFG_ALL);
    set((uint8_t)(base + count + 1u), 0u, 0u);
    if (count == 0u && base == 0u) {
        set(0u, 0u, 0u);                /* nothing on, as before the first range */
    }
    return true;
}

#else

uint8_t ch32rv_pmp_free(void)
{
    return 0;
}

bool ch32rv_pmp_protect(const volatile void *addr, uint32_t size, uint8_t allow)
{
    (void)addr;
    (void)size;
    (void)allow;
    return false;
}

bool ch32rv_pmp_unprotect(const volatile void *addr)
{
    (void)addr;
    return false;
}

#endif
