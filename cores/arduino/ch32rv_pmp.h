/* Memory protection (PMP) for a sketch: a range the sketch's code may only
 * read, or not touch at all - a stray write there faults at once instead of
 * corrupting it.
 *
 *     alignas(256) static uint8_t table[256];
 *     ch32rv_pmp_protect(table, sizeof table, CH32RV_PMP_READ);   // read-only from here on
 *
 * The range is a power of two, 8 bytes or more, starting at a multiple of its
 * size (the PMP's NAPOT form). `allow` is what stays allowed: CH32RV_PMP_READ,
 * CH32RV_PMP_WRITE, CH32RV_PMP_EXEC, or 0 for nothing. A refused access is an
 * access fault: the chip stops in the fault handler (with the Stack Check
 * menu on, as for any fault that is not an overflow).
 *
 * It holds the sketch's code (user mode); interrupt handlers (machine mode)
 * are not held unless CH32RV_PMP_LOCK is added, which also keeps the range
 * until the next reset (ch32rv_pmp_unprotect() then says false).
 *
 * The cores with PMP (QingKe V3 / V4 / V5 but V3A, V4B, V3B: X035 / X033,
 * L103, V30x, V4x7, H41x, ...) have 4 entries; one more goes to allowing
 * everything else, and the Stack Check menu's guard takes two: up to 3
 * ranges, 1 with the guard. False on the others, when the entries are all
 * taken, or for a range of another shape. Not from an interrupt handler. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CH32RV_PMP_READ  0x01u
#define CH32RV_PMP_WRITE 0x02u
#define CH32RV_PMP_EXEC  0x04u
#define CH32RV_PMP_LOCK  0x80u

bool ch32rv_pmp_protect(const volatile void *addr, uint32_t size, uint8_t allow);
/* The range protect() was given at `addr` allowed again: false when there is
 * none or it is locked. */
bool ch32rv_pmp_unprotect(const volatile void *addr);
/* Ranges protect() can still take (0 without PMP). */
uint8_t ch32rv_pmp_free(void);

#ifdef __cplusplus
}
#endif
