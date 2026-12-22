/* avr-libc's <util/atomic.h>: a block the interrupts cannot get into.
 *
 *   ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { copy = counter64; }
 *
 * ATOMIC_RESTORESTATE puts the interrupts back as they were, ATOMIC_FORCEON
 * leaves them on; NONATOMIC_BLOCK() lets them in for a while inside one, with
 * NONATOMIC_RESTORESTATE or NONATOMIC_FORCEOFF. The state goes back whichever
 * way the block is left (break and return too). On CH32H41x this holds off the
 * core that runs it, not the other one. */
#pragma once

#include "Arduino.h"

static inline uint32_t ch32rv_nonatomic_enter(void)
{
    const uint32_t old = ch32rv_irq_save();
    ch32rv_irq_enable_all();
    return old;
}
static inline void ch32rv_atomic_restore(const uint32_t *old) { ch32rv_irq_restore(*old); }
static inline void ch32rv_atomic_on(const uint32_t *old) { (void)old; ch32rv_irq_enable_all(); }
static inline void ch32rv_atomic_off(const uint32_t *old) { (void)old; ch32rv_irq_disable_all(); }
static inline void ch32rv_nonatomic_restore(const uint32_t *old)
{
    ch32rv_irq_disable_all();
    ch32rv_irq_restore(*old);
}

#define ATOMIC_RESTORESTATE \
    uint32_t ch32rv_atomic_old __attribute__((cleanup(ch32rv_atomic_restore))) = ch32rv_irq_save()
#define ATOMIC_FORCEON \
    uint32_t ch32rv_atomic_old __attribute__((cleanup(ch32rv_atomic_on))) = ch32rv_irq_save()
#define NONATOMIC_RESTORESTATE \
    uint32_t ch32rv_atomic_old __attribute__((cleanup(ch32rv_nonatomic_restore))) = ch32rv_nonatomic_enter()
#define NONATOMIC_FORCEOFF \
    uint32_t ch32rv_atomic_old __attribute__((cleanup(ch32rv_atomic_off))) = ch32rv_nonatomic_enter()

#define ATOMIC_BLOCK(type) for (type, ch32rv_atomic_once = 1; ch32rv_atomic_once; ch32rv_atomic_once = 0)
#define NONATOMIC_BLOCK(type) for (type, ch32rv_atomic_once = 1; ch32rv_atomic_once; ch32rv_atomic_once = 0)
