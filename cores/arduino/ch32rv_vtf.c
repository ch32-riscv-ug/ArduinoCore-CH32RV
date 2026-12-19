/* VTF slots (ch32rv_priority.h): PFIC VTFIDR (0x50, a byte a slot: the
 * interrupt's number) and VTFADDR (0x60, a word a slot: the handler's
 * address, bit 0 the slot's enable) - device-data registers.csv's PFIC, the
 * same offsets on every family but V103. The address is the vector table's own
 * entry, so the handler is the one the interrupt had.
 *
 * V103 (CH32xRM 9.5.2.6-12): VTFBADDRR (0x44) holds the high 4 bits of the
 * address, one value for all 4 slots; VTFADDRR (0x60, a word a slot) the
 * interrupt's number in [31:24] and the low 20 bits of the address ([23:20]
 * fixed 0). No enable bit: number 0 (no interrupt) is a free slot, as at reset.
 * The table holds jump instructions there (mtvec mode 1), so the handler is the
 * entry's jump target. */
#include <stdbool.h>
#include <stdint.h>

#include "ch32rv_priority.h"
#include "internal/ch32rv_registers.h"
#include "internal/ch32rv_vector.h"

#if defined(CH32RV_SERIES_CH32V103)

#define VTFBADDRR  CH32RV_REG32(CH32RV_PFIC_BASE + 0x44u)
#define VTFADDRR(n) CH32RV_REG32(CH32RV_PFIC_BASE + 0x60u + 4u * (n))
#define VTF_BASE_MASK 0xF0000000u
#define VTF_OFF_MASK  0x000FFFFFu

static int slot_of(uint32_t irqn)
{
    for (int n = 0; n < CH32RV_IRQ_FAST_SLOTS; n++) {
        if (irqn != 0u && (VTFADDRR(n) >> 24) == irqn) {
            return n;
        }
    }
    return -1;
}

bool ch32rv_irq_is_fast(uint32_t irqn)
{
    return slot_of(irqn) >= 0;
}

bool ch32rv_irq_set_fast(uint32_t irqn, bool on)
{
    int n = slot_of(irqn);
    if (!on) {
        if (n >= 0) {
            VTFADDRR(n) = 0;
        }
        return true;
    }
    if (n >= 0) {
        return true;
    }
    const uint32_t handler = irqn > 255u || irqn == 0u ? 0u : ch32rv_vector_handler(irqn);
    if (!handler || (handler & ~(VTF_BASE_MASK | VTF_OFF_MASK))) {
        return false;                             /* no handler, or out of the slots' reach */
    }
    int free_slot = -1;
    for (n = 0; n < CH32RV_IRQ_FAST_SLOTS; n++) {
        if ((VTFADDRR(n) >> 24) == 0u) {
            if (free_slot < 0) {
                free_slot = n;
            }
        } else if ((VTFBADDRR & VTF_BASE_MASK) != (handler & VTF_BASE_MASK)) {
            return false;                         /* the slots in use share another base */
        }
    }
    if (free_slot < 0) {
        return false;
    }
    VTFBADDRR = handler & VTF_BASE_MASK;
    VTFADDRR(free_slot) = (irqn << 24) | (handler & VTF_OFF_MASK);
    return true;
}

#elif CH32RV_IRQ_FAST_SLOTS > 0

#define VTFIDR(n)  CH32RV_REG8(CH32RV_PFIC_BASE + 0x50u + (n))
#define VTFADDR(n) CH32RV_REG32(CH32RV_PFIC_BASE + 0x60u + 4u * (n))
#define VTF_ENABLE 1u

static int slot_of(uint32_t irqn)
{
    for (int n = 0; n < CH32RV_IRQ_FAST_SLOTS; n++) {
        if ((VTFADDR(n) & VTF_ENABLE) && VTFIDR(n) == irqn) {
            return n;
        }
    }
    return -1;
}

bool ch32rv_irq_is_fast(uint32_t irqn)
{
    return slot_of(irqn) >= 0;
}

bool ch32rv_irq_set_fast(uint32_t irqn, bool on)
{
    int n = slot_of(irqn);
    if (!on) {
        if (n >= 0) {
            VTFADDR(n) = 0;
        }
        return true;
    }
    if (n >= 0) {
        return true;
    }
    for (n = 0; n < CH32RV_IRQ_FAST_SLOTS; n++) {
        if (!(VTFADDR(n) & VTF_ENABLE)) {
            const uint32_t handler = ch32rv_vector_handler(irqn);
            if (!handler || irqn > 255u) {
                return false;
            }
            VTFIDR(n) = (uint8_t)irqn;
            VTFADDR(n) = (handler & ~1u) | VTF_ENABLE;
            return true;
        }
    }
    return false;
}

#else

bool ch32rv_irq_is_fast(uint32_t irqn)
{
    (void)irqn;
    return false;
}

bool ch32rv_irq_set_fast(uint32_t irqn, bool on)
{
    (void)irqn;
    return !on;
}

#endif
