/* CH32RV.idle() (CH32RVSystem.h): the core's sleep mode - the CPU waits in
 * WFI, SLEEPDEEP clear, so every clock and peripheral keeps running and any
 * interrupt (SysTick's each millisecond among them) wakes it. Where a WFI
 * stops a DMA at work, or loses what it writes, it waits awake instead (internal/ch32rv_wfi.h). A file
 * of its own, linked only when called. */
#include "CH32RVSystem.h"

#include "Arduino.h"
#include "internal/ch32rv_registers.h"
#include "internal/ch32rv_wfi.h"

namespace arduino {

void CH32RVSystem::idle(uint32_t ms)
{
#if defined(CH32RV_SERIES_CH32V103)
    /* QingKe V3A: SysTick does not end a WFI (ch32rv_power.c, 2026-11-18),
     * so a WFI with nothing else to wake it never comes back: waited out. */
    const uint32_t t0 = millis();
    do {
        yield();
    } while (millis() - t0 < ms);
#else
    /* SLEEPDEEP clear: sleep, not stop. Put back after: on H41x PFIC_SCTLR
     * is the two cores' one, and the V3F's wait keeps SLEEPDEEP on. */
    const uint32_t sctlr = CH32RV_PFIC_SCTLR;
    CH32RV_PFIC_SCTLR = sctlr & ~(1u << 2);
    const uint32_t t0 = millis();
    do {
        yield();
        if (ch32rv_wfi_allowed()) {
            __asm__ volatile("wfi");
        }
    } while (millis() - t0 < ms);
    CH32RV_PFIC_SCTLR = (CH32RV_PFIC_SCTLR & ~(1u << 2)) | (sctlr & (1u << 2));
#endif
}

}   // namespace arduino
