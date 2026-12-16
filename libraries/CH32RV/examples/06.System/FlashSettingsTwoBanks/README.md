# FlashSettingsTwoBanks

[日本語](README.ja.md)

Keep a few settings in the internal flash and read them back after a reset. Two erase units are written in turn, so a power cut while saving leaves the settings saved before. No extra component is needed.

**An example for advanced use.** For data that must last, an SD card or an I2C EEPROM is the recommended place. The limits of the internal flash are listed in [storing in flash](../../../../../docs/flash-store.ja.md) (Japanese).

## Operation and API

The operation is the same as [FlashSettings](../FlashSettings/README.md): send a number to save it, reset to read it back.

- `CH32RV_FLASH_STORE_DUAL(Saved, store)` reserves two copies of `Saved`, a unit each, each with a generation and a CRC-32 before it. The rest is FlashSettings with this one line changed.
- `CH32RV_FLASH_READ(store, &d)` copies the newer of the copies whose CRC matches, and returns false when neither does.
- `CH32RV_FLASH_WRITE(store, &d)` rewrites the older copy. If power is cut while it is written, the newer copy is still there.
- The version (`kVersion`) and size check, and skipping unchanged contents, are as in FlashSettings.
- The two copies are erased in turn, which halves the erases of each.

## Cost

The load and save part called from `setup()` alone adds about 670 B on V003 and 840 B on X035. RAM grows only by the stack: the `Saved` copies (8 B each) and, while saving, a page (64 to 256 B), on every series. It reserves twice the flash of FlashSettings (8 KB on series that erase by 4 KB, 16 KB on H415/H417). Per-series values are in [storing in flash](../../../../../docs/flash-store.ja.md) (Japanese).

## Before running

Select your board and exact Part Number. UART logging uses hardware `Serial` at 115200 baud, 8N1: connect adapter RX to board TX, adapter TX to board RX, and common GND.

Uploading again keeps what was saved (Tools > Erase All Flash Before Sketch Upload on its default, Disabled); Enabled erases it. The generated `sketch.yaml` supplies build profiles. See [build rules](../../../../../docs/examples-build-rules.ja.md) (Japanese) and [upload routes](../../../../../docs/upload-routes.ja.md) (Japanese).
