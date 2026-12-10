# FlashSettings

[日本語](README.ja.md)

Keep a few settings in the internal flash and read them back after a reset. The smallest form: one erase unit, rewritten in place. No extra component is needed.

**An example for advanced use.** For data that must last, an SD card or an I2C EEPROM is the recommended place. The limits of the internal flash are listed in [storing in flash](../../../../../docs/flash-store.ja.md) (Japanese).

## Operation and API

Send a number from the terminal: the sketch sets `interval` to it and saves. Reset the board and it prints `loaded interval …` with the value read back. With nothing saved, or saved in another layout, it prints `defaults` and uses the defaults.

- `CH32RV_FLASH_STORE(store, CH32RV_FLASH_UNIT_SIZE)` reserves one unit at the end of the flash. Nothing is reserved unless the sketch uses it.
- Read `store` as ordinary memory.
- Write with `ch32rv_flash_write_unit()`: it erases the unit, writes the whole unit from RAM and reads it back. It takes the flash's own address, `CH32RV_FLASH_ADDR(store)`.
- The unit starts with a version (`kVersion`) and the size, checked when reading. Change `kVersion` when `Settings` changes. An erased word reads differently by series (0xFF or 0xE339), so blank bytes are not used to tell a saved unit.
- Nothing is written when the contents did not change.

A power cut while saving loses the settings (the next start uses the defaults). To keep the previous settings, use [FlashSettingsTwoBanks](../FlashSettingsTwoBanks/README.md).

## Cost

The load and save part called from `setup()` alone adds about 260 B on V003 and 400 B on X035. RAM grows by one erase unit, the copy the sketch builds before writing (64 B on V003, 256 B on X035, 4 KB or 8 KB on V407, X315 and H41x). Per-series values are in [storing in flash](../../../../../docs/flash-store.ja.md) (Japanese).

## Before running

Select your board and exact Part Number. UART logging uses hardware `Serial` at 115200 baud, 8N1: connect adapter RX to board TX, adapter TX to board RX, and common GND.

Uploading again keeps what was saved (Tools > Erase All Flash Before Sketch Upload on its default, Disabled); Enabled erases it. The generated `sketch.yaml` supplies build profiles. See [build rules](../../../../../docs/examples-build-rules.ja.md) (Japanese) and [upload routes](../../../../../docs/upload-routes.ja.md) (Japanese).
