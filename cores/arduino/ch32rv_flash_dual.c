/* CH32RV_FLASH_STORE_DUAL: two banks of [gen, crc, T], written in turn. */
#include "ch32rv_flash.h"
#include "internal/ch32rv_flash_pages.h"

#define HEAD ((uint32_t)sizeof(ch32rv_flash_dual_head_t))

static uint32_t crc_add(uint32_t c, const volatile uint8_t *p, uint32_t n)
{
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) {
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
        }
    }
    return c;
}

static uint32_t bank_bytes(uint32_t len)
{
    return CH32RV_FLASH_UNITS_FOR(HEAD + len) * CH32RV_FLASH_UNIT_SIZE;
}

/* The bank written last of the whole ones, -1 if neither is; its gen in *gen. */
static int newest(const volatile uint8_t *s, uint32_t len, uint32_t *gen)
{
    uint32_t g[2];
    bool ok[2];
    for (int b = 0; b < 2; b++) {
        const volatile uint8_t *p = s + (uint32_t)b * bank_bytes(len);
        const volatile uint32_t *w = (const volatile uint32_t *)p;
        g[b] = w[0];
        ok[b] = w[1] == ~crc_add(crc_add(0xFFFFFFFFu, p, 4u), p + HEAD, len);
    }
    const int k = ok[0] && ok[1] ? (int32_t)(g[1] - g[0]) > 0 : ok[0] ? 0 : ok[1] ? 1 : -1;
    *gen = k < 0 ? 0u : g[k];
    return k;
}

bool ch32rv_flash_dual_read(const volatile void *store, void *data, uint32_t len)
{
    const volatile uint8_t *s = (const volatile uint8_t *)store;
    uint32_t gen;
    const int k = newest(s, len, &gen);
    if (k < 0) {
        return false;
    }
    const volatile uint8_t *f = s + (uint32_t)k * bank_bytes(len) + HEAD;
    uint8_t *d = (uint8_t *)data;
    for (uint32_t i = 0; i < len; i++) {
        d[i] = f[i];
    }
    return true;
}

bool ch32rv_flash_dual_write(const volatile void *store, const void *data, uint32_t len)
{
    uint32_t gen;
    const int k = newest((const volatile uint8_t *)store, len, &gen);
    const uint32_t a = CH32RV_FLASH_ADDR(store) + (k == 0 ? bank_bytes(len) : 0u);
    ch32rv_flash_dual_head_t head;
    head.gen = gen + 1u;
    head.crc = ~crc_add(crc_add(0xFFFFFFFFu, (const volatile uint8_t *)&head.gen, 4u), (const volatile uint8_t *)data, len);
    const uint8_t *d = (const uint8_t *)data;
    const uint32_t first = len < CH32RV_FLASH_UNIT_SIZE - HEAD ? len : CH32RV_FLASH_UNIT_SIZE - HEAD;
    bool ok = ch32rv_flash_write_unit_parts(a, &head, HEAD, d, first);
    for (uint32_t o = first; ok && o < len; o += CH32RV_FLASH_UNIT_SIZE) {
        const uint32_t n = len - o < CH32RV_FLASH_UNIT_SIZE ? len - o : CH32RV_FLASH_UNIT_SIZE;
        ok = ch32rv_flash_write_unit_len(a + HEAD + o, d + o, n);
    }
    return ok;
}
