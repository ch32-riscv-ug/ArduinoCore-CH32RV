# FlashSettings

[日本語](README.ja.md)

Keep a few settings in the internal flash and read them back after a reset. The smallest form: one erase unit, rewritten in place. No extra component is needed.

**An example for advanced use.** For data that must last, an SD card or an I2C EEPROM is the recommended place. The limits of the internal flash are listed in [storing in flash](../../../../../docs/flash-store.ja.md) (Japanese).

## Operation and API

Send a number from the terminal: the sketch sets `interval` to it and saves. Reset the board and it prints `loaded interval …` with the value read back. With nothing saved, or saved in another layout, it prints `defaults` and uses the defaults.

- `CH32RV_FLASH_STORE(Saved, store)` reserves, at the end of the flash, the units a `Saved` takes (one here). Nothing is reserved unless the sketch uses it.
- `CH32RV_FLASH_READ(store, &d)` copies it into a `Saved` in RAM.
- `CH32RV_FLASH_WRITE(store, &d)` erases the unit, writes `d` and reads it back.
- `Saved` starts with a version (`kVersion`) and the size, checked when reading. Change `kVersion` when `Settings` changes. An erased word reads differently by series (0xFF or 0xE339), so blank bytes are not used to tell a saved unit.
- Nothing is written when the contents did not change.

A power cut while saving loses the settings (the next start uses the defaults). To keep the previous settings, use [FlashSettingsTwoBanks](../FlashSettingsTwoBanks/README.md).

## Cost

The load and save part called from `setup()` alone adds about 340 B on V003 and 500 B on X035. RAM grows only by the `Saved` copies on the stack (8 B each), on every series. Per-series values are in [storing in flash](../../../../../docs/flash-store.ja.md) (Japanese).

## Before running

Select your board and exact Part Number. UART logging uses hardware `Serial` at 115200 baud, 8N1: connect adapter RX to board TX, adapter TX to board RX, and common GND.

Uploading again keeps what was saved (Tools > Erase All Flash Before Sketch Upload on its default, Disabled); Enabled erases it. The generated `sketch.yaml` supplies build profiles. See [build rules](../../../../../docs/examples-build-rules.ja.md) (Japanese) and [upload routes](../../../../../docs/upload-routes.ja.md) (Japanese).
