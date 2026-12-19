/* The handler a vector of the table enters: the entry itself where the table
 * holds addresses (mtvec mode 3, every family but V103), the target of the
 * entry's jump where it holds jump instructions (V103, mode 1; crt0_ch32.S).
 * 0 for a reserved entry. */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

extern const uint32_t _vector_base[];

static inline uint32_t ch32rv_vector_handler(uint32_t irqn)
{
    const uint32_t entry = _vector_base[irqn];
#if defined(CH32RV_SERIES_CH32V103)
    if ((entry & 0xFFFu) != 0x06Fu) {            /* jal x0 (j) */
        return 0;
    }
    uint32_t imm = ((entry >> 21) & 0x3FFu) << 1 | ((entry >> 20) & 1u) << 11 | (entry & 0xFF000u) |
                   ((entry >> 31) & 1u) << 20;
    if (imm & 0x100000u) {
        imm |= 0xFFE00000u;
    }
    return (uint32_t)(uintptr_t)&_vector_base[irqn] + imm;
#else
    return entry;
#endif
}

#ifdef __cplusplus
}
#endif
