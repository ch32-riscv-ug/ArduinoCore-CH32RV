/* The USER option byte: the chip's settings the option bytes hold (the reset
 * pin, the watchdog, where it starts, ...), loaded at each reset. Its bits are
 * the series' reference manual's.
 *
 *     uint32_t user = ch32rv_option_user();          // as loaded at the last reset
 *     ch32rv_option_user_set(1u << 5, 1u << 5);       // V003 / V006: START_MODE, start in the BOOT area
 *
 * ch32rv_option_user_set() rewrites the option bytes - every byte as it was,
 * USER's `mask` bits set to `value` - and resets the chip to load them. It
 * returns only when there is nothing to do (true: USER is so already) or it
 * cannot (false: the flash is read-protected, or the option bytes hold the
 * value and the chip still loads another). Each rewrite erases the option
 * bytes once: call it when the value differs, not in a loop. The Tools menus
 * kept in USER (Reset Pin, Watchdog Auto Start, Flash / RAM Split) are set at
 * boot the same way.
 *
 * DATA0 and DATA1: two bytes of the sketch's own in the option bytes, kept
 * across uploads that leave the option bytes alone and across a full erase
 * of the program flash.
 *
 *     uint8_t d = ch32rv_option_data(0);          // DATA0, 0xFF when never written
 *     ch32rv_option_data_set(0, 0x5A);
 *
 * ch32rv_option_data_set() rewrites the option bytes - every other byte as it
 * was - and returns without a reset; nothing is written when the byte holds
 * the value already. False for an index past 1 and on a read-protected flash.
 * Each rewrite erases the option bytes once: not in a loop. CH32V103 reads
 * the old value until the next reset. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

uint32_t ch32rv_option_user(void);
bool ch32rv_option_user_set(uint32_t value, uint32_t mask);
uint8_t ch32rv_option_data(uint8_t index);
bool ch32rv_option_data_set(uint8_t index, uint8_t value);

#ifdef __cplusplus
}
#endif
