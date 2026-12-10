/* One word read or written where the bus may refuse it (past the end of a
 * memory), the access fault caught instead of stopping the program:
 * ch32rv_fault_probe.c. The fault handler comes with these functions only;
 * a sketch that calls them (or ch32rv_flash_chip_size(),
 * ch32rv_ram_chip_size()) cannot define its own HardFault_Handler. Not for
 * sketches. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* false when the read faulted (*v left as it was). */
bool ch32rv_fault_probe_load(uint32_t addr, uint32_t *v);
/* false when the write faulted. */
bool ch32rv_fault_probe_store(uint32_t addr, uint32_t v);

#ifdef __cplusplus
}
#endif
