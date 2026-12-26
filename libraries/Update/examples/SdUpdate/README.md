# SdUpdate

[日本語](README.ja.md)

Looks for `/firmware.bin` on an SD card at start, checks it, and switches to it. This is an update without a PC: put the file on a card, put the card in, press reset.

## Hardware and connections

A card with a FAT volume, on the board's SPI pins (SCK, MISO, MOSI), 3.3 V and GND. The card's chip select goes to `CS_PIN` (`PA4` in the sketch; any free pin will do).

## Steps and expected results

1. In the Arduino IDE, build the new sketch for the same board, with the same Tools menu, and run Sketch > Export Compiled Binary.
2. Copy the `.bin` (`<sketch>.ino.bin`) to the card's top folder as `firmware.bin`.
3. Put the card in and reset the board.

```
Room for an image: 219136
Reading 18244 bytes
Restarting into it
```

The new sketch then starts. The file is `/firmware.old` afterwards, so it is not installed twice.

## Settings and limits

- **Use an image built for this very chip.** A file that is no sketch is refused, but an image for another chip cannot be told apart; the board would not start, and a probe or the factory bootloader has to write it again.
- `Update.capacity()` is the largest image. It is what the flash has left beside this sketch, or a third of the flash with the Remote Update menu On. This sketch takes about 22 KB on X035, so an image can be about 40 KB there.
- With Remote Update Off, losing power during the switch (the copy over the sketch) leaves a part-written sketch. On goes on after the power returns, and can go back to the sketch before: [the Update library](../../README.md).
- The new sketch has to contain this part too, or the card updates the board only once.

## API usage and adaptation

| API | Use in this example |
|---|---|
| `Update.begin(size)` | Declares the size; `Not Enough Space` when it does not fit. |
| `Update.writeStream(f)` | Reads the file to its end. Any `Stream` will do. |
| `Update.end()` | Checks the image and makes it the one the restart installs. |
| `CH32RV.restart()` | Switches and starts it. |

For a card on an SDIO slot, use `SD_MMC` instead of `SD`: [SD_MMC](../../../SD_MMC/README.md).

## Related

- [The Update library](../../README.md), [SerialUpdate](../SerialUpdate/README.md), [HttpUpdate](../HttpUpdate/README.md)
