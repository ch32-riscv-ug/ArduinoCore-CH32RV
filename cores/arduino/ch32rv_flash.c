/* See ch32rv_flash.h. */
#include "ch32rv_flash.h"

#include "internal/ch32rv_flash_ops.h"

/* From the linker script: LENGTH(FLASH), and where the image ends in flash. */
extern uint8_t _ch32rv_flash_length[], _ch32rv_image_end[];
/* FLASH_FAR: the code flash past the zero-wait part, right after FLASH. */
extern uint8_t _ch32rv_flash_far_length[];

uint32_t ch32rv_flash_size(void)
{
#if CH32RV_FLASH_SELF_WRITE
    return (FL_CFGR0 & CFGR0_DBMODE) ? 960u * 1024u : 480u * 1024u;
#else
    return (uint32_t)(uintptr_t)_ch32rv_flash_length;
#endif
}

uint32_t ch32rv_flash_far_size(void)
{
#if CH32RV_FLASH_SELF_WRITE
    return 0;
#else
    return (uint32_t)(uintptr_t)_ch32rv_flash_far_length;
#endif
}

uint32_t ch32rv_flash_erase_size(void)
{
    return CH32RV_FLASH_ERASE_SIZE;
}

/* Inside the code flash (clear of the running image where it runs from
 * flash) or the BOOT area, aligned to `unit`. */
static bool range_ok(uint32_t addr, uint32_t length, uint32_t unit)
{
    const uint32_t end = addr + length;
    if (((addr | length) & (unit - 1u)) || !length || end < addr) {
        return false;
    }
#if CH32RV_FLASH_BOOT_SIZE
    if (addr >= CH32RV_FLASH_BOOT_START && end <= CH32RV_FLASH_BOOT_START + CH32RV_FLASH_BOOT_SIZE) {
        return true;
    }
#endif
#if CH32RV_FLASH_SELF_WRITE
    const uint32_t from = FLASH_MEM;
#else
    const uint32_t from = FLASH_MEM | (uint32_t)(uintptr_t)_ch32rv_image_end;
#endif
    return addr >= from && end <= FLASH_MEM + ch32rv_flash_size() + ch32rv_flash_far_size();
}

bool ch32rv_flash_erase(uint32_t addr, uint32_t length)
{
    if (!range_ok(addr, length, CH32RV_FLASH_ERASE_SIZE)) {
        return false;
    }
    bool ok = true;
    unlock();
    for (const uint32_t end = addr + length; addr < end && ok; addr += CH32RV_FLASH_ERASE_SIZE) {
        ok = erase_one(addr);
    }
    lock();
    return ok;
}

bool ch32rv_flash_write(uint32_t addr, const void *data, uint32_t length)
{
    if (!range_ok(addr, length, CH32RV_FLASH_MIN_WRITE)) {
        return false;
    }
    const uint8_t *src = (const uint8_t *)data;
    const bool aligned = !((uintptr_t)src & 3u);
    bool ok = true;
    unlock();
    for (const uint32_t end = addr + length; addr < end && ok;) {
#if CH32RV_FLASH_MIN_WRITE < CH32RV_FLASH_WRITE_SIZE
        if ((addr & (CH32RV_FLASH_WRITE_SIZE - 1u)) || end - addr < CH32RV_FLASH_WRITE_SIZE) {
            ok = write_half(addr, (uint16_t)(src[0] | src[1] << 8));
            addr += 2u;
            src += 2u;
            continue;
        }
#endif
        ok = write_one(addr, src, aligned);
        addr += CH32RV_FLASH_WRITE_SIZE;
        src += CH32RV_FLASH_WRITE_SIZE;
    }
    lock();
    return ok;
}
