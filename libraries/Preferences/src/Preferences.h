/* Named values kept in the code flash across resets, uploads and power cuts: ESP32's Preferences API over
 * ch32rv_flash.h (docs/guide/flash-store.md: what the code flash can and cannot do).
 *
 *     Preferences prefs;
 *     prefs.begin("app");                         // a namespace, up to 15 characters
 *     uint32_t n = prefs.getUInt("boots", 0);     // 0 when there is none yet
 *     prefs.putUInt("boots", n + 1);
 *     prefs.end();
 *
 * All Preferences objects share one area of the flash, kept with the CH32RV_FLASH_STORE areas. A put that changes a
 * value writes the whole set of values anew into the units after those that hold it now, so a power cut leaves the
 * set before, and the erases spread over the area. A put of the value that is there already writes nothing.
 * Not for interrupt handlers; on H41x, from one core only. */
#pragma once

#include <Arduino.h>
#include <ch32rv_flash.h>

typedef struct {
    ch32rv_flash_unit_t *unit;
    uint32_t units; /* even */
} ch32rv_preferences_area_t;
extern "C" const ch32rv_preferences_area_t ch32rv_preferences_area;

/* The area's size, once in the sketch, outside every function; without it 512 bytes to 16 KiB by series
 * (CH32RV_PREFERENCES_DEFAULT_SIZE). The values take at most half of it; it is rounded up to an even number of units
 * (CH32RV_FLASH_UNIT_SIZE), and at most 128 KiB.
 *
 *     PREFERENCES_AREA(16384);           // at the very end of the flash, after every CH32RV_FLASH_STORE
 *     PREFERENCES_AREA(16384, a_prefs);  // among them, in the order of the names, as they are
 *
 * What comes later in that order decides where an area is: adding Preferences at the end to a sketch that has
 * CH32RV_FLASH_STORE areas moves those, and a name before theirs leaves them where they are. */
#define PREFERENCES_AREA(...)                                                                             \
    CH32RV_PREFERENCES_PICK_(__VA_ARGS__, CH32RV_PREFERENCES_NAMED_, CH32RV_PREFERENCES_LAST_, ~)(__VA_ARGS__)
#define CH32RV_PREFERENCES_PICK_(a, b, macro, ...) macro
#define CH32RV_PREFERENCES_NAMED_(bytes, name) CH32RV_PREFERENCES_AREA_(bytes, #name, name)
#define CH32RV_PREFERENCES_LAST_(bytes)        CH32RV_PREFERENCES_AREA_(bytes, "~preferences", ch32rv_preferences_last)
#define CH32RV_PREFERENCES_UNITS_(bytes)       (2u * CH32RV_FLASH_UNITS_FOR(((bytes) + 1u) / 2u))
#define CH32RV_PREFERENCES_AREA_(bytes, order, name)                                                      \
    static_assert((bytes) >= 1 && (bytes) <= 131072, "PREFERENCES_AREA: 1 to 131072 bytes");              \
    extern "C" {                                                                                          \
    __attribute__((section(".ch32rv_store." order), aligned(CH32RV_FLASH_UNIT_SIZE)))                     \
    ch32rv_flash_unit_t name[CH32RV_PREFERENCES_UNITS_(bytes)];                                           \
    extern const ch32rv_preferences_area_t ch32rv_preferences_area = {name, CH32RV_PREFERENCES_UNITS_(bytes)}; \
    }                                                                                                     \
    static_assert(true, "")

#if CH32RV_FLASH_UNIT_SIZE >= 4096u
#define CH32RV_PREFERENCES_DEFAULT_SIZE (2u * CH32RV_FLASH_UNIT_SIZE)
#elif CH32RV_FLASH_UNIT_SIZE <= 64u
#define CH32RV_PREFERENCES_DEFAULT_SIZE (8u * CH32RV_FLASH_UNIT_SIZE)
#else
#define CH32RV_PREFERENCES_DEFAULT_SIZE (16u * CH32RV_FLASH_UNIT_SIZE)
#endif

typedef enum { PT_I8, PT_U8, PT_I16, PT_U16, PT_I32, PT_U32, PT_I64, PT_U64, PT_STR, PT_BLOB, PT_INVALID } PreferenceType;

class Preferences {
public:
    /* false: a name that is empty or over 15 characters, begun already, or - read only - a namespace with no value. */
    bool begin(const char *name, bool readOnly = false);
    void end() { _open = false; }

    bool clear();                 /* the namespace's values */
    bool remove(const char *key); /* false: there is none */

    /* The bytes stored; 0: the key is empty or over 15 characters, read only, no room, or the flash failed. */
    size_t putChar(const char *key, int8_t value) { return put(key, PT_I8, &value, sizeof value); }
    size_t putUChar(const char *key, uint8_t value) { return put(key, PT_U8, &value, sizeof value); }
    size_t putShort(const char *key, int16_t value) { return put(key, PT_I16, &value, sizeof value); }
    size_t putUShort(const char *key, uint16_t value) { return put(key, PT_U16, &value, sizeof value); }
    size_t putInt(const char *key, int32_t value) { return put(key, PT_I32, &value, sizeof value); }
    size_t putUInt(const char *key, uint32_t value) { return put(key, PT_U32, &value, sizeof value); }
    size_t putLong(const char *key, int32_t value) { return putInt(key, value); }
    size_t putULong(const char *key, uint32_t value) { return putUInt(key, value); }
    size_t putLong64(const char *key, int64_t value) { return put(key, PT_I64, &value, sizeof value); }
    size_t putULong64(const char *key, uint64_t value) { return put(key, PT_U64, &value, sizeof value); }
    size_t putFloat(const char *key, float value) { return put(key, PT_BLOB, &value, sizeof value); }
    size_t putDouble(const char *key, double value) { return put(key, PT_BLOB, &value, sizeof value); }
    size_t putBool(const char *key, bool value) { return putUChar(key, value ? 1 : 0); }
    size_t putString(const char *key, const char *value) { return value ? put(key, PT_STR, value, strlen(value)) : 0; }
    size_t putString(const char *key, const String &value) { return put(key, PT_STR, value.c_str(), value.length()); }
    size_t putBytes(const char *key, const void *value, size_t len)
    {
        return value && len ? put(key, PT_BLOB, value, len) : 0;
    }

    bool isKey(const char *key) { return find(key) != nullptr; }
    PreferenceType getType(const char *key);

    /* The value; the default when there is none, or it was put with another type's function. */
    int8_t getChar(const char *key, int8_t def = 0) { return get(key, PT_I8, def); }
    uint8_t getUChar(const char *key, uint8_t def = 0) { return get(key, PT_U8, def); }
    int16_t getShort(const char *key, int16_t def = 0) { return get(key, PT_I16, def); }
    uint16_t getUShort(const char *key, uint16_t def = 0) { return get(key, PT_U16, def); }
    int32_t getInt(const char *key, int32_t def = 0) { return get(key, PT_I32, def); }
    uint32_t getUInt(const char *key, uint32_t def = 0) { return get(key, PT_U32, def); }
    int32_t getLong(const char *key, int32_t def = 0) { return get(key, PT_I32, def); }
    uint32_t getULong(const char *key, uint32_t def = 0) { return get(key, PT_U32, def); }
    int64_t getLong64(const char *key, int64_t def = 0) { return get(key, PT_I64, def); }
    uint64_t getULong64(const char *key, uint64_t def = 0) { return get(key, PT_U64, def); }
    float getFloat(const char *key, float def = NAN) { return get(key, PT_BLOB, def); }
    double getDouble(const char *key, double def = NAN) { return get(key, PT_BLOB, def); }
    bool getBool(const char *key, bool def = false) { return getUChar(key, def ? 1 : 0) == 1; }
    String getString(const char *key, const String &def = String());
    /* The string into value, and its length with the NUL; 0: there is none, or it does not fit. */
    size_t getString(const char *key, char *value, size_t maxLen);
    size_t getBytesLength(const char *key);
    /* The bytes copied; 0: there is none, or it does not fit. */
    size_t getBytes(const char *key, void *buf, size_t maxLen);

    /* The room left, in entries of 32 bytes as ESP32 counts it. */
    size_t freeEntries();

private:
    char _name[16];
    bool _open = false, _readOnly = false;

    template <typename T> T get(const char *key, PreferenceType type, T def)
    {
        load(key, type, &def, sizeof def);
        return def;
    }
    size_t put(const char *key, PreferenceType type, const void *value, size_t len);
    const uint8_t *find(const char *key, PreferenceType type = PT_INVALID);
    bool load(const char *key, PreferenceType type, void *value, size_t len);
    bool write(const char *key, PreferenceType type, const void *value, size_t len);
};
