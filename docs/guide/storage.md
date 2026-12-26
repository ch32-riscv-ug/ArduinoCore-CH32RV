# Keeping data

[日本語](storage.ja.md)

Where to put settings, logs and files so that they are still there after a power cut.

## Where to put it

| What to keep | Where | With | Parts needed |
|---|---|---|---|
| A few settings (a threshold, a name) | The built-in flash | [Preferences](../../libraries/Preferences/README.md) | None |
| One struct, with as little code as possible | The built-in flash | [`CH32RV_FLASH_STORE`](flash-store.md) | None |
| A value that changes often (every few seconds or minutes) | An I2C EEPROM or FRAM | [Wire](../../libraries/Wire/README.md), example [I2CEeprom](../../libraries/Wire/examples/I2CEeprom/README.md) | One 8-pin part |
| Logs, pictures, sound, configuration files | An SD card | [SD](../../libraries/SD/README.md) (SPI) or [SD_MMC](../../libraries/SD_MMC/README.md) (SDIO, faster) | An SD card socket |
| Files to hand over to a PC | A USB stick, or a drive the PC sees | [CH32RVUsbHost](../../libraries/CH32RVUsbHost/README.md), or the example [MSCFileSystem](../../libraries/CH32RVUsbDevice/examples/MSCFileSystem/README.md) | A USB connector |
| A value that only has to survive a reset | The backup registers | [`CH32RV.setBackupRegister()`](low-power-and-time.md#keeping-a-value-across-a-reset) | None |

If in doubt: settings go to **Preferences**, logs to an **SD card**.

## Settings: Preferences

It is used as on ESP32.

```cpp
#include <Preferences.h>
Preferences prefs;

void setup() {
  prefs.begin("app");                             // the namespace
  uint32_t interval = prefs.getUInt("interval", 500);   // 500 when nothing is stored
  prefs.putUInt("interval", interval);            // stored by the time it returns
}
void loop() {}
```

- A `put` of the value already stored does not write to the flash.
- If power goes in the middle of a `put`, the previous value is still there.
- The values survive uploading the sketch again (with Tools > Erase All Flash Before Sketch Upload at Disabled, the default).
- By default there is room for 244 bytes on V003 and about 2 KB on most series.

### What to watch with the built-in flash

- **It wears out.** Some series allow 10,000 erases only. Do not write in every `loop()`; write when the value has changed.
- **On some series the CPU stops while it writes.** On V003, V00x, M030, V103, L103, X035 and V205 interrupts stop too, for a few milliseconds, and serial data that arrives then is lost.
- **Decide the size of the area before you ship a product.** Changing it later can make the contents unreadable (see [Preferences](../../libraries/Preferences/README.md)).

The endurance and the times of each series, and how to write the flash directly, are in [Keeping data in the flash](flash-store.md).

There is no `EEPROM.h`: an API that rewrites one byte at a time does not suit a flash that is erased a unit at a time. Use Preferences or an external EEPROM.

## Files: an SD card

```cpp
#include <SPI.h>
#include <SD.h>

void setup() {
  Serial.begin(115200);
  SPI.begin();                          // start the bus first
  if (!SD.begin(PA4)) {                 // the card's chip select
    Serial.println("no card, or not FAT");
    return;
  }
  File log = SD.open("/log.txt", FILE_APPEND);
  log.printf("%lu ms\n", millis());
  log.close();                          // written by the time it returns
}
void loop() {}
```

- `File` is used as on ESP32 (`open()`, `exists()`, `mkdir()`, `openNextFile()` and so on).
- SDHC / SDXC cards and FAT32 / exFAT are supported (exFAT is left out on the small series).
- If power may go while you are logging, call `flush()` often. The example [SdLogger](../../libraries/SD/examples/SdLogger/README.md) opens and closes the file for every line.
- Long wires do not work at a high clock. Slow it down to try, for example `SD.begin(cs, SPI, 1000000)`.

| | SD (SPI) | SD_MMC (SDIO) |
|---|---|---|
| Chips | Every series (with about 17 KB of flash and 2 KB of RAM to spare; not chips with 16 KB of flash) | V303 to V317, V407 / V467, H415 / H417 |
| Signals | 4 | 6 (3 in 1-bit mode) |
| Pins | The SPI pins; any pins with `SoftSPI` | Fixed pins |

On H41x set the supply of the SD_MMC pins (VIO18) to 3.3 V ([the supply of the high-speed pins](../reference/support-status.md#the-supply-of-the-high-speed-pins-vio18)).

## Handing files to a PC

- **Write to a USB stick:** on a chip with a USB host, use `CH32RVUsbHostMscFS`. `File` works as with SD.
- **Show the board as a USB drive:** the PC can see the files of an SD card or of RAM. While the PC has the drive, the sketch cannot change the same files; the example [MSCFileSystem](../../libraries/CH32RVUsbDevice/examples/MSCFileSystem/README.md) hands them over when the drive is ejected.
- **Over the network:** `streamFile()` of `WebServer` sends a file from the SD card to a browser ([Using the network](networking.md)).
