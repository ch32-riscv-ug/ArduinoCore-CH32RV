/* CH32RV.waitForPin(): a pin waited for with no handler of the sketch's. The
 * CPU sleeps in WFE - the wfi of PFIC_SCTLR's WFITOWFE, which the core clears
 * on each wfi, so it is set again before every one. The pin's EXTI line has
 * its event on (EVENR), which wakes WFE at the edge, and its interrupt request
 * (INTENR), without which CH32's INTFR does not record the edge (measured:
 * EVENR alone woke nothing that INTFR showed). The vector stays as it was: off,
 * INTFR holds the edge; on (another pin's attachInterrupt() in the same group),
 * ch32rv_exti_dispatch() takes it into ch32rv_exti_seen. SEVONPEND wakes it on
 * any interrupt that comes pending too - SysTick's every millisecond, which
 * keeps the timeout. An edge between the look and the wfi leaves the event
 * set, and the wfi falls through. A sleep this light keeps every clock.
 * The services (USB, the network, USB PD) run between the sleeps, as in
 * delay(). Awake where a sleep would stop a DMA at work (ch32rv_wfi.h), and on
 * V103 (QingKe V3A): SysTick does not end its WFI / WFE, so the timeout never
 * came and millis() stood still across the wait (measured, as lightSleep()'s
 * last second in ch32rv_power.c). */
#include "Arduino.h"
#include "internal/ch32rv_power.h"
#include "internal/ch32rv_registers.h"
#include "internal/ch32rv_wfi.h"

extern volatile uint32_t ch32rv_exti_seen;                          /* ch32rv_exti_seen.c */

uint32_t ch32rv_exti_event_claim(pin_size_t pin, PinStatus mode);   /* wiring_interrupts.c */
void ch32rv_exti_event_release(uint32_t mask);

#define SCTLR_SLEEPDEEP (1u << 2)
#define SCTLR_WFITOWFE  (1u << 3)
#define SCTLR_SEVONPEND (1u << 4)

int ch32rv_pin_wait(int pin, int mode, uint32_t timeout_ms)
{
    if (!digitalPinIsValid(pin)) {
        return 0;
    }
    const PinStatus edge = mode == HIGH ? RISING : mode == LOW ? FALLING : (PinStatus)mode;
    if (edge != RISING && edge != FALLING && edge != CHANGE) {
        return 0;
    }
    const uint32_t mask = ch32rv_exti_event_claim((pin_size_t)pin, edge);
    if (!mask) {
        return 0;
    }
    /* The level after the edges are on: a change after this read is in INTFR. */
    int seen = (mode == HIGH || mode == LOW) && (int)digitalRead((pin_size_t)pin) == mode;
    const uint32_t start = millis();
    /* SLEEPDEEP off, SEVONPEND on, both put back as they were (on H41x the
     * register is the two cores' one). */
    const uint32_t keep = CH32RV_PFIC_SCTLR & (SCTLR_SLEEPDEEP | SCTLR_SEVONPEND);
    CH32RV_PFIC_SCTLR = (CH32RV_PFIC_SCTLR & ~SCTLR_SLEEPDEEP) | SCTLR_SEVONPEND;
    while (!seen) {
        if ((CH32RV_EXTI_INTFR | ch32rv_exti_seen) & mask) {
            seen = 1;
            break;
        }
        if (timeout_ms != 0u && (uint32_t)(millis() - start) >= timeout_ms) {
            break;
        }
        yield();
        if (ch32rv_wfi_allowed()) {
            CH32RV_PFIC_SCTLR |= SCTLR_WFITOWFE;
            __asm__ volatile ("wfi");
        }
    }
    CH32RV_PFIC_SCTLR = (CH32RV_PFIC_SCTLR & ~(SCTLR_SLEEPDEEP | SCTLR_SEVONPEND)) | keep;
    ch32rv_exti_event_release(mask);
    return seen;
}
