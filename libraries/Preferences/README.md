# Preferences

[日本語](README.ja.md)

Keeps named values in the internal flash across resets and power cuts. The API is arduino-esp32's Preferences.

```cpp
#include <Preferences.h>

Preferences preferences;

void setup() {
  preferences.begin("app");                           // a namespace
  uint32_t starts = preferences.getUInt("starts", 0); // 0 when nothing is stored yet
  preferences.putUInt("starts", starts + 1);          // stored when it returns
  preferences.end();
}

void loop() {}
```

**For data that must last, an SD card or an I2C EEPROM is still the recommended place.** The internal flash wears out, and on some series the CPU stops while it is written. [Saving to flash](../../docs/guide/flash-store.md) has the limits and the values of each series.

## API

| Call | Meaning |
|---|---|
| `begin(name, readOnly = false)` | Opens a namespace. `false`: the name is empty or over 15 characters, the object is open already, or it is read only and the namespace has no value |
| `end()` | Closes it |
| `putInt(key, value)` and the like | Stores a value before it returns, and returns its size in bytes. 0: not stored |
| `getInt(key, default)` and the like | The stored value. The default when there is none, or it was stored with another type's function |
| `isKey(key)`, `getType(key)` | Whether the key has a value; which type (`PT_INVALID` when there is none) |
| `remove(key)`, `clear()` | Removes one value; all values of this namespace |
| `getBytesLength(key)`, `freeEntries()` | The length of a `putBytes()` value; the room left, in entries of 32 bytes |

- The types: `Char`, `UChar`, `Short`, `UShort`, `Int`, `UInt`, `Long`, `ULong`, `Long64`, `ULong64`, `Float`, `Double`, `Bool`, `String` and `Bytes`.
- `getString(key, buffer, size)` and `getBytes(key, buffer, size)` copy into your buffer, and return 0 when the value does not fit. `getString(key, default)` returns a `String`.
- A key is 1 to 15 characters. The same key in another namespace is another value.
- `putString()` of an empty string stores it and returns 0, as on ESP32. `isKey()` tells whether it is there.

## The flash it takes

All `Preferences` objects share one area. Nothing is reserved unless the sketch uses the library.

| Series | Default area | Room for values |
|---|---|---|
| V003 | 512 bytes | 244 bytes |
| V103, M030 | 2 KB | 1012 bytes |
| V00x, M007, X033 / X035, L103 / M103, V203, V205, V208, V30x, V317 | 4 KB | 2036 bytes |
| V407 / V467, X305 / X315, H416 | 8 KB | 4084 bytes |
| H415 / H417 | 16 KB | 8180 bytes |

- A value takes its own size, plus 4 bytes, plus the length of the key and of the namespace.
- For another size, write `PREFERENCES_AREA(bytes);` once in the sketch, outside every function. It is rounded up to an even number of units (`CH32RV_FLASH_UNIT_SIZE`), and at most 128 KB. Half of it, less 12 bytes, is for the values.
- **Choose the size before you ship.** Making the area larger later keeps the values; at least double it, or a put can fail for lack of room until something is removed. Making it smaller does not keep them.

### Where it is, beside other areas

The area lies at the end of the flash with the sketch's `CH32RV_FLASH_STORE` areas. Those are placed in the order of their names, the last name at the very end. An area moves when one with a **later** name is added, removed or changes size, and what it held is then not found.

| You write | Where the values are |
|---|---|
| Nothing, or `PREFERENCES_AREA(4096);` | At the very end, after every other area. Adding a `CH32RV_FLASH_STORE` later does not move them |
| `PREFERENCES_AREA(4096, a_prefs);` | Where the name `a_prefs` sorts. Before the names of areas the sketch has already, it leaves those where they are |

- To add Preferences to a sketch that keeps data in `CH32RV_FLASH_STORE` areas already, use the second form with a name that sorts before all of theirs.
- The order is by ASCII code: digits, then capitals, then `_`, then small letters.

## How it keeps the values

- A put that changes a value writes the whole set of values again, into units after the ones in use. The set has a CRC-32, and the one before is not touched. When the power goes during a put, the next start finds the values as they were before it.
- A put of the value that is there already writes nothing.
- The units take turns, so the erases spread over the area. A set that fits one unit erases each unit once in as many puts as the area has units: with V003's 8 units and 10K erases, about 80,000 puts. A larger area lasts longer.
- A put takes the time to erase and write the units of the whole set, so it takes longer the more is stored. With a few numbers stored it is 2 ms on V407, 4 ms on X315 and H417, 6 ms on V006 and X035, 7 ms on V103, 9 ms on L103 and V205, 11 ms on V203, 13 ms on V003 and 19 ms on V307. On V003, V00x, M030, V103, L103, X035 and V205 the CPU and interrupts stop meanwhile.
- The values stay when a sketch is uploaded again while Tools → Erase All Flash Before Sketch Upload is Disabled (the default). They are kept over an update through `Update`, too.

## What differs from ESP32

- `begin()` has no partition argument, and there is no NVS API (`nvs_*`) below it.
- The values are not encrypted: whoever can read the flash can read a password stored here.
- Not for interrupt handlers. On H41x, use it from one core only.

## Cost

A sketch that reads and stores one number with it takes about 1.7 KB more flash (2.3 KB on H417) and 28 bytes more RAM than the same sketch without. A put takes one page (64 to 256 bytes) on the stack.

## Status

Builds on every series. Case `preferences` of the hardware tests checks the types, random puts, the area's place and a reset on the chip; tests/unit/test_preferences.py cuts the power at every step of a write, on the host.

## Examples

- [BootCounter](examples/BootCounter/README.md): counts the starts. The smallest use.
- [SavedSettings](examples/SavedSettings/README.md): settings changed over the serial terminal, with the size of the area chosen.
