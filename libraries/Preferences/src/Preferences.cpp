/* The area is two halves of units. A set of values lies in one half, from the start of a unit on: Head, the records,
 * the CRC-32 of both. A record is [type 1][name length << 4 | key length 1][value length 2][name][key][value]. The next
 * set goes into the units after the newest one where that half still has room, else into the other half: the newest is
 * never erased, and the units take turns.
 *
 * The halves are counted from the area's end, which stays where it is when its size changes, so a larger area still
 * finds what a smaller one wrote. A smaller one takes nothing a larger one wrote: the newest set may lie outside it. */
#include "Preferences.h"

#include <internal/ch32rv_flash_pages.h>

#define UNIT CH32RV_FLASH_UNIT_SIZE
#define PAGE CH32RV_FLASH_WRITE_SIZE

/* What a sketch without PREFERENCES_AREA() gets. */
__attribute__((section(".ch32rv_store.~preferences"), aligned(UNIT)))
static ch32rv_flash_unit_t defaultArea[CH32RV_PREFERENCES_DEFAULT_SIZE / UNIT];
extern "C" __attribute__((weak)) const ch32rv_preferences_area_t ch32rv_preferences_area = {
    defaultArea, CH32RV_PREFERENCES_DEFAULT_SIZE / UNIT};

namespace {

struct Head {
    uint32_t gen;
    uint16_t units; /* of the area when it was written */
    uint16_t len;   /* of the records */
};
#define EXTRA (sizeof(Head) + 4u)

const uint8_t *newest; /* the newest whole set, null if there is none */
uint32_t gen;          /* its gen, 0 if there is none */
bool mounted;

/* The area as it is in the flash now: the compiler sees no write to it, so it must not know whose address this is. */
const uint8_t *area()
{
    const void *p = ch32rv_preferences_area.unit;
    __asm__ volatile("" : "+r"(p) : : "memory");
    return (const uint8_t *)p;
}

uint32_t half() { return ch32rv_preferences_area.units / 2u * UNIT; }
uint32_t unitsFor(uint32_t len) { return CH32RV_FLASH_UNITS_FOR(EXTRA + len) * UNIT; }
const Head *headOf(const uint8_t *set) { return (const Head *)(const void *)set; }

uint32_t crcAdd(uint32_t c, const uint8_t *p, uint32_t n)
{
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return c;
}

/* `set`, `room` bytes from the area's end, is one that was written whole. */
bool whole(const uint8_t *set, uint32_t room)
{
    const uint32_t len = sizeof(Head) + headOf(set)->len;
    if (len + 4u > room) return false; /* as in most erased units */
    uint32_t crc;
    memcpy(&crc, set + len, sizeof crc);
    return crcAdd(0xFFFFFFFFu, set, len) == crc;
}

/* From the last unit down, only what is newer than the best so far: about two CRCs, whatever the number of sets. */
void mount()
{
    if (mounted) return;
    mounted = true;
    const uint8_t *const base = area();
    for (uint32_t at = 2u * half(); at;) {
        at -= UNIT;
        const uint8_t *set = base + at;
        if ((!newest || (int32_t)(headOf(set)->gen - gen) > 0) && whole(set, 2u * half() - at)) {
            newest = set;
            gen = headOf(set)->gen;
        }
    }
    if (newest && headOf(newest)->units > ch32rv_preferences_area.units) newest = nullptr;
}

uint32_t valueLen(const uint8_t *r) { return r[2] | (uint32_t)r[3] << 8; }
const uint8_t *valueOf(const uint8_t *r) { return r + 4 + (r[1] >> 4) + (r[1] & 15u); }
const uint8_t *after(const uint8_t *r) { return valueOf(r) + valueLen(r); }
const uint8_t *first() { return newest + sizeof(Head); }
const uint8_t *last() { return first() + headOf(newest)->len; }

/* The record is of namespace `name` and, unless null, has `key`. */
bool matches(const uint8_t *r, const char *name, const char *key)
{
    const uint32_t n = strlen(name);
    if ((r[1] >> 4) != n || memcmp(r + 4, name, n) != 0) return false;
    if (!key) return true;
    const uint32_t k = strlen(key);
    return (r[1] & 15u) == k && memcmp(r + 4 + n, key, k) == 0;
}

/* The set being written: through one page of RAM, each unit erased as it is reached. */
struct Writer {
    uint32_t page[PAGE / 4u];
    uint32_t addr, crc = 0xFFFFFFFFu;
    uint32_t fill = 0;

    explicit Writer(uint32_t a) : addr(a) {}
    void add(const void *data, uint32_t n)
    {
        const uint8_t *p = (const uint8_t *)data;
        crc = crcAdd(crc, p, n);
        while (n--) {
            ((uint8_t *)page)[fill++] = *p++;
            if (fill == PAGE) flush();
        }
    }
    /* Whether it worked shows when the set is read back. */
    void flush()
    {
        if (addr % UNIT == 0u) ch32rv_flash_erase_unit(addr);
        ch32rv_flash_program_page(addr, page);
        addr += PAGE;
        fill = 0;
    }
    void finish()
    {
        const uint32_t c = crc;
        add(&c, sizeof c);
        if (fill) flush();
    }
};

} // namespace

bool Preferences::begin(const char *name, bool readOnly)
{
    if (_open || !name || !*name || strlen(name) >= sizeof _name) return false;
    mount();
    strcpy(_name, name);
    _readOnly = readOnly;
    _open = true;
    if (readOnly && !find(nullptr)) _open = false;
    return _open;
}

/* The key's record (key null: the namespace's first), null if there is none or, given a type, it is of another. */
const uint8_t *Preferences::find(const char *key, PreferenceType type)
{
    if (_open && newest) {
        for (const uint8_t *r = first(); r < last(); r = after(r)) {
            if (matches(r, _name, key)) return type == PT_INVALID || r[0] == type ? r : nullptr;
        }
    }
    return nullptr;
}

bool Preferences::load(const char *key, PreferenceType type, void *value, size_t len)
{
    const uint8_t *r = key ? find(key, type) : nullptr;
    if (!r || valueLen(r) != len) return false;
    memcpy(value, valueOf(r), len);
    return true;
}

size_t Preferences::put(const char *key, PreferenceType type, const void *value, size_t len)
{
    if (!key || !*key || strlen(key) > 15u) return 0;
    const uint8_t *r = find(key, type);
    if (r && !_readOnly && valueLen(r) == len && memcmp(valueOf(r), value, len) == 0) return len; /* spare the flash */
    return write(key, type, value, len) ? len : 0;
}

bool Preferences::remove(const char *key) { return key && find(key) && write(key, PT_INVALID, nullptr, 0); }

bool Preferences::clear()
{
    return _open && !_readOnly && (!find(nullptr) || write(nullptr, PT_INVALID, nullptr, 0));
}

/* A new set: what is there, without `key` (null: without the namespace), and unless type is PT_INVALID the value. */
bool Preferences::write(const char *key, PreferenceType type, const void *value, size_t len)
{
    const uint32_t room = half() - EXTRA;
    if (!_open || _readOnly || len > room) return false;
    const uint32_t nameLen = strlen(_name), keyLen = key ? strlen(key) : 0u;
    uint32_t total = type == PT_INVALID ? 0u : 4u + nameLen + keyLen + len;
    const uint8_t *const from = newest ? first() : nullptr, *const to = newest ? last() : nullptr;
    for (const uint8_t *r = from; r < to; r = after(r)) {
        if (!matches(r, _name, key)) total += after(r) - r;
    }
    if (total > room) return false;

    const uint8_t *const base = area();
    const uint32_t old = newest ? newest - base : 0u, oldEnd = newest ? old + unitsFor(headOf(newest)->len) : 0u;
    const uint32_t stop = oldEnd < half() ? half() : 2u * half();
    uint32_t at = oldEnd;
    if (at + unitsFor(total) > stop) at = stop == half() ? stop : 0u;
    /* Only after the area grew: the newest set may lie across the middle, with no room beside it. */
    if (at < oldEnd && at + unitsFor(total) > old) return false;

    Writer w(CH32RV_FLASH_ADDR(base) + at);
    const Head h = {gen + 1u, (uint16_t)ch32rv_preferences_area.units, (uint16_t)total};
    w.add(&h, sizeof h);
    for (const uint8_t *r = from; r < to; r = after(r)) {
        if (!matches(r, _name, key)) w.add(r, after(r) - r);
    }
    if (type != PT_INVALID) {
        const uint8_t r[4] = {(uint8_t)type, (uint8_t)(nameLen << 4 | keyLen), (uint8_t)len, (uint8_t)(len >> 8)};
        w.add(r, sizeof r);
        w.add(_name, nameLen);
        w.add(key, keyLen);
        w.add(value, len);
    }
    w.finish();
    const uint8_t *const set = area() + at;
    /* The gen too: a flash that refuses the write (protected) still holds an older whole set here. */
    if (headOf(set)->gen != h.gen || !whole(set, 2u * half() - at)) return false;
    newest = set;
    gen = h.gen;
    return true;
}

PreferenceType Preferences::getType(const char *key)
{
    const uint8_t *r = key ? find(key) : nullptr;
    return r ? (PreferenceType)r[0] : PT_INVALID;
}

String Preferences::getString(const char *key, const String &def)
{
    const uint8_t *r = key ? find(key, PT_STR) : nullptr;
    if (!r) return def;
    String s;
    s.concat((const char *)valueOf(r), valueLen(r));
    return s;
}

size_t Preferences::getString(const char *key, char *value, size_t maxLen)
{
    const uint8_t *r = key ? find(key, PT_STR) : nullptr;
    if (!r || !value || valueLen(r) >= maxLen) return 0;
    memcpy(value, valueOf(r), valueLen(r));
    value[valueLen(r)] = 0;
    return valueLen(r) + 1u;
}

size_t Preferences::getBytesLength(const char *key)
{
    const uint8_t *r = key ? find(key, PT_BLOB) : nullptr;
    return r ? valueLen(r) : 0;
}

size_t Preferences::getBytes(const char *key, void *buf, size_t maxLen)
{
    const size_t n = getBytesLength(key);
    return n && buf && n <= maxLen && load(key, PT_BLOB, buf, n) ? n : 0;
}

size_t Preferences::freeEntries()
{
    return _open ? (half() - EXTRA - (newest ? headOf(newest)->len : 0u)) / 32u : 0;
}
