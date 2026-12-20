/* attachInterrupt() on EXTI.
 *
 * EXTI has one line per pin *bit*: line 3 is PA3 or PB3 or PC3, never two at
 * once, and AFIO_EXTICR picks which port drives it. digitalPinToInterrupt() is
 * therefore the identity - the pin number already carries port and bit.
 *
 * The handlers are shared: the vector table groups the lines
 * (EXTI7_0 / EXTI15_8 on the small parts, EXTI0..4 plus EXTI9_5 and EXTI15_10
 * elsewhere), so every generated handler funnels into ch32rv_exti_dispatch().
 */
#include "Arduino.h"
#include "internal/ch32rv_gpio.h"
#include "internal/ch32rv_registers.h"
#include "internal/ch32rv_bits.h"
#include "internal/ch32rv_interrupt.h"

#ifndef CH32RV_EXTI_LINES
#define CH32RV_EXTI_LINES 16   /* generated exti_<variant>.h overrides (24 on X033/X035) */
#endif

static voidFuncPtrParam ch32rv_exti_callback[CH32RV_EXTI_LINES];
static void *ch32rv_exti_param[CH32RV_EXTI_LINES];

/* The callbacks' table is reached only through this pointer, which
 * attachInterrupt() sets: a sketch that attaches nothing links neither the
 * table (64 bytes of RAM on V003, 128 on the 16-line parts) nor the loop that
 * calls into it - the vectors, always in the table, only clear and record their
 * lines then. */
static void (*ch32rv_exti_calls)(uint32_t pending);

/* Every line that has fired, for the low-power code (ch32rv_exti_seen.c). */
extern volatile uint32_t ch32rv_exti_seen;

/* A plain voidFuncPtr is stored in the same table by wrapping it: the wrapper
 * receives the function pointer itself as its parameter. */
static void ch32rv_exti_call_plain(void *fn)
{
    ((voidFuncPtr)fn)();
}

static void ch32rv_exti_call(uint32_t pending)
{
    /* Bit by bit, not by count-trailing-zeros: RV32EC has no instruction for that, and the software one made this
     * 126 B on CH32V003 (2026-12-03). At most 24 lines; the loop stops past the highest one pending. */
    for (uint32_t bit = 0; pending; bit++, pending >>= 1) {
        if ((pending & 1u) && ch32rv_exti_callback[bit]) {
            ch32rv_exti_callback[bit](ch32rv_exti_param[bit]);
        }
    }
}

/* The pin's line driven by its port and its edges set (LOW as FALLING), under
 * the cores' lock. Its mask, or 0 for a pin with no line. */
static uint32_t ch32rv_exti_lines(pin_size_t pin, PinStatus mode)
{
    pin = CH32RV_PIN_RESOLVE(pin);
    const uint8_t port = (uint8_t)CH32RV_PIN_PORT(pin);
    const uint8_t bit = (uint8_t)CH32RV_PIN_BIT(pin);

    if (port >= CH32RV_PORT_COUNT || bit >= CH32RV_EXTI_LINES) {
        return 0;   /* no EXTI line for this bit */
    }

    ch32rv_clock_enable(AFIO);
    ch32rv_gpio_clock_enable(port);

    /* Which port drives this EXTI line. The field layout differs per family
     * (2-bit fields, 16 per register on V00x/M030/X03x; 4-bit, 4 per register
     * on the F1-style families) and comes from the generated exti_*.h. */
#ifndef CH32RV_EXTICR_FIELD_BITS
#define CH32RV_EXTICR_FIELD_BITS 4
#define CH32RV_EXTICR_FIELDS_PER_REG 4
#endif
    const uint32_t shift = (bit % CH32RV_EXTICR_FIELDS_PER_REG) * CH32RV_EXTICR_FIELD_BITS;
    const uint32_t field_mask = (1u << CH32RV_EXTICR_FIELD_BITS) - 1u;
    volatile uint32_t *cr = &CH32RV_AFIO_EXTICR(bit / CH32RV_EXTICR_FIELDS_PER_REG);
    *cr = (*cr & ~(field_mask << shift)) | ((uint32_t)port << shift);

    const uint32_t mask = 1u << bit;
    if (mode == RISING || mode == CHANGE) {
        CH32RV_EXTI_RTENR |= mask;
    } else {
        CH32RV_EXTI_RTENR &= ~mask;
    }
    if (mode == FALLING || mode == CHANGE || mode == LOW) {
        CH32RV_EXTI_FTENR |= mask;
    } else {
        CH32RV_EXTI_FTENR &= ~mask;
    }
    CH32RV_EXTI_INTFR = mask;          /* drop anything pending from setup */
    return mask;
}

/* The pin's EXTI line: its port, its edges, enabled with its vector. False
 * for a pin with no line. */
static bool ch32rv_exti_route(pin_size_t pin, PinStatus mode)
{
    /* EXTICR and EXTI's registers hold every line: the cores' lock keeps the
     * other core's lines (H41x, internal/ch32rv_cores.h; nothing elsewhere). */
    const uint32_t lock = ch32rv_cores_lock();
    const uint32_t mask = ch32rv_exti_lines(pin, mode);
    if (mask) {
        CH32RV_EXTI_INTENR |= mask;
    }
    ch32rv_cores_unlock(lock);
    if (!mask) {
        log_e("attachInterrupt(%s): no EXTI line for this pin", digitalPinToName(pin));
        return false;
    }

    /* Enable whichever vector covers this line. */
#define CH32RV_EXTI_ENABLE(handler, group_mask, irqn) \
    if (group_mask & mask) ch32rv_irq_enable(irqn);
    CH32RV_EXTI_GROUPS(CH32RV_EXTI_ENABLE)
#undef CH32RV_EXTI_ENABLE
    return true;
}

/* CH32RV.waitForPin()'s line (ch32rv_pin_wait.c): routed with its edges, its
 * event (EVENR) and its interrupt request (INTENR: CH32's INTFR records an edge
 * only with it on), the vector left as it is. 0 for a pin with no line, or a
 * line another user holds - its interrupt (attachInterrupt(), a pin wakeup) or
 * its event (an ADC trigger) on. ch32rv_exti_event_release() puts it back. */
uint32_t ch32rv_exti_event_claim(pin_size_t pin, PinStatus mode)
{
    pin = CH32RV_PIN_RESOLVE(pin);
    const uint32_t bit = CH32RV_PIN_BIT(pin);
    if (CH32RV_PIN_PORT(pin) >= CH32RV_PORT_COUNT || bit >= CH32RV_EXTI_LINES) {
        return 0;
    }
    const uint32_t lock = ch32rv_cores_lock();
    uint32_t mask = 0;
    if (!((CH32RV_EXTI_INTENR | CH32RV_EXTI_EVENR) & (1u << bit))) {
        mask = ch32rv_exti_lines(pin, mode);
        ch32rv_exti_seen &= ~mask;
        CH32RV_EXTI_EVENR |= mask;
        CH32RV_EXTI_INTENR |= mask;
    }
    ch32rv_cores_unlock(lock);
    return mask;
}

void ch32rv_exti_event_release(uint32_t mask)
{
    const uint32_t lock = ch32rv_cores_lock();
    CH32RV_EXTI_INTENR &= ~mask;
    CH32RV_EXTI_EVENR &= ~mask;
    CH32RV_EXTI_RTENR &= ~mask;
    CH32RV_EXTI_FTENR &= ~mask;
    CH32RV_EXTI_INTFR = mask;
    ch32rv_cores_unlock(lock);
}

static void ch32rv_exti_set(pin_size_t pin, PinStatus mode, voidFuncPtrParam callback, void *param)
{
    const uint8_t bit = (uint8_t)CH32RV_PIN_BIT(CH32RV_PIN_RESOLVE(pin));
    if (bit < CH32RV_EXTI_LINES) {
        /* Before the line is enabled: its first edge finds the callback. */
        ch32rv_exti_callback[bit] = callback;
        ch32rv_exti_param[bit] = param;
        ch32rv_exti_calls = ch32rv_exti_call;
    }
    ch32rv_exti_route(pin, mode);
}

void attachInterruptParam(pin_size_t pin, voidFuncPtrParam callback,
                          PinStatus mode, void *param)
{
    if (callback) {
        ch32rv_exti_set(pin, mode, callback, param);
    }
}

void attachInterrupt(pin_size_t pin, voidFuncPtr callback, PinStatus mode)
{
    if (callback) {
        ch32rv_exti_set(pin, mode, ch32rv_exti_call_plain, (void *)callback);
    }
}

/* A line that only wakes the chip (or a library's own, SerialSoftUSB's D-):
 * its edge as attachInterrupt() would set it, keeping any callback already
 * attached to that pin - without touching the callbacks' table. */
void ch32rv_exti_configure(pin_size_t pin, PinStatus mode)
{
    pin = CH32RV_PIN_RESOLVE(pin);
    if (CH32RV_PIN_PORT(pin) >= CH32RV_PORT_COUNT || CH32RV_PIN_BIT(pin) >= CH32RV_EXTI_LINES) {
        return;
    }
    ch32rv_exti_route(pin, mode);
}

/* Undoes ch32rv_exti_configure() (CH32RV.disableWakeup()): the line off
 * unless attachInterrupt() holds it. */
void ch32rv_exti_unconfigure(pin_size_t pin)
{
    pin = CH32RV_PIN_RESOLVE(pin);
    const uint8_t bit = (uint8_t)CH32RV_PIN_BIT(pin);
    if (CH32RV_PIN_PORT(pin) >= CH32RV_PORT_COUNT || bit >= CH32RV_EXTI_LINES || ch32rv_exti_callback[bit]) {
        return;
    }
    const uint32_t mask = 1u << bit;
    const uint32_t lock = ch32rv_cores_lock();
    CH32RV_EXTI_INTENR &= ~mask;
    CH32RV_EXTI_RTENR &= ~mask;
    CH32RV_EXTI_FTENR &= ~mask;
    CH32RV_EXTI_INTFR = mask;
    ch32rv_cores_unlock(lock);
}

void detachInterrupt(pin_size_t pin)
{
    pin = CH32RV_PIN_RESOLVE(pin);
    const uint8_t bit = (uint8_t)CH32RV_PIN_BIT(pin);

    if (CH32RV_PIN_PORT(pin) >= CH32RV_PORT_COUNT || bit >= CH32RV_EXTI_LINES) {
        return;
    }
    const uint32_t mask = 1u << bit;
    const uint32_t lock = ch32rv_cores_lock();
    CH32RV_EXTI_INTENR &= ~mask;
    CH32RV_EXTI_RTENR &= ~mask;
    CH32RV_EXTI_FTENR &= ~mask;
    CH32RV_EXTI_INTFR = mask;
    ch32rv_cores_unlock(lock);
    ch32rv_exti_callback[bit] = 0;
    ch32rv_exti_param[bit] = 0;
}

/* Clearing INTFR before the callback means an edge that arrives while the
 * callback runs is not lost. */
void ch32rv_exti_dispatch(uint32_t lines)
{
    const uint32_t pending = CH32RV_EXTI_INTFR & lines;
    ch32rv_exti_seen |= pending;
    CH32RV_EXTI_INTFR = pending;
    if (ch32rv_exti_calls) {
        ch32rv_exti_calls(pending);
    }
}

/* One ISR per EXTI vector this variant has; the names come from the generated
 * vector table, so a family that groups the lines differently needs no change
 * here. The vector is crt0's weak jump to <handler>_dispatch (CH32RV_EXTI in
 * vectors_*.inc), defined here strongly: linked with this file, the dispatch
 * always takes the vector. A library that owns a vector for its timing
 * (SerialSoftUSB's EXTI7_0 on the V00x) defines the vector itself, strongly,
 * and hands the other lines' edges to ch32rv_exti_dispatch(), so
 * attachInterrupt() still works beside it. */
#define CH32RV_EXTI_DEFINE_ISR(handler, group_mask, irqn)      \
    CH32RV_INTERRUPT void handler##_dispatch(void);          \
    CH32RV_INTERRUPT void handler##_dispatch(void)           \
    {                                                        \
        ch32rv_exti_dispatch(group_mask);                      \
    }
CH32RV_EXTI_GROUPS(CH32RV_EXTI_DEFINE_ISR)
#undef CH32RV_EXTI_DEFINE_ISR
