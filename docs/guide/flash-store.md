# Saving to flash

[日本語](flash-store.ja.md)

How a sketch can write data to the internal code flash and keep it.

## Consider external storage first

**For data you want to keep for a long time, external storage is recommended.**

- SD card (SPI, SDIO): data can be kept as FAT files through the [SD library](../../libraries/SD/README.md).
  Why FatFs was chosen is in [File systems](../dev/filesystem.md).
- I2C EEPROM: a part that can be rewritten byte by byte and lasts long (the example is [I2CEeprom](../../libraries/Wire/examples/I2CEeprom/README.md)).

You can also write to the internal flash, but it has the following constraints, so it is treated as **an option for
advanced users**.

| Constraint | Details |
|---|---|
| Endurance | The number of erases is limited. Some series allow 10,000 (table below). Writing every 60 seconds wears out a 10,000-cycle series in about 7 days. |
| Re-uploading | With Tools → Erase All Flash Before Sketch Upload at its default (Disabled), the saved contents survive re-uploading a sketch with a WCH-Link or OEP. ch32rv saves the storage area and writes it back (the extra time is about 0.8 s for 16 KB on V003 and about 1 s for 96 KB on V307). Choosing Enabled erases the whole chip. Because the contents survive, a different sketch with a different storage layout reads the old data. |
| Erase unit | Erasing is done in whole fixed units (64 B–8 KB). You cannot rewrite one byte at a time. |
| Write unit | A unit is always erased before writing. The erased value differs by series (0xFF or 0xE339). |
| While writing | On V003, V00x, M030, V103, L103, X035 and V205, the CPU and interrupts stop for a few ms. UART reception drops data. `millis()` and `micros()` include the stopped time. |
| Power loss | If power is cut while writing, that unit's contents are corrupted. To keep the previous value, write alternately to two places (`CH32RV_FLASH_STORE_DUAL`). |

## What to use

| What you want | What to use |
|---|---|
| Keep settings by name (keeping the previous values even on power loss; the API of ESP32's `Preferences`) | [The Preferences library](../../libraries/Preferences/README.md) |
| Keep a few settings (falling back to defaults on power loss is fine) | Example [FlashSettings](../../libraries/CH32RV/examples/06.System/FlashSettings/README.md) |
| Keep a few settings (keeping the previous values even on power loss) | Example [FlashSettingsTwoBanks](../../libraries/CH32RV/examples/06.System/FlashSettingsTwoBanks/README.md) |
| Keep one struct | `CH32RV_FLASH_STORE` with `CH32RV_FLASH_READ` / `CH32RV_FLASH_WRITE`, below |
| Keep one struct (keeping the previous value even on power loss) | `CH32RV_FLASH_STORE_DUAL` with the same `CH32RV_FLASH_READ` / `CH32RV_FLASH_WRITE`, below |
| Handle units yourself (bootloaders and the like) | Use the unit functions below directly |

There is no `EEPROM.h`. Arduino's EEPROM API assumes bytes can be rewritten one at a time, but flash is erased by unit, so
using it the same way spends a lot of endurance and time.

## API

Use it with `#include <ch32rv_flash.h>`. The names are the same on every series. **None of it costs any size if you do not
use it.**

### Saving a struct

```cpp
struct Settings {
  uint16_t version;
  uint16_t interval;
  float gain;
};
CH32RV_FLASH_STORE(Settings, settings);   // type and name; takes enough units at the end of flash to hold Settings

Settings s;
CH32RV_FLASH_READ(settings, &s);          // copy from flash to RAM (always true in this form)
if (s.version != 1) s = {1, 500, 1.0f};   // the sketch decides what to do when nothing is saved or the layout differs
s.interval = 1000;
CH32RV_FLASH_WRITE(settings, &s);         // writes and reads back; false if it does not match
```

- **Reservation:** `CH32RV_FLASH_STORE(T, name)` takes enough units (a multiple of `CH32RV_FLASH_UNIT_SIZE`) at the end of
  flash to hold `T`. It is not part of the image that gets written. If it overlaps code, linking stops. If `T` grows, the
  number of units taken grows with it.
- **Order:** with two or more, they are placed in name order (ASCII order), the last name at the very end of flash. The
  order of declaration or of files does not matter. Placing the same name in two places (even in different files) stops
  linking.
  - The Preferences area comes after every name unless you say otherwise. Given a name, it takes its place in this order
    ([Where it is, beside other areas](../../libraries/Preferences/README.md#where-it-is-beside-other-areas)).
- **Reading:** `CH32RV_FLASH_READ(name, &t)` copies into a `T` in RAM. With `CH32RV_FLASH_STORE` it always returns true. You
  can also read directly with `name.value` (for advanced users; it cannot be written, and writing raises an exception).
- **Writing:** `CH32RV_FLASH_WRITE(name, &t)` splits `T` into units and writes them with
  `ch32rv_flash_write_unit(addr, data, len)` below. It does not use a shared one-unit RAM buffer. It returns true if every unit reads back matching. If it
  fails part way, the units before are new and those after are old or still erased.
- **Type:** if the type of `&t` is not `T`, the build stops (in both C and C++).
- **Whether the contents are valid:** telling apart never written, layout changed and cut off while writing is the
  sketch's job. Put a version value or a CRC in `T`. The erased value differs by series, so do not decide by whether it is
  blank.
- **When the location moves:** the end is set by the flash size of the selected part (Part Number).
  - Changing the part menu moves the location, and previously saved contents can no longer be found. For example, V006's
    `ANY` is treated as 16 KB, which is not the end of the real part's 62 KB.
  - The location also moves when the size of `T` changes across a unit boundary, or when an area whose name sorts after
    its own is added, removed or changes size. Contents are not kept across a move; tell them apart as in "Whether the contents are valid" above.
  - A change to an area whose name sorts before its own does not move it. When you add an area later, a name that sorts
    before the existing ones leaves their contents where they are.

### Writing alternately to two places

```cpp
CH32RV_FLASH_STORE_DUAL(Settings, settings);   // two sets; each set is units holding "8 B of generation and CRC + Settings"

Settings s;
if (!CH32RV_FLASH_READ(settings, &s)          // false: neither set exists or both are corrupted
    || s.version != 1) s = {1, 500, 1.0f};
CH32RV_FLASH_WRITE(settings, &s);             // writes to the older set; the newer one stays until the write finishes
```

- **Reservation:** `CH32RV_FLASH_STORE_DUAL(T, name)` takes two sets, each with a generation (4 B) and a CRC-32 (4 B,
  computed over the generation and `T`) in front of `T`. Each set is rounded up to units, so it uses twice the flash of
  `CH32RV_FLASH_STORE`. Placement, order and same-name handling are the same as `CH32RV_FLASH_STORE`.
- **Reading:** `CH32RV_FLASH_READ` copies the newer generation among the sets whose CRC matches and returns true. If
  neither matches (never written, or both corrupted), it returns false and leaves `t` unchanged. It picks the newer one
  even when the generation wraps around (0 follows 0xFFFFFFFF).
- **Writing:** `CH32RV_FLASH_WRITE` writes to the older set (the first set if neither matches) with the next generation and
  reads it back. If the write is cut off part way, that set's CRC does not match and the next `CH32RV_FLASH_READ` uses the
  other one.
- **RAM:** writing uses one page (64–256 B) of stack. No one-unit RAM buffer is needed.
- **Whether the contents are valid:** this form tells whether a write was cut off. Whether the layout of `T` matches the
  current sketch (the version) is still for the sketch to check.
- **Endurance:** the two sets are erased alternately, so each set gets half the erases.

### Unit functions

```c
CH32RV_FLASH_UNIT_SIZE      // the size the functions erase / read / write at once (the larger of the next two)
CH32RV_FLASH_ERASE_SIZE     // the size the chip erases at once
CH32RV_FLASH_WRITE_SIZE     // the size the chip writes at once (a page)
CH32RV_FLASH_ERASED_WORD    // the value of one word after erasing
CH32RV_FLASH_CODE_START     // the address of code flash (0x08000000)
CH32RV_FLASH_BOOT_START     // the address of the BOOT area (0 on series where it cannot be written)
CH32RV_FLASH_BOOT_SIZE      // the size of the BOOT area (0 on series where it cannot be written)
CH32RV_FLASH_ADDR(p)        // turns a pointer into a reserved area into the address to pass to the functions
ch32rv_flash_unit_t         // one unit in RAM (bytes[] and words[]; word-aligned)

bool ch32rv_flash_erase_unit(uint32_t addr);                               // erases one unit and reads back that it is erased
bool ch32rv_flash_read_unit(uint32_t addr, ch32rv_flash_unit_t *unit);     // copies one unit into unit
bool ch32rv_flash_write_unit(uint32_t addr, const ch32rv_flash_unit_t *unit); // erases one unit, writes all of it, reads back
bool ch32rv_flash_write_unit(uint32_t addr, const void *data, uint32_t len);  // erases one unit, writes len bytes, reads back
uint32_t ch32rv_flash_size(void);
uint32_t ch32rv_flash_erase_size(void);    // CH32RV_FLASH_ERASE_SIZE
uint32_t ch32rv_flash_far_size(void);      // the size outside the zero-wait area (0 on series without it)
```

- **Addresses:** the functions take real flash addresses (from 0x08000000). A pointer into a reserved area is a link
  address (from 0), so convert it with `CH32RV_FLASH_ADDR(&settings)` or `CH32RV_FLASH_ADDR(&settings.unit[1])` before
  passing it.
- **One unit:** every function handles one unit (`CH32RV_FLASH_UNIT_SIZE`). A unit is the larger of the size the chip
  erases at once and the size it writes at once (currently the erase size on every series). Inside the functions, it is
  erased one erase size at a time and written one write size at a time. To handle several units, loop in the caller.
- `ch32rv_flash_erase_unit(a)` erases one unit and reads back that every word is `CH32RV_FLASH_ERASED_WORD`.
- `ch32rv_flash_read_unit(a, &unit)` copies one unit into `unit`. It is the same as reading directly.
- `ch32rv_flash_write_unit(a, &unit)` erases one unit, writes all of `unit`, then reads back and compares.
- `ch32rv_flash_write_unit(a, data, len)` erases one unit, writes `len` bytes of `data` (up to one unit; any alignment) from
  the start of the unit, then reads back and compares. Only the pages `len` reaches are written (the rest of the last page
  is 0xFF), and the pages after stay erased. If `len` is larger than one unit, it does nothing and returns false.
- Both forms always erase before writing, so what was there before does not matter. There is no appending without erasing,
  and no writing in units smaller than a page (such as 2 B). Writing the same place without erasing gives an AND with the
  previous value on 0xFF series, and garbles the surrounding words on 0xE339 series and M030. V00x, M030, X03x, L103 and
  V205 have no 2 B write procedure, and on X035 writing 2 B at a time in succession garbles the neighbouring word.
- **What is refused:** for the following addresses, the functions do nothing and return false. All three accept and refuse
  the same addresses.
  - Not aligned to one unit (`CH32RV_FLASH_UNIT_SIZE`)
  - Outside code flash and the BOOT area (link addresses not passed through `CH32RV_FLASH_ADDR` fall here too)
  - Inside the running program itself
- **Other cases that return false:** a write-protection error, and a timeout. The contents are then undefined.
- **H415, H416, H417:** the program runs from RAM, so it can rewrite its own image too (DFU uses this).
- **RAM:** `ch32rv_flash_unit_t` is one unit in size. On 4 KB and 8 KB series it is large, so put it in `static` rather than
  on the stack. The form with `len` needs no one-unit RAM buffer.

### BOOT area

The area that holds the factory bootloader. On V003, V002 / V004–V007 / M007, X035, L103, V103 and V205, it can be erased
and written with the same functions as code flash. On the other series (V20x, V30x, V4x7, X3x5, H41x, M030),
`CH32RV_FLASH_BOOT_SIZE` is 0 and the functions refuse.

| Series | `CH32RV_FLASH_BOOT_START` | `CH32RV_FLASH_BOOT_SIZE` |
|---|---|---|
| V003 | 0x1FFFF000 | 1920 B |
| V103 | 0x1FFFF000 | 2048 B |
| V002, V004–V007, M007, X035, L103, V205 | 0x1FFF0000 | 3328 B |

- Rewriting it replaces the factory bootloader. Take a copy with `ch32rv read` first.
- X033 and M103 are set to 0.

### Values per series

| Series | Erase unit | Write unit | Erased value | CPU stops while writing | Endurance (25 °C, minimum) |
|---|---|---|---|---|---|
| V003 | 64 B | 64 B | 0xFFFFFFFF | Stops | 10,000 |
| V002, V004–V007, M007 | 256 B | 256 B | 0xFFFFFFFF | Stops (V006) | 100,000–300,000 |
| M030 | 128 B | 128 B | 0xFFFFFFFF | Stops | 10,000 |
| V103 | 128 B | 128 B | 0xFFFFFFFF | Stops | 10,000 |
| L103, M103 | 256 B | 256 B | 0xFFFFFFFF | Stops | 300,000 |
| X033, X035 | 256 B | 256 B | 0xFFFFFFFF | Stops | 300,000 |
| V205 | 256 B | 256 B | 0xFFFFFFFF | Stops | 300,000 |
| V203, V208 | 256 B | 256 B | 0xE339E339 | Does not stop (V203) | 10,000 |
| V303, V305, V307, V317 | 256 B | 256 B | 0xE339E339 | Does not stop | 10,000 |
| V407, V467 | 4 KB | 256 B | 0xE339E339 | Does not stop (V407) | 50,000 |
| X305, X315 | 4 KB | 256 B | 0xE339E339 | Does not stop (X315) | 50,000 |
| H416 | 4 KB | 256 B | 0xE339E339 | Does not stop (runs from RAM) | 50,000 |
| H415, H417 | 8 KB | 256 B | 0xE339E339 | Does not stop (runs from RAM) | 50,000 |

- Time for one `ch32rv_flash_write_unit` (default clock, including the read-back): V003 6.1 ms, V006 4.9 ms, X035 5.0 ms,
  V103 6.0 ms, L103 8.7 ms, V205 8.6 ms, M030 9.7 ms, V203 10.6 ms, V307 18.6 ms, V407 14.5 ms, X315 21.1 ms, H417 26.2 ms.
- The erased value differs by series, so tell whether something was saved by a version value or a CRC, not by whether it is
  blank.
- The 8 KB of H415 and H417 is the value in 960K mode (`FLASH_CFGR0.DBMODE`).
- On 4 KB and 8 KB series, even a little data reserves one unit (4 KB, 8 KB). RAM is only the data being written with
  `CH32RV_FLASH_WRITE` and the form with `len`; using `ch32rv_flash_unit_t` needs one unit of RAM.

## Choosing and cost

The difference from a sketch that does nothing (bytes, with LTO (the default), range over 12 series). The functions use no
RAM (except one page of stack when the form with `len` pads the last page). The data you pass is in the caller's RAM.

| Use | Cost |
|---|---|
| `CH32RV_FLASH_READ` only | +32–52 |
| `CH32RV_FLASH_READ` and `CH32RV_FLASH_WRITE` (12 B struct) | +468–552 |
| The same, `CH32RV_FLASH_STORE_DUAL` | +716–816 |
| The same, a struct of 1.5 units | +552–788 |
| `erase_unit` only | +188–252 |
| `read_unit` only | +88–108 |
| `write_unit(addr, &unit)` called in one place | +348–444 |
| The same, with the address decided at run time | +356–452 |
| Looping over several units (address and length decided at run time) | +408–508 |
| `erase_unit` and `write_unit` | +484–584 |
| `write_unit(addr, data, len)` (`len` and address alignment decided at run time) | +556–668 |

- The upper end is V103 and M030. Series that can write the BOOT area (V003, V00x, X035, L103, V103, V205) are about
  30–40 B larger for that check.
- Reading and writing one number with the Preferences library costs +1648–1696 (V003, X035 and V307; H417 +2320), and
  28 bytes of RAM.
- **Without LTO** (chosen in the Optimize menu), it is larger.
- No code to stop interrupts while writing is needed. Stopping them did not change whether the write was correct.

## Flash outside the zero-wait area (CH32V203, CH32V30x, CH32V407 / V467, CH32X305 / X315)

The flash of CH32V203, CH32V30x, CH32V407 / V467 and CH32X305 / X315 continues past the capacity in the part table (the zero-wait part)
(note 1 of the datasheet table: 480K − zero-wait on V203RB, 224K − zero-wait on the other V203; 480K in total on V30x
parts with Flash / RAM Split; 992K in total on V407 / V467 but KEU6, the datasheet's 1.4.2; 480K in total on X305 / X315). The core links and writes only the zero-wait part, so the rest can be used as a storage area with
`CH32RV_FLASH_FAR_STORE`.

| Part | Zero-wait (the linked part) | Beyond it (`CH32RV_FLASH_FAR_SIZE`) |
|---|---|---|
| V203C6 / F6 / G6 / K6 (and `ANY`) | 32 KB | 192 KB |
| V203C8 / F8 / G8 / K8 | 64 KB | 160 KB |
| V203RB (Flash / RAM Split menu) | The chosen flash (default 128 KB) | 480 KB minus that (default 352 KB) |
| V303 / V305 / V307 / V317 RC, VC, WC, SC (Flash / RAM Split menu) | The chosen flash (default 256 KB) | 480 KB minus that (default 224 KB) |
| V407 / V467 RE, VE, WE (Flash / RAM Split menu) | The chosen flash (default 512 KB) | 992 KB minus that (default 480 KB) |
| X305 / X315 (every part) | 192 KB | 288 KB |

```cpp
#include <ch32rv_flash.h>
struct Log { uint8_t bytes[64 * 1024]; };
CH32RV_FLASH_FAR_STORE(Log, history);   // 64 KB at the start of the area outside zero-wait
const uint32_t a = CH32RV_FLASH_ADDR(&history) + off;   // used the same way as CH32RV_FLASH_STORE
ch32rv_flash_write_unit(a, &unit);
```

- **Functions:** the functions above and `CH32RV_FLASH_READ` / `CH32RV_FLASH_WRITE` work as they are (the address range
  extends to the end of the area outside zero-wait). With two or more, they are placed in name order.
- **Size check:** taking more than the part has stops the build (`static_assert`). On series without the area it is 0, so
  any size stops.
- **Read speed:** slower than the zero-wait part. Measured on V203C8T6, data takes 9.3 clocks per word (1.5 in zero-wait,
  about 6 times), and code placed there runs about 36 times slower. Lowering the clock did not change the number of clocks
  (144, 96, 48, 8 MHz). It suits data (logs, tables, fonts and so on), not code.
- **Write speed:** erasing and writing one 256-byte unit takes about 11 ms (V203C8T6) and about 19 ms (V203RBT6, V307VCT6).
- **End:** on V307VCT6, a sketch could erase and write up to 0x08077FFF, and a write to 0x08078000 raised an exception
  (access fault). Reads beyond that look like erased values, but it is not flash.
- **Re-uploading:** it is not erased by re-uploading a sketch, because WCH-Link and OEP uploads touch only the zero-wait
  part. Erase All (erasing the whole chip) erases it.
- **Initial contents:** `CH32RV_FLASH_FAR_STORE` is not part of the written image, so the sketch writes its contents after
  it starts running.
- **Placing constants:** writing `static const T table CH32RV_FLASH_FAR_CONST = {...};` places constants (tables, fonts,
  sounds and so on) outside zero-wait, as part of the written image. They do not count toward the sketch size (the use of
  the zero-wait part). Reading them is slow as above, and `CH32RV_FLASH_FAR_STORE` is placed after them. They are written
  together with the rest (an OEP probe needs firmware 0.0.68 or later). On series without the area, linking stops.
- **Other series:** 0 on V208 (its whole flash is in no datasheet note), V205, V407 KEU6, and V30x parts without Split (such as V303CB).
