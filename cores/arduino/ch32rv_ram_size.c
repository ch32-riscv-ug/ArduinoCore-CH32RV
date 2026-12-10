/* The RAM this build is linked for (internal/ch32rv_ram.h). */
#include <stdint.h>

#include "internal/ch32rv_ram.h"

extern char _ch32rv_ram_length[];

uint32_t ch32rv_ram_size(void)
{
    return (uint32_t)(uintptr_t)_ch32rv_ram_length;
}
