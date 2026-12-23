/* See ch32rv_flash.h. */
#ifdef CH32RV_UPDATE_LOADER
#include "internal/ch32rv_update_layout.h"
#endif
#include "ch32rv_flash.h"

#include "internal/ch32rv_flash_ops.h"
#include "internal/ch32rv_flash_pages.h"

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

/* The `size` bytes at addr, aligned to `size`: inside the code flash (clear
 * of the running image where it runs from flash) or the BOOT area. */
static bool unit_ok(uint32_t addr, uint32_t size)
{
    if (addr & (size - 1u)) {
        return false;
    }
#if CH32RV_FLASH_BOOT_SIZE
    if (addr - CH32RV_FLASH_BOOT_START < CH32RV_FLASH_BOOT_SIZE) {
        return true;   /* aligned, and the area is whole units */
    }
#endif
#if CH32RV_FLASH_SELF_WRITE
    const uint32_t from = FLASH_MEM;
#else
    const uint32_t from = FLASH_MEM | (uint32_t)(uintptr_t)_ch32rv_image_end;
#endif
#ifdef CH32RV_UPDATE_LOADER
    /* the received sketch, the one before and the records are past the sketch's own part */
    return addr - from < FLASH_MEM + CH32RV_LD_JOURNAL + CH32RV_FLASH_UNIT_SIZE - from;
#else
    return addr - from < FLASH_MEM + ch32rv_flash_size() + ch32rv_flash_far_size() - from;
#endif
}

/* A unit is whole erases (CH32RV_FLASH_UNIT_SIZE is the larger of the erase
 * and the page): one erase on every series today, and the loop folds away. */
static bool erase_unit(uint32_t addr)
{
    bool ok = true;
    for (uint32_t i = 0; ok && i < CH32RV_FLASH_UNIT_SIZE; i += CH32RV_FLASH_ERASE_SIZE) {
        ok = erase_one(addr + i);
    }
    return ok;
}

bool ch32rv_flash_write_unit_len(uint32_t addr, const void *data, uint32_t len)
{
    if (len > CH32RV_FLASH_UNIT_SIZE || !unit_ok(addr, CH32RV_FLASH_UNIT_SIZE)) {
        return false;
    }
    const uint8_t *src = (const uint8_t *)data;
    const bool aligned = ((uintptr_t)src & (sizeof(uint32_t) - 1u)) == 0u;
    const uint32_t whole = len & ~(CH32RV_FLASH_WRITE_SIZE - 1u);
    unlock();
    bool ok = erase_unit(addr);
    for (uint32_t i = 0; ok && i < whole; i += CH32RV_FLASH_WRITE_SIZE) {
        ok = write_one(addr + i, src + i, aligned);
    }
    if (ok && whole < len) {
        uint32_t page[CH32RV_FLASH_WRITE_SIZE / sizeof(uint32_t)];
        uint8_t *p = (uint8_t *)page;
        for (uint32_t i = 0; i < CH32RV_FLASH_WRITE_SIZE; i++) {
            p[i] = whole + i < len ? src[whole + i] : 0xFFu;
        }
        ok = write_one(addr + whole, p, true);
    }
    lock();
    /* What the flash reads is what was given: also a cell that did not take. */
    const volatile uint8_t *f = (const volatile uint8_t *)(uintptr_t)addr;
    for (uint32_t i = 0; ok && i < len; i++) {
        ok = f[i] == src[i];
    }
    return ok;
}

/* head (hlen bytes) then data (dlen), at most a unit together, from the
 * unit's start: each page put together in a page on the stack. */
bool ch32rv_flash_write_unit_parts(uint32_t addr, const void *head, uint32_t hlen, const void *data, uint32_t dlen)
{
    const uint32_t len = hlen + dlen;
    if (len > CH32RV_FLASH_UNIT_SIZE || !unit_ok(addr, CH32RV_FLASH_UNIT_SIZE)) {
        return false;
    }
    const uint8_t *h = (const uint8_t *)head, *d = (const uint8_t *)data;
    uint32_t page[CH32RV_FLASH_WRITE_SIZE / sizeof(uint32_t)];
    uint8_t *p = (uint8_t *)page;
    unlock();
    bool ok = erase_unit(addr);
    for (uint32_t at = 0; ok && at < len; at += CH32RV_FLASH_WRITE_SIZE) {
        for (uint32_t i = 0; i < CH32RV_FLASH_WRITE_SIZE; i++) {
            const uint32_t k = at + i;
            p[i] = k < hlen ? h[k] : k < len ? d[k - hlen] : 0xFFu;
        }
        ok = write_one(addr + at, p, true);
    }
    lock();
    const volatile uint8_t *f = (const volatile uint8_t *)(uintptr_t)addr;
    for (uint32_t k = 0; ok && k < len; k++) {
        ok = f[k] == (k < hlen ? h[k] : d[k - hlen]);
    }
    return ok;
}

bool ch32rv_flash_erase_unit(uint32_t addr)
{
    if (!unit_ok(addr, CH32RV_FLASH_UNIT_SIZE)) {
        return false;
    }
    unlock();
    bool ok = erase_unit(addr);
    lock();
    const volatile uint32_t *f = (const volatile uint32_t *)(uintptr_t)addr;
    for (uint32_t i = 0; ok && i < CH32RV_FLASH_UNIT_SIZE / 4u; i++) {
        ok = f[i] == CH32RV_FLASH_ERASED_WORD;
    }
    return ok;
}

bool ch32rv_flash_read_unit(uint32_t addr, ch32rv_flash_unit_t *unit)
{
    if (!unit_ok(addr, CH32RV_FLASH_UNIT_SIZE)) {
        return false;
    }
    const volatile uint32_t *f = (const volatile uint32_t *)(uintptr_t)addr;
    for (uint32_t i = 0; i < CH32RV_FLASH_UNIT_SIZE / sizeof(uint32_t); i++) {
        unit->words[i] = f[i];
    }
    return true;
}

bool ch32rv_flash_program_page(uint32_t addr, const uint32_t *data)
{
    if (!unit_ok(addr, CH32RV_FLASH_WRITE_SIZE)) {
        return false;
    }
    unlock();
    const bool ok = write_one(addr, (const uint8_t *)data, true);
    lock();
    return ok;
}
