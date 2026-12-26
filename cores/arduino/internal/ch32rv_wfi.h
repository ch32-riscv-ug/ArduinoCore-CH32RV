/* Whether the CPU may wait in WFI / WFE with the peripherals running
 * (CH32RV.idle(), CH32RV.waitForPin()).
 *
 * On V003, V20x, X03x and V30x every bus master stops while the CPU is in the
 * core's sleep mode, AHBPCENR.SRAMEN set or not: a DMA channel stands still
 * until the next interrupt (a 256-byte copy of 5-23 us took about 780 us, an
 * ADC run lost 97 of 100 conversions), and the USB's own DMA the same way -
 * bytes received over X035's USB came out changed. On X3x5 a DMA runs on, but
 * what it writes to the SRAM is lost: of a 256-byte fill the first 44 bytes
 * arrived, and the completion interrupt came as if nothing were wrong. So on
 * all of these the CPU stays awake while one of them works. On V00x (V002 and
 * up), V205, L103 / M103, V4x7, H41x and M030 they run on in WFI, and this is
 * a constant. V103
 * never waits in WFI (its SysTick does not end one). */
#pragma once

#include <stdbool.h>

#if defined(CH32RV_SERIES_CH32V003) || defined(CH32RV_SERIES_CH32V203) || defined(CH32RV_SERIES_CH32V208) || \
    defined(CH32RV_SERIES_CH32X033) || defined(CH32RV_SERIES_CH32X035) || defined(CH32RV_SERIES_CH32V303) || \
    defined(CH32RV_SERIES_CH32V305) || defined(CH32RV_SERIES_CH32V307) || defined(CH32RV_SERIES_CH32V317) || \
    defined(CH32RV_SERIES_CH32X305) || defined(CH32RV_SERIES_CH32X315)
#ifdef __cplusplus
extern "C"
#endif
bool ch32rv_wfi_allowed(void);   /* ch32rv_wfi.c */
#elif defined(CH32RV_SERIES_CH32V103)
static inline bool ch32rv_wfi_allowed(void) { return false; }
#else
static inline bool ch32rv_wfi_allowed(void) { return true; }
#endif
