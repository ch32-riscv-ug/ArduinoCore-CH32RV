/* Between wiring_pwm.c (the default pads, and what every analogWrite()
 * shares) and wiring_pwm_any.c (the pad table's analogWrite()). */
#pragma once

#include "CH32RVTimer.h"
#include "api/Common.h"

#ifdef __cplusplus
extern "C" {
#endif

extern uint8_t ch32rv_pwm_write_bits;
/* Each timer channel's PWM lease, kept as its generations only: the timer
 * and channel are the slot's place, the owner is analogWrite()'s. A channel
 * generation of 0 (the timer never hands one out) is an empty slot. */
typedef struct {
    uint16_t base_generation;
    uint16_t channel_generation;
} CH32RVPwmSlot;
extern CH32RVPwmSlot ch32rv_pwm_slot[CH32RV_TIMER_COUNT][4];
/* The slot of the pad's PWM, or 0 (weak in wiring_pwm.c). */
CH32RVPwmSlot *ch32rv_pwm_slot_of(pin_size_t pin);

bool ch32rv_pwm_dac(pin_size_t pin, int value);
void ch32rv_pwm_level(pin_size_t pin, int high);
void ch32rv_pwm_start(pin_size_t pin, int value, const CH32RVTimerPad *pad, int index);
/* Weak in wiring_pwm.c, wiring_pwm_any.c's where the pad table is linked:
 * the pads `pad` moves off its timer stop, and the pad is recorded. */
void ch32rv_pwm_make_room(const CH32RVTimerPad *pad, int index);

#ifdef __cplusplus
}
#endif
