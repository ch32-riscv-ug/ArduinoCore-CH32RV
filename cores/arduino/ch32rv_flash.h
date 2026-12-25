/* Erasing and programming flash from the running program: the code flash and,
 * on the series that let a program write it, the BOOT area.
 *
 * Advanced use. For data that must last, an SD card or an I2C EEPROM is the
 * recommended place (docs/guide/flash-store.ja.md). The code flash wears out (10K
 * erases on some series); re-uploading a sketch may erase what was kept
 * (depends on the route and the tool version); it is erased and written a
 * whole unit (CH32RV_FLASH_UNIT_SIZE: 64 B to 8 KiB by series) at a time;
 * and on V003, V00x, M030, V103, L103, X035 and V205 the CPU and interrupts stop while it is
 * busy (a unit takes about 6 ms on V003: UART bytes are lost; millis()
 * still counts the time).
 *
 * Every series has the same functions; each costs nothing unless called.
 * They take the flash's own addresses: the code flash from
 * CH32RV_FLASH_CODE_START (0x08000000), the BOOT area from
 * CH32RV_FLASH_BOOT_START. A pointer into a CH32RV_FLASH_STORE area holds the
 * link address (the code flash is linked at 0 on every series):
 * CH32RV_FLASH_ADDR() turns it into the flash's own. Flash reads as ordinary
 * memory.
 *
 * They refuse - return false and touches nothing - an address that is not
 * aligned to the unit, is not inside the code flash or the BOOT area
 * or, where the program runs from flash, falls in the program itself.
 * CH32H41x run from RAM (CH32RV_FLASH_SELF_WRITE), so there the whole code
 * flash, the program's own image included, can be rewritten and the next
 * reset runs what was written. They also return false on a write protection
 * error or when the flash does not finish; what the unit then holds is
 * undefined.
 *
 * Steps: EVT FLASH_ErasePage_Fast / FLASH_ProgramPage_Fast / FLASH_BufLoad of
 * each series, or FLASH_ROM_ERASE / FLASH_ROM_WRITE where there is no fast
 * erase (V4x7, X3x5, H41x), a page at a time. Nothing is written by halfwords
 * (V00x, M030, X03x, L103 and V205 have no halfword program) and nothing is
 * written into a unit without erasing it first (0xE339 series and M030 garble
 * a page written twice). */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#if defined(CH32RV_SERIES_CH32H417) || defined(CH32RV_SERIES_CH32H416) || defined(CH32RV_SERIES_CH32H415)
#define CH32RV_FLASH_SELF_WRITE 1
#else
#define CH32RV_FLASH_SELF_WRITE 0
#endif

/* CH32RV_FLASH_ERASE_SIZE: the chip's smallest erase. CH32RV_FLASH_WRITE_SIZE:
 * the page it programs at once. CH32RV_FLASH_UNIT_SIZE: what the functions
 * below erase, read and write at once - the larger of the two, so a unit is
 * always whole erases and whole pages. */
#if defined(CH32RV_SERIES_CH32V003)
#define CH32RV_FLASH_ERASE_SIZE 64u
#define CH32RV_FLASH_WRITE_SIZE 64u
#elif defined(CH32RV_SERIES_CH32V103) || defined(CH32RV_SERIES_CH32M030)
#define CH32RV_FLASH_ERASE_SIZE 128u
#define CH32RV_FLASH_WRITE_SIZE 128u
#elif defined(CH32RV_SERIES_CH32V407) || defined(CH32RV_SERIES_CH32V467) || defined(CH32RV_SERIES_CH32X315) || \
    defined(CH32RV_SERIES_CH32X305) || defined(CH32RV_SERIES_CH32H416)
#define CH32RV_FLASH_ERASE_SIZE 4096u
#define CH32RV_FLASH_WRITE_SIZE 256u
#elif defined(CH32RV_SERIES_CH32H417) || defined(CH32RV_SERIES_CH32H415)
/* 960K (FLASH_CFGR0.DBMODE set) erases by 8 KiB, 480K by 4 KiB: the unit
 * is 8 KiB in both (two sectors in 480K). */
#define CH32RV_FLASH_ERASE_SIZE 8192u
#define CH32RV_FLASH_WRITE_SIZE 256u
#else
#define CH32RV_FLASH_ERASE_SIZE 256u
#define CH32RV_FLASH_WRITE_SIZE 256u
#endif
#define CH32RV_FLASH_UNIT_SIZE \
    (CH32RV_FLASH_ERASE_SIZE > CH32RV_FLASH_WRITE_SIZE ? CH32RV_FLASH_ERASE_SIZE : CH32RV_FLASH_WRITE_SIZE)

/* One unit in RAM: whole, and word-aligned. */
typedef union {
    uint8_t bytes[CH32RV_FLASH_UNIT_SIZE];
    uint32_t words[CH32RV_FLASH_UNIT_SIZE / sizeof(uint32_t)];
} ch32rv_flash_unit_t;

/* What an erased word reads as. Tell written data by a version or a check
 * value, not by blank bytes: the value differs by series. */
#if defined(CH32RV_SERIES_CH32V203) || defined(CH32RV_SERIES_CH32V208) || defined(CH32RV_SERIES_CH32V303) ||  \
    defined(CH32RV_SERIES_CH32V305) || defined(CH32RV_SERIES_CH32V307) || defined(CH32RV_SERIES_CH32V317) ||  \
    defined(CH32RV_SERIES_CH32V407) || defined(CH32RV_SERIES_CH32V467) || defined(CH32RV_SERIES_CH32X315) ||  \
    defined(CH32RV_SERIES_CH32X305) || CH32RV_FLASH_SELF_WRITE
#define CH32RV_FLASH_ERASED_WORD 0xE339E339u
#else
#define CH32RV_FLASH_ERASED_WORD 0xFFFFFFFFu
#endif

/* Where the code flash is programmed (its link address, 0, aliases it). */
#define CH32RV_FLASH_CODE_START 0x08000000u
#define CH32RV_FLASH_ADDR(p) (CH32RV_FLASH_CODE_START | (uint32_t)(uintptr_t)(p))

/* The BOOT area (where the factory bootloader is), on the series where a
 * program can erase and program it with the code flash's own steps. Size 0
 * where it cannot: V20x, V30x and V4x7 ignore it, X3x5 and H41x do not take
 * it even with FLASH_BOOT_MODEKEYR unlocked, M030 has none; 0 too where it
 * was not tried (X033, M103). On V103 this is
 * the first part, before the option bytes. Overwriting it replaces the
 * factory bootloader: keep a copy (ch32rv read) to write back. */
#if defined(CH32RV_SERIES_CH32V003)
#define CH32RV_FLASH_BOOT_START 0x1FFFF000u
#define CH32RV_FLASH_BOOT_SIZE 1920u
#elif defined(CH32RV_SERIES_CH32V103)
#define CH32RV_FLASH_BOOT_START 0x1FFFF000u
#define CH32RV_FLASH_BOOT_SIZE 2048u
#elif defined(CH32RV_SERIES_CH32V002) || defined(CH32RV_SERIES_CH32V004) || defined(CH32RV_SERIES_CH32V005) || \
    defined(CH32RV_SERIES_CH32V006) || defined(CH32RV_SERIES_CH32V007) || defined(CH32RV_SERIES_CH32M007) ||   \
    defined(CH32RV_SERIES_CH32X035) || defined(CH32RV_SERIES_CH32L103) || defined(CH32RV_SERIES_CH32V205)
#define CH32RV_FLASH_BOOT_START 0x1FFF0000u
#define CH32RV_FLASH_BOOT_SIZE 3328u
#else
#define CH32RV_FLASH_BOOT_START 0u
#define CH32RV_FLASH_BOOT_SIZE 0u
#endif

/* A T kept in the code flash: CH32RV_FLASH_STORE(Settings, settings);
 * declares `settings`, whole units (enough for sizeof(T)) packed against the
 * end of FLASH and kept out of the uploaded image, ordered by name: the last
 * name at the very end, so a store added later under a name before the others
 * leaves them where they are. Nothing is reserved unless the sketch uses it;
 * a second store of the same name, in any file, stops the link. Bring it into
 * RAM with CH32RV_FLASH_READ() and save it with CH32RV_FLASH_WRITE() (below).
 * `settings.value` reads it in place (a write through it faults);
 * `settings.unit` are its units for ch32rv_flash_*_unit(), with
 * CH32RV_FLASH_ADDR(&settings.unit[i]). Whether what it holds is valid (never
 * written, another layout, a write cut off) is for the sketch to tell, by a
 * version or a check value. Values by name rather than one T: the Preferences
 * library, in the same place. */
#define CH32RV_FLASH_UNITS_FOR(bytes) (((bytes) + CH32RV_FLASH_UNIT_SIZE - 1u) / CH32RV_FLASH_UNIT_SIZE)
#define CH32RV_FLASH_STORE_IN_(section_, T, name)                                                       \
    __attribute__((used, section(section_ "." #name), aligned(CH32RV_FLASH_UNIT_SIZE)))                \
    union ch32rv_store_##name {                                                                         \
        ch32rv_flash_unit_t unit[CH32RV_FLASH_UNITS_FOR(sizeof(T))];                                   \
        T value;                                                                                        \
        char ch32rv_kind_[1];                                                                           \
        T *ch32rv_type_;                                                                                \
    } name
#define CH32RV_FLASH_STORE(T, name) CH32RV_FLASH_STORE_IN_(".ch32rv_store", T, name)

/* CH32RV_FLASH_STORE_DUAL(T, name): two copies of a T, written in turn, so
 * a write cut off (power, reset) leaves the one before. Each bank is a
 * generation and a CRC-32 (of the generation and the T) before the T,
 * rounded up to whole units: twice the flash of CH32RV_FLASH_STORE.
 * CH32RV_FLASH_READ() takes the newer of the banks whose CRC matches and
 * returns false when neither does (never written, or both damaged);
 * CH32RV_FLASH_WRITE() writes over the older one. Placed, ordered and
 * checked for a second name like CH32RV_FLASH_STORE. Whether a whole T is
 * the layout the sketch expects (a version in T) is still the sketch's. */
typedef struct {
    uint32_t gen;
    uint32_t crc;
} ch32rv_flash_dual_head_t;
#define CH32RV_FLASH_DUAL_UNITS_(T) CH32RV_FLASH_UNITS_FOR(sizeof(ch32rv_flash_dual_head_t) + sizeof(T))
#define CH32RV_FLASH_STORE_DUAL(T, name)                                                                \
    __attribute__((used, section(".ch32rv_store." #name), aligned(CH32RV_FLASH_UNIT_SIZE)))            \
    union ch32rv_store_##name {                                                                         \
        ch32rv_flash_unit_t unit[2 * CH32RV_FLASH_DUAL_UNITS_(T)];                                     \
        union {                                                                                         \
            ch32rv_flash_unit_t unit[CH32RV_FLASH_DUAL_UNITS_(T)];                                     \
            struct {                                                                                    \
                ch32rv_flash_dual_head_t head;                                                          \
                T value;                                                                                \
            } is;                                                                                       \
        } bank[2];                                                                                      \
        char ch32rv_kind_[2];                                                                           \
        T *ch32rv_type_;                                                                                \
    } name

/* CH32RV_FLASH_FAR_STORE(T, name): the same in the code flash past the
 * zero-wait part, where a part has one
 * that this core knows - CH32RV_FLASH_FAR_SIZE bytes (the build's define, 0
 * elsewhere): on CH32V203, 160K past the 64K of V203C8 / F8 / G8 / K8, 192K
 * past the 32K of V203C6 / F6 / G6 / K6, 352K past the 128K of V203RB; on
 * the Flash / RAM Split parts of V303 / V305 / V307 / V317, 480K less the
 * split's flash (224K with the factory 256K); on those of V407 / V467, 992K
 * less it; on X305 / X315, 288K past the 192K.
 * Reads there are slower (V203C8T6: data about 6x, 9.3 HCLK a
 * word against 1.5; code about 36x, so it holds data only); writes and
 * erases go through the same functions below (a 256-byte unit in about
 * 11 ms). Not part of the uploaded image. More than there is stops the
 * build; ch32rv_flash_far_size() says the same at run time. */
#ifndef CH32RV_FLASH_FAR_SIZE
#define CH32RV_FLASH_FAR_SIZE 0
#endif
#ifdef __cplusplus
#define CH32RV_FLASH_STATIC_ASSERT static_assert
#else
#define CH32RV_FLASH_STATIC_ASSERT _Static_assert
#endif
/* With Remote Update (the Tools menu) the flash past the sketch's part holds the received sketch and the one
 * before. The constants are kept in the sketch's own part, always: an update carries the sketch's part only.
 * The store is kept with CH32RV_FLASH_STORE's where nothing is left past the zero-wait part
 * (CH32RV_FLASH_FAR_SIZE is what is left). */
#if defined(CH32RV_UPDATE_LOADER) && CH32RV_FLASH_FAR_SIZE == 0
#define CH32RV_FLASH_FAR_STORE(T, name) CH32RV_FLASH_STORE(T, name)
#else
#define CH32RV_FLASH_FAR_STORE(T, name)                                                                  \
    CH32RV_FLASH_STATIC_ASSERT(CH32RV_FLASH_UNITS_FOR(sizeof(T)) * CH32RV_FLASH_UNIT_SIZE <=             \
                                   CH32RV_FLASH_FAR_SIZE,                                                \
                               "CH32RV_FLASH_FAR_STORE: more than this part's flash past the zero-wait " \
                               "part (CH32RV_FLASH_FAR_SIZE; 0 where the core knows of none)");          \
    CH32RV_FLASH_STORE_IN_(".ch32rv_far_store", T, name)
#endif

/* Constant data in the same flash, part of the uploaded image: `static const
 * T name CH32RV_FLASH_FAR_CONST = {...};` (tables, fonts, sounds). It reads
 * slower than FLASH, as above, and does not count toward the sketch's size;
 * the far store comes after it. The upload writes it with the rest (an OEP
 * probe needs its firmware 0.0.68 or later). Where the part has none the
 * link fails. */
#ifdef CH32RV_UPDATE_LOADER
#define CH32RV_FLASH_FAR_CONST __attribute__((used))
#else
#define CH32RV_FLASH_FAR_CONST __attribute__((section(".ch32rv_far_const"), used))
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* The code flash this build uses (FLASH in the linker script; on H41x, what
 * FLASH_CFGR0.DBMODE gives), and its erase unit (CH32RV_FLASH_ERASE_SIZE). */
uint32_t ch32rv_flash_size(void);
uint32_t ch32rv_flash_erase_size(void);
/* The code flash past the zero-wait part, from offset ch32rv_flash_size()
 * (CH32RV_FLASH_FAR_STORE); 0 where the core knows of none. */
uint32_t ch32rv_flash_far_size(void);
/* The code flash the chip really has, in bytes: measured once by reading
 * upward from the program's end until the chip shows it has no more (a read
 * fault, the start read again, or the last read echoed), then remembered.
 * Read only; up to a few ms the first time. Neither the menu's part nor the
 * electronic signature: those can be wrong. 0 if no end shows. A sketch that
 * calls it and defines its own HardFault_Handler does not link. */
uint32_t ch32rv_flash_chip_size(void);

/* One unit - the CH32RV_FLASH_UNIT_SIZE bytes at addr, aligned to that
 * size - at a time. All three take the same addresses and refuse the same
 * ones; sketches mostly want CH32RV_FLASH_READ / CH32RV_FLASH_WRITE below.
 *
 * ch32rv_flash_erase_unit(addr): erase it and read it back: true only when
 *   every word reads CH32RV_FLASH_ERASED_WORD.
 * ch32rv_flash_read_unit(addr, &unit): copy it into a ch32rv_flash_unit_t
 *   (the same as reading the memory).
 * ch32rv_flash_write_unit(addr, &unit): erase it, program the whole
 *   ch32rv_flash_unit_t and read it back: true only when the flash holds it.
 * ch32rv_flash_write_unit(addr, data, len): the same with len bytes (at most
 *   a unit, any alignment) at the start of the unit: the pages len reaches
 *   are programmed (the last one padded with 0xFF), the rest is left erased,
 *   and the len bytes are read back. false, touching nothing, when len is
 *   more than a unit.
 * Both writes always erase first, so it does not matter what the unit held. */
bool ch32rv_flash_erase_unit(uint32_t addr);
bool ch32rv_flash_read_unit(uint32_t addr, ch32rv_flash_unit_t *unit);
bool ch32rv_flash_write_unit_len(uint32_t addr, const void *data, uint32_t len);
static inline bool ch32rv_flash_write_unit_whole(uint32_t addr, const ch32rv_flash_unit_t *unit)
{
    return ch32rv_flash_write_unit_len(addr, unit, CH32RV_FLASH_UNIT_SIZE);
}
#define CH32RV_FLASH_PICK3_(a, b, c, name, ...) name
#define ch32rv_flash_write_unit(...) \
    CH32RV_FLASH_PICK3_(__VA_ARGS__, ch32rv_flash_write_unit_len, ch32rv_flash_write_unit_whole, ~)(__VA_ARGS__)

/* A store and a T in RAM. CH32RV_FLASH_READ(name, &t) copies the store
 * into t: true, except for a CH32RV_FLASH_STORE_DUAL with neither bank whole
 * (t then left as it was). CH32RV_FLASH_WRITE(name, &t) writes t a unit at a
 * time with ch32rv_flash_write_unit() and returns whether every unit read
 * back; in a CH32RV_FLASH_STORE a cut-off write leaves the units before the
 * failing one new and the rest old or erased, in a CH32RV_FLASH_STORE_DUAL
 * the other bank. t must be a T: another type stops the build. */
void ch32rv_flash_store_read(const volatile void *store, void *data, uint32_t len);
bool ch32rv_flash_store_write(const volatile void *store, const void *data, uint32_t len);
bool ch32rv_flash_dual_read(const volatile void *store, void *data, uint32_t len);
bool ch32rv_flash_dual_write(const volatile void *store, const void *data, uint32_t len);
#ifdef __cplusplus
#define CH32RV_FLASH_SAME_TYPE_(name, ptr)                                                              \
    static_assert(__is_same(__typeof__(*(name).ch32rv_type_), __remove_cv(__typeof__(*(ptr)))),       \
                  "the variable's type is not the store's")
#else
#define CH32RV_FLASH_SAME_TYPE_(name, ptr)                                                              \
    _Static_assert(__builtin_types_compatible_p(__typeof__(*(name).ch32rv_type_), __typeof__(*(ptr))), \
                   "the variable's type is not the store's")
#endif
#define CH32RV_FLASH_LEN_(name) ((uint32_t)sizeof(*(name).ch32rv_type_))
#define CH32RV_FLASH_IS_DUAL_(name) (sizeof((name).ch32rv_kind_) == 2u)
#define CH32RV_FLASH_READ(name, ptr)                                                                   \
    ({                                                                                                  \
        CH32RV_FLASH_SAME_TYPE_(name, ptr);                                                             \
        CH32RV_FLASH_IS_DUAL_(name) ? ch32rv_flash_dual_read(&(name), (ptr), CH32RV_FLASH_LEN_(name))  \
                                    : (ch32rv_flash_store_read(&(name), (ptr), CH32RV_FLASH_LEN_(name)), true); \
    })
#define CH32RV_FLASH_WRITE(name, ptr)                                                                  \
    ({                                                                                                  \
        CH32RV_FLASH_SAME_TYPE_(name, ptr);                                                             \
        CH32RV_FLASH_IS_DUAL_(name) ? ch32rv_flash_dual_write(&(name), (ptr), CH32RV_FLASH_LEN_(name)) \
                                    : ch32rv_flash_store_write(&(name), (ptr), CH32RV_FLASH_LEN_(name)); \
    })
/* Replacing the program (Update, the USB firmware classes): a new image is
 * staged in the flash after this one, checked, then copied over offset 0 and
 * the chip reset. The staging area runs from the first unit after the
 * image to the CH32RV_FLASH_STORE areas, so they survive an update; an image
 * as long as the area fits, since the copy runs forward and the bytes it
 * overwrites in the area have been copied already.
 *
 * ch32rv_flash_install() copies `length` bytes from `from` (an offset in the
 * staging area) to the image's start (where it was linked: 0, or on H41x the
 * App Start menu's, behind a bootloader left as it is) with interrupts off, from RAM (CH32RV_RAMFUNC:
 * the RAM it takes is linked only with it), feeding the independent watchdog
 * as it goes, retrying a unit that does not read back, and resets. It does
 * not return. Losing power during the copy leaves a part-written program:
 * the factory bootloader (BOOT0 / BOOT_MODE) and the debug interface are
 * outside the code flash and still reach the chip. */
uint32_t ch32rv_flash_staging_offset(void);
uint32_t ch32rv_flash_staging_size(void);
__attribute__((noreturn)) void ch32rv_flash_install(uint32_t from, uint32_t length);

/* Whether `head` (the image's first 4 bytes, little-endian) starts like an
 * image this core links: its reset entry, a jump (32- or 16-bit) to inside
 * the `length` bytes, or the CSR access that starts H41x's V5F image. A cheap
 * refusal of what is not a program at all - a text file, an ELF, a UF2 or
 * hex file sent as raw bytes; it does not tell one series' image from
 * another's. */
bool ch32rv_flash_image_plausible(uint32_t head, uint32_t length);

#ifdef __cplusplus
}
#endif

/* The UF2 family ID of this series (github.com/microsoft/uf2,
 * utils/uf2families.json): the registered ones where WCH has one -
 * CH32V2xx / CH32V3xx 0x699B62EC, CH32V407 / V467 0x7B8C32A7 - and, for the
 * series the registry does not list, IDs this core chose (docs/guide/usb.ja.md,
 * "UF2"). One registered ID covers V203 to V317: it keeps a V4x7 or X035
 * image out, not a V203 image off a V307. */
#if defined(CH32RV_SERIES_CH32V203) || defined(CH32RV_SERIES_CH32V208) || defined(CH32RV_SERIES_CH32V205) || \
    defined(CH32RV_SERIES_CH32V303) || defined(CH32RV_SERIES_CH32V305) || defined(CH32RV_SERIES_CH32V307) || \
    defined(CH32RV_SERIES_CH32V317)
#define CH32RV_UF2_FAMILY_ID 0x699B62ECu
#elif defined(CH32RV_SERIES_CH32V407) || defined(CH32RV_SERIES_CH32V467)
#define CH32RV_UF2_FAMILY_ID 0x7B8C32A7u
#elif defined(CH32RV_SERIES_CH32V103)
#define CH32RV_UF2_FAMILY_ID 0x5C1A4E6Bu
#elif defined(CH32RV_SERIES_CH32L103) || defined(CH32RV_SERIES_CH32M103)
#define CH32RV_UF2_FAMILY_ID 0x2E97D0C3u
#elif defined(CH32RV_SERIES_CH32X035) || defined(CH32RV_SERIES_CH32X033)
#define CH32RV_UF2_FAMILY_ID 0x8F3B26A1u
#elif defined(CH32RV_SERIES_CH32X305) || defined(CH32RV_SERIES_CH32X315)
#define CH32RV_UF2_FAMILY_ID 0x46D8E15Fu
#elif defined(CH32RV_SERIES_CH32M030)
#define CH32RV_UF2_FAMILY_ID 0xB2709C34u
#elif defined(CH32RV_SERIES_CH32H415) || defined(CH32RV_SERIES_CH32H416) || defined(CH32RV_SERIES_CH32H417)
#define CH32RV_UF2_FAMILY_ID 0xD5E3A87Au
#elif defined(CH32RV_SERIES_CH32V003) || defined(CH32RV_SERIES_CH32V002) || defined(CH32RV_SERIES_CH32V004) || \
    defined(CH32RV_SERIES_CH32V005) || defined(CH32RV_SERIES_CH32V006) || defined(CH32RV_SERIES_CH32V007) || \
    defined(CH32RV_SERIES_CH32M007)
#define CH32RV_UF2_FAMILY_ID 0x1F64C9E2u
#endif
