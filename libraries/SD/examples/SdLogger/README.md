# SdLogger

[日本語](README.ja.md)

Appends a line to `/log.csv` on an SD card every second: the line's number, the time since the start in milliseconds and the supply voltage in millivolts. At start it prints the end of the log that is already there.

## Hardware and connections

A card with a FAT volume, on the board's SPI pins (SCK, MISO, MOSI), 3.3 V and GND. The card's chip select goes to `CS_PIN` (`PA4` in the sketch; any free pin will do). Which pins the SPI bus uses is in [Pins and peripherals](../../../../docs/guide/pins-and-peripherals.md).

## Steps and expected results

```
The log has 1290 bytes. Its end:
83,83001,3301
84,84001,3301
85,85001,3301
line 1
line 2
```

- With no card, no FAT volume on it or a wrong connection, `No card, no FAT volume, or wiring` comes every second until the card is found.
- When the card is taken out while it runs, `Write failed` comes, and the log goes on once the card is back.

## API usage and adaptation

- `FILE_APPEND` adds to the end of the file and creates it when it is not there. `FILE_WRITE` empties the file first.
- The file is opened and closed for every line, so everything is on the card between two lines, and a power cut can lose only the line being written. For many lines a second, keep the file open and call `f.flush()` at intervals.
- For a battery-powered logger, sleep between the lines: see [SleepLogger](../../../CH32RV/examples/06.System/SleepLogger/README.md). For dates in the log, see [RtcAlarm](../../../CH32RV/examples/06.System/RtcAlarm/README.md).
- For a card on an SDIO slot, use `SD_MMC` instead of `SD`: [SD_MMC](../../../SD_MMC/README.md).

## Before running

Output is hardware `Serial` at 115200 baud, 8N1: connect adapter RX to board TX, adapter TX to board RX, and common GND. The generated `sketch.yaml` supplies build profiles. See [build rules](../../../../docs/dev/examples-build-rules.md) and [upload routes](../../../../docs/guide/upload-routes.md).
