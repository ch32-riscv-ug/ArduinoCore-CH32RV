/* Programming the flash a page at a time, for the core and its libraries
 * (Update, the USB firmware classes, which take an image in pieces of a page,
 * out of order for UF2): they erase with ch32rv_flash_erase_unit() and then
 * program the pages. Not for sketches: ch32rv_flash_write_unit()
 * (ch32rv_flash.h) erases and writes a whole unit and reads it back. Here a
 * page goes where the caller says, so writing a page that is not erased is
 * the caller's to avoid. Same addresses and refusals as ch32rv_flash.h. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Program the CH32RV_FLASH_WRITE_SIZE bytes at addr (aligned to that size,
 * erased) from data (word-aligned). */
bool ch32rv_flash_program_page(uint32_t addr, const uint32_t *data);

#ifdef __cplusplus
}
#endif
