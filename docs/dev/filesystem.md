# File systems

[日本語](filesystem.ja.md)

Why the FS library (`libraries/FS`) uses only FatFs, and the results of measuring the candidates. Usage is in the
[FS README](../../libraries/FS/README.md).

## 1. What is settled

- **FatFs is the only file system.** It is used for SD (SPI, SDIO), USB host MSC, RAM disks, and media shared with a PC
  through a USB MSC device. It matches SdFat in size and speed, and beats it in interoperability (FAT12, no partition
  table) and in how finely it can be trimmed (read-only, exFAT, code pages). SdFat's resilience to power loss is matched
  by truncating `"w"` at close.
- **No file system on external SPI NOR flash.** NOR is normally used as a raw image with fonts and pictures at fixed
  addresses; when files are needed, use SD. For a few settings that must survive power loss, use an I2C EEPROM (byte
  writes, no erase).
  - So littlefs is not included either. The measurements (section 4) are kept for the day internal flash is handled.
  - FAT on NOR (ESP32's FFat, the EVT's MSC U-Disk) is not included either. It writes 10-20 times as much, one small
    rewrite costs 0.4-1.4 s of erasing, and power loss destroys even files that were not touched.
- **No SPIFFS either.** It stops being writable after power loss, and upstream updates have stopped.
- **Internal flash is out of scope.** Settings are saved with
  [Preferences](../../libraries/Preferences/README.md) or `ch32rv_flash.h` ([Saving to flash](../guide/flash-store.md)).
- **The API has the shape of ESP32's `FS` / `File`** (`FS`, `File`, `SD`), so engines can be added later. No alias
  headers with ESP names.

Construction:

- `FS.h` (ESP32's `FS` / `File`), `FSBlockDevice.h` (`fs::BlockDevice`, `fs::RamBlockDevice`), `FatFS.h` (a FatFs
  volume). FatFs is vendored in `src/fatfs/` (`tools/vendor/vendor_fatfs.py`, applying the author's patches 1 and 2), and
  configured by `src/ffconf.h` and `src/FSConfig.h`.
- Block devices: SD over SPI is `libraries/SD` (`SDSPIBlockDevice`, with CRC and multi-block transfers), SDIO is
  `libraries/SD_MMC` (`SDIOBlockDevice`: V30x / V4x7 / H41x, 1 / 4 bits, the CPU moves the FIFO with hardware flow
  control), USB host MSC is `CH32RVUsbHostMscBlockDevice`, and a USB MSC device shared with a PC is
  `CH32RVUsbDeviceMscBlockStorage`. There is no block device for eMMC (H41x's SDMMC).
- Small series (V002-V007, M007, X033, X035, M030) have no exFAT, timestamps or formatting, one volume, and FF_FS_TINY.
  V003 also has no long names (the 512 B work buffer does not fit 2 KB of RAM), and 2 open files. The default
  configurations and sizes are in the FS README.
- Tests are tests/unit/fs (host, Linux mkfs and fsck, a simulated SD card), and usb-peer-fs in tests/peer/usb (the DUT's
  FatFS and ESP-IDF's FAT on an ESP32-S3 pass one volume back and forth over USB MSC).

## 2. Uses and requirements

| Use | Medium | Same format as a PC needed? | What matters most |
|---|---|---|---|
| HTTP settings server (settings JSON, static web files) | Internal flash, SPI NOR flash | No | Power-loss resilience, wear levelling, many small files |
| Sensor node logs | SD card | Yes (read on a PC) | Append speed, how much power loss destroys |
| Reading from the sketch an SD shown as a USB MSC device | SD card | Yes | FAT. Exclusion while the PC uses it |
| USB MSC host (`CH32RVUsbHostMscFS`, USB memory) | USB memory | Yes | FAT32, exFAT |
| Updating with UF2 | — | — | No FS needed (only shows a virtual FAT) |

### Required versus "only see whether it can be done"

- Required
  - FAT read/write (SD, MSC host). Directories, long file names (alphanumeric).
  - At least one flash-oriented FS that is resilient to power loss.
  - Running on a common block device interface (SD, MSC device / host, RAM disk, NOR flash).
  - No cost for sketches that do not use it (kept as a library).
  - The API follows ESP32's `FS` / `File` (`SD`, `LittleFS`, `FFat`). Naming follows the same policy as Network (no
    alias headers with ESP names).
- Only see whether it can be done
  - exFAT (SDXC of 64 GB and up, large USB memory).
  - Japanese file names (FatFs's code page 932 has large tables).
  - FAT on X035-class chips (62 KB flash).

## 3. Candidates and yardsticks

### Candidates

Anything whose license rules it out (GPL, LGPL, commercial) was left out from the start.

| Candidate | Version | License | Format | Language |
|---|---|---|---|---|
| FatFs | R0.16 | 1-clause BSD-like | FAT12/16/32, exFAT | C |
| Petit FatFs | R0.03a | Same | FAT (reading and limited writing) | C |
| SdFat | 2.3.1 | MIT | FAT16/32, exFAT | C++ |
| littlefs | 2.11.3 | BSD-3 | Its own (for flash, power-loss resilient) | C |
| SPIFFS | 0.3.7 (few upstream updates) | MIT | Its own (for flash, no directories) | C |

### Yardsticks

Every candidate is measured with the same work (the same block device, the same steps).

1. **Size**: flash and RAM (static, heap, maximum stack) on X035 and V307, for each feature level (read-only,
   read/write, long file names, exFAT).
2. **Speed**: the CPU time the FS itself uses, on a RAM disk on the chip.
   - Writing and reading 16 KB.
   - Creating 20 small files.
   - Appending a 32-byte record 1000 times, syncing each time.
3. **Power loss**: on a PC, stop writes to the block device at the n-th write and mount again, for every n in the
   sequence.
   - Does it mount?
   - Does synced data remain?
   - Are other files intact?
   - How much is lost?
   - Half-written sectors are tried too.
4. **Wear on NOR flash**: measured on a simulated NOR with 4 KB erases and writes only from 1 to 0.
   - The number of erases for the same work, and how uneven they are.
   - FAT on NOR needs a separate wear levelling layer (FTL); its cost is counted too.
5. **Features**: directories, long file names, timestamps, number of files open at once, getting free space, formatting.

## 4. Results

The candidates' sources were the upstream releases as they are.

The work (the same for every candidate):
- Create a 300 B settings file and rewrite it 10 times.
- Write two web files (2000 B / 4000 B).
- Append 32 B to a log 100 times (closing each time).
- Write and read a 16 KB file (4 KB on the chip).
- Create 20 small 64 B files.

### Size (LTO default, increase when the FS is added)

| Candidate / level | X035 flash | V307 flash | RAM |
|---|---|---|---|
| Petit FatFs (reading, writing existing files) | +1.6 KB | +1.6 KB | +0.6 KB |
| FatFs read-only | +2.7 KB | +2.6 KB | +0.6 KB |
| FatFs read/write, 8.3 names | +6.7 KB | +6.6 KB | +0.6 KB |
| FatFs read/write, long file names (code page 437) | +9.5 KB | +9.5 KB | +0.7 KB |
| Same + formatting | +10.4 KB | +10.4 KB | +1.2 KB |
| Same + exFAT | +16.5 KB | +16.5 KB | +1.4 KB |
| FatFs long file names, code page 932 (Japanese) | Does not fit (13 KB over) | +68.5 KB | +0.7 KB |
| SdFat FAT (with long file names) | +9.4 KB * | +9.7 KB | +1.1 KB |
| SdFat FAT + exFAT | +15.7 KB * | +16.0 KB | +1.2 KB |
| littlefs | +16.0 KB | +16.1 KB | +1.8 KB |
| SPIFFS | +16.6 KB | +16.6 KB | +2.0 KB |
| SPIFFS (SPIFFS_check at every mount) | +21.3 KB | +21.3 KB | +2.0 KB |

- \* SdFat uses `SS` directly in `SdFat.h`'s default arguments. The X035 / X033 variants have no `SS` (device-data has no
  NSS pad), so it does not compile as is. `SS` was supplied from outside for the measurement.
- RAM includes buffers set in the measurement glue (littlefs's three caches, SPIFFS's work area, fds and cache). It
  changes with configuration.
- Maximum stack (measured on V307): FatFs 1008 B (592 B with FF_FS_TINY), SdFat 640 B, littlefs 1184-1216 B, SPIFFS
  896 B.

### Power loss (on a PC, cut at every write)

"Lost" means data that had been written and closed disappeared or changed. "Broken" means it mounts but new files cannot
be written.

| Candidate | Medium | Cuts | Lost | Broken | What is lost |
|---|---|---|---|---|---|
| FatFs | 16 MB SD equivalent | 404 | 40 | 0 | The settings file being rewritten (truncated before writing, so neither old nor new remains) |
| FatFs, temporary file + rename | Same | 424 | 20 | 0 | The moment the settings file does not exist (FAT cannot rename over a file, so it is deleted first) |
| SdFat | Same | 426 | 0 (1 with half-written sectors) | 0 | * |
| SdFat, temporary file + rename | Same | 486 | 20 | 0 | As FatFs |
| littlefs | NOR 256 KB | 1056 | 0 | 0 | — |
| littlefs | 16 MB SD equivalent | 326 | 0 | 0 | — |
| SPIFFS | NOR 256 KB | 1204 | 130 | 109 | The settings file. Cut during an append, it can no longer be written |
| SPIFFS, SPIFFS_check at mount | Same | 1204 | 239 | 0 | It stays writable, but check erases the log |

- Appended logs did not lose closed records even on FAT.
- \* SdFat delays truncation and the directory update until close, so for a rewrite of the same size either the old or
  the new content remained. Rewrites that change the size were not tried.
- Half-written sectors / pages / erases gave almost the same results.

### Wear on NOR (on a PC, 64 KB = 16 blocks)

20 static files of 300 B were placed, and a settings rewrite (300 B) and a log append (32 B) were repeated 2000 times.

| Candidate | Failures | Erases (min / mean / max) | Bytes written |
|---|---|---|---|
| SPIFFS | 0 | 64 / 65 / 66 | 4.2 MB |
| littlefs (512 B cache) | 0 | 0 / 131 / 292 | 4.9 MB |
| littlefs (256 B cache) | Twenty 300 B files do not fit in 64 KB | — | — |

- littlefs uses one erase block (4 KB) per file larger than the cache (inline). Many small files eat capacity.
- littlefs does not move the blocks of static files (block_cycles 500), so wear is uneven. Its total erases are twice
  SPIFFS's.
- FAT on NOR needs a separate wear levelling layer ("FAT on NOR" below).

### Speed (V307 at 96 MHz, RAM medium, one round of the work)

The FS's own CPU time, after subtracting the time spent in the simulated medium (measured time per operation × count).

| Candidate | Medium | Total | FS CPU | One log append | Written / read | Erases |
|---|---|---|---|---|---|---|
| FatFs (long file names) | 16 MB SD equivalent | 17.5 ms | about 7 ms | 82 µs | 190 KB / 166 KB | — |
| FatFs (FF_FS_TINY) | Same | 15.9 ms | about 5 ms | 72 µs | 190 KB / 197 KB | — |
| SdFat | Same | 16.6 ms | about 5 ms | 76 µs | 201 KB / 199 KB | — |
| littlefs | 32 KB block device | 280 ms | about 272 ms | 1.7 ms | 151 KB / 550 KB | — |
| littlefs (512 B cache) | NOR 40 KB | 811 ms | about 769 ms | 7.4 ms | 179 KB / 1010 KB | 92 |
| SPIFFS | NOR 40 KB | 119 ms | about 76 ms | 158 µs | 210 KB / 667 KB | 48 |

- Most of littlefs's CPU time went to log appends and creating small files. The smaller the medium (40 KB), the more
  metadata compaction. On a 256 KB medium on a PC, it read about 30 % less.
- On real NOR an erase takes about 45 ms (W25Q typical), so the erase count matters: about 4 s for littlefs's 92, about
  2 s for SPIFFS's 48.
- With its default settings SPIFFS stopped on V307 at a misaligned 2-byte store (mcause 6, `spiffs_object_append`).
  `SPIFFS_ALIGNED_OBJECT_INDEX_TABLES 1` fixed it.
- Measured on SD (nanoCH32H417's SD slot, V5F, a 480 MB FAT32 SDSC, two runs of tests/instrumented/sd): the time to
  write and read a 64 KB file (through FatFs, from open to close).

  | Route | Clock | Write 64 KB | Read 64 KB |
  | --- | --- | --- | --- |
  | SDIO (SD_MMC, 4 lines, the CPU moves the FIFO) | 20 MHz | 39-42 ms (about 1.6 MB/s) | 19-20 ms (about 3.3 MB/s) |
  | SPI (SD, SoftSPI; the slot's pins have no SPI) | 4 MHz requested | 231-257 ms (about 0.27 MB/s) | 185 ms (about 0.35 MB/s) |

  SDIO reading is a third of 4 lines at 20 MHz (10 MB/s); the rest is the card's read latency and CMD round trips.
  SoftSPI is slower than the requested clock because the CPU moves the pins.

### FAT on NOR (the same shape as ESP32's FFat)

ESP-IDF's wear_levelling (Apache-2.0) was ported to a PC, with FatFs on top. The NOR is 1 MB and the work as before.
Three forms of wear_levelling were measured: 4 KB sectors (`WL_Flash`, a FAT sector = an erase block), and 512 B
sectors favouring performance (`WL_Ext_Perf`) or safety (`WL_Ext_Safe`).

| Candidate | Bytes written (times the contents) | Erases | Lost / broken on power loss (cuts) | What is lost |
|---|---|---|---|---|
| littlefs | 6.5 times | 113 | 0 / 0 (1056) | — |
| SPIFFS | 2.3 times | Few | 130 / 109 (1204) | The settings file. Becomes unwritable |
| FatFs + WL 4 KB | 67 times | 495 | 851 / 47 (23919) | Settings, logs, **small files not touched** |
| FatFs + WL 512 B performance | 74 times | 543 | 3627 / 362, 181 unmountable (24963) | As above, plus web files and the 16 KB file |
| FatFs + WL 512 B safety | 135 times | 1801 | 8683 / 0 (38696) | As above |

- FAT with 4 KB sectors cannot make media smaller than 128 sectors (512 KB) (a FatFs limit). It could not be made on a
  256 KB NOR.
- Every FAT sector write erases the erase block and then writes. A cut just after the erase loses other files or the FAT
  table in that block. The safety form saves neighbouring sectors, but cannot protect the FAT table being written itself.
- Wear (a 300 B settings rewrite and a 32 B log append, 2000 times, 1 MB):

| Candidate | Total erases | Max on one block | Erases per round | Erase time per round (45 ms each) |
|---|---|---|---|---|
| littlefs | 4000 | 18 | 2 | about 90 ms |
| SPIFFS | 563 | 3 | 0.3 | about 13 ms |
| FatFs + WL 4 KB | 18481 | 644 | 9.2 | about 0.4 s |
| FatFs + WL 512 B safety | 63501 | 2466 | 32 | about 1.4 s |

### littlefs settings (on a PC, a simulated NOR)

One round is a rewrite of a 300 B settings file and a 32 B append to a log. Static files (2000 B, 4000 B and twenty of
64 B) were there from the start.

Cache size (2000 rounds, block_cycles 500):

| Medium | Cache | Erases per round | Time per round (45 ms an erase, 0.4 ms per 256 B written) | 300 B files that fit |
|---|---|---|---|---|
| 256 KB | 256 B | 1.99 | about 94 ms | 57 |
| 256 KB | 512 B | 1.04 | about 51 ms | 187 |
| 256 KB | 1024 B | 1.04 | about 51 ms | 187 |
| 1 MB | 256 B | 1.99 | about 94 ms | 243 |
| 1 MB | 512 B | 1.04 | about 51 ms | 783 |

block_cycles (512 B cache):

| Medium, rounds | block_cycles | Erases in total | Average per block | Most on one block |
|---|---|---|---|---|
| 256 KB, 20000 | 16 | 20804 | 325 | 403 |
| same | 100 | 20803 | 325 | 481 |
| same | 500 | 20803 | 325 | 694 |
| same | -1 (never moved) | 20802 | 325 | 1201 |
| 1 MB, 10000 | 16 | 10403 | 41 | 68 |
| same | 500 | 10403 | 41 | 366 |

- Make the cache large enough for the files that are rewritten often. Such a file is stored inside the metadata, which
  halves the erases and fits about three times as many small files. A larger cache changes nothing more.
- The smaller block_cycles is, the more even the wear. The total erases and the time stay the same. Choose between 100
  and 500, smaller when one file is rewritten all the time.
- The medium's size hardly changes the erases and the time per round. A larger one wears each block less and holds more.

### FAT interoperability (Linux mkfs and fsck)

On images made with Linux's `mkfs.fat` / `mkfs.exfat`, each engine wrote the work plus long names, mixed-case names, a
70 KB file and 40 names with the same prefix, then `fsck.fat -n` / `fsck.exfat -n` checked them. Images both without a
partition table (common on USB memory) and with an MBR partition (the SD card form).

| | FAT12 | FAT16 | FAT32 | exFAT | No partition table | Images it formatted itself |
|---|---|---|---|---|---|---|
| FatFs R0.16 | Passes | Passes | Passes | Passes | Passes | Passes (fsck clean too) |
| SdFat 2.3.1 | Cannot mount | Passes | Passes (does not update FSInfo's free count; fsck warns) | Passes | Cannot mount | — |

- When SdFat creates three long names with the same first 6 characters within the same millisecond, the third fails (it
  makes the short-name hash from `millis()`, and retries give the same value).
- Reading files written by a PC could not be tested (loop mounts need root, and building mtools was refused).

### FatFs with SdFat's delayed truncation

In the measurements above, SdFat did not lose the settings file on power loss during a rewrite (it delays truncation
until close). FatFs became the same when `"w"` was made to "overwrite and truncate at close" (16 MB SD equivalent).

| How it writes | Cuts | Lost | Half-written sectors |
|---|---|---|---|
| FatFs, truncating at open (`FA_CREATE_ALWAYS`) | 404 | 40 | 40 |
| FatFs, truncating at close | 374 | 0 | 10 (contents mix old and new) |

### Cost of the common API

A layer with the same shape as ESP32's `FS` / `File` (virtual `FileImpl` / `FSImpl`, `File` is a `Stream`) was
prototyped and measured with the same work (write settings, append, read back, mkdir, rename, list a directory). Two
files open at once. RAM includes the sketch's 300 B buffer (the medium's RAM is excluded).

| | X035 flash | X035 RAM | V003 flash | V003 RAM |
|---|---|---|---|---|
| FatFs directly (long file names, read/write) | +9.7 KB | +0.7 KB | +9.4 KB | +0.7 KB |
| Through the layer | +12.4 KB | +2.0 KB | — | — |
| Through the layer, FF_FS_TINY, one file | — | — | +12.1 KB | +0.9 KB |
| FatFs directly, read-only | +3.4 KB | +0.6 KB | +3.1 KB | +0.6 KB |
| Through the layer, read-only | +5.0 KB | +1.9 KB | +5.0 KB (TINY, one) | +0.7 KB |
| Through the layer, a read-only sketch with the library in read/write configuration | +12.2 KB | +2.0 KB | — | — |
| littlefs directly | +16.1 KB | +1.0 KB | — | — |
| littlefs through the layer | +18.6 KB | +2.1 KB | — | — |
| Both FatFs and littlefs, through the layer | +30.8 KB | +4.3 KB | — | — |

- The layer costs about 2.5 KB per engine. Unused operations (remove, exists, seek, free space) are linked through the
  virtual functions too. Even a sketch that only reads gets the whole write side if the library is configured read/write
  (+7 KB).
- Most of the RAM difference is the number of open files. FatFs's FIL is 550 B each (40 B with FF_FS_TINY, which shares
  the volume's buffer instead, so alternating reads and writes on several files is slow).
- V003 (16 KB / 2 KB) fits read-only through the layer (+5 KB) together with an SPI SD driver. Read/write is +12 KB,
  leaving no room for the SPI and SD drivers.

### What the comparison shows

- For FAT (SD, USB memory, MSC), FatFs and SdFat are nearly the same in size, speed and power-loss behaviour. The
  differences:
  - API: SdFat is C++ for Arduino, close to `File`. FatFs is C, and the interface is ours to build.
  - Building on X035: SdFat needs `SS`.
  - How finely it trims: FatFs trims step by step down to read-only (+2.7 KB).
  - Japanese file names: FatFs with code page 932 is +68.5 KB.
- For flash, only littlefs was resilient to power loss. In exchange it loses to SPIFFS in CPU time, erase count, capacity
  for small files and uneven wear. SPIFFS becomes unwritable after power loss, and adding check loses data.
- X035 (62 KB flash) fits FAT (read/write, long file names) at +9.5 KB, or read-only at +2.7 KB.
