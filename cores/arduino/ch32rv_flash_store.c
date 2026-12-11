/* Layer 2 of ch32rv_flash.h: a CH32RV_FLASH_STORE(T, name) read into and
 * written from a T in RAM, a unit at a time. */
#include "ch32rv_flash.h"

void ch32rv_flash_store_read(const volatile void *store, void *data, uint32_t len)
{
    const volatile uint8_t *f = (const volatile uint8_t *)store;
    uint8_t *d = (uint8_t *)data;
    for (uint32_t i = 0; i < len; i++) {
        d[i] = f[i];
    }
}

bool ch32rv_flash_store_write(const volatile void *store, const void *data, uint32_t len)
{
    const uint32_t a = CH32RV_FLASH_ADDR(store);
    const uint8_t *src = (const uint8_t *)data;
    for (uint32_t off = 0; off < len; off += CH32RV_FLASH_UNIT_SIZE) {
        const uint32_t n = len - off < CH32RV_FLASH_UNIT_SIZE ? len - off : CH32RV_FLASH_UNIT_SIZE;
        if (!ch32rv_flash_write_unit_len(a + off, src + off, n)) {
            return false;
        }
    }
    return true;
}
