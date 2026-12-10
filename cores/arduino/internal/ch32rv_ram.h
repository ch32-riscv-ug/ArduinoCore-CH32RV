/* RAM sizes for CH32RV.getRamSize() / getRamChipSize() / getMaxAllocHeap()
 * (libraries/CH32RV). Each is linked only with its caller. */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The RAM this build is linked for, in bytes: the variant's RAM (with the
 * RAM Split menu's share where there is one); on CH32H41x's V5F its ITCM,
 * DTCM and the shared SRAM together. */
uint32_t ch32rv_ram_size(void);
/* The SRAM the chip really has, in bytes (ch32rv_ram_chip_size.c). */
uint32_t ch32rv_ram_chip_size(void);
/* The largest block one malloc() can hand out now (ch32rv_heap_max_alloc.c). */
uint32_t ch32rv_heap_max_alloc(void);

#ifdef __cplusplus
}
#endif
