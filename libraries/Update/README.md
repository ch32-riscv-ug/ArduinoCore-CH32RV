# Update

[日本語](README.ja.md)

Replaces the running sketch with a new image it received. The names and error codes are arduino-esp32's `Update`.
The sketch picks the transport (UART, a USB CDC or vendor interface, the network). CH32RVUsbDevice's
`CH32RVUsbDeviceDfu` and `CH32RVUsbDeviceMscFirmwareDisk` take USB DFU downloads and UF2 files the same way.
`Update` is an object of type `UpdateClass`, as on arduino-esp32, which the library provides. Use it rather than making your own.

```cpp
#include <CH32RV.h>
#include <Update.h>

if (!Update.begin(size)) { Update.printError(Serial); }
Update.write(buffer, n);          // in order, as often as needed
if (Update.end()) {
    CH32RV.restart();             // the switch happens here (Update.restart() does the same)
}
```

## How it works

- The image is written to the flash after the sketch (staging). `Update.capacity()` is the largest it takes: about
  "flash minus this sketch", so a sketch that receives updates should stay under half the flash. `CH32RV_FLASH_STORE`
  areas are kept.
- Before `end()` returns true it checks: every page reads back, the image starts with this core's reset entry, the
  length, and the staged flash's CRC-32 equals that of the bytes written. Otherwise false, and nothing changed.
- An image that was cut short is refused with `UPDATE_ERROR_SIZE`, also when the size given to `begin()` is that of the
  short file: the image holds its own length. One built with core 1.0.0 or before does not, and is not checked for this.
- **It does not check whether the image was built for another chip.** Installing one leaves the board unable to start; a
  probe or the factory bootloader has to write it again. Put the part number in the names of the files you hand out.
- The switch happens at the restart (`CH32RV.restart()` / `Update.restart()`): a copy over the sketch, from RAM, with
  interrupts off. Any other restart (power, a watchdog, NRST) keeps the running sketch.
- Losing power during the copy (about a second for 64 KB) leaves a part-written sketch; the factory bootloader and the
  debug interface still reach the chip.
- A sketch running a USB device ends it first (`USBDevice.end()`): it does not answer during the copy.

Details: [the USB guide's firmware update section](../../docs/guide/usb.md#firmware-update-dfu-download-uf2-drive)
and the core's `internal/ch32rv_update.h`.

## Remote Update (updates through a loader)

Tools → Remote Update set to On puts a small loader in front of the sketch, in the same upload, and changes an update
as below. On CH32V203, V208, V303, V305, V307, V317, V407, V467, H415, H416 and H417. Off is the default, and works as
"How it works" above says.

- The flash is divided into three areas of one size: "loader + sketch", "receiving" and "the sketch before". The menu's
  entry says how large the sketch may be (for example `On: loader + sketch up to 158 KB`). `CH32RV_FLASH_STORE` areas sit
  at the end of the sketch's area and are kept across updates.
- The image to send is the `.bin` of a build with On, as it is (it starts with the loader). `Update.capacity()` is the
  largest it takes.
- The loader installs it after the restart (`CH32RV.restart()` / `Update.restart()`). It works from a record in flash,
  so losing power or a reset on the way only makes the next start carry on. The CRC-32 is checked again before installing.
- The sketch before is kept. The new one is confirmed right before `setup()`. One that restarts before it is confirmed
  (power, a watchdog or NRST alike) is replaced by the one before.
- A sketch that checks itself first defines `updateConfirmLater()` and calls `Update.confirm()`.

```cpp
bool updateConfirmLater() { return true; }     // not confirmed right before setup()

void loop() {
    if (Update.isTrial() && serverAnswered()) {
        Update.confirm();                      // from here on a restart does not go back
    }
}
```

| Function | What it does |
|---|---|
| `Update.isTrial()` | true while the sketch was just installed and is not confirmed yet |
| `Update.confirm()` | Confirms the running sketch |
| `Update.canRollBack()` | true when there is a sketch before to go back to |
| `Update.rollBack()` | Goes back to the sketch before and restarts (false when there is none) |
| `Update.keepPrevious(false)` | The next update does not keep the sketch before (a faster install, and no way back) |

- A new sketch that stops before `setup()` (in a global constructor, for example) is given up after about 9 seconds,
  and the loader writes the one before back. That takes about as long again as the install did. The sketch needs nothing
  for it, and no watchdog is left running in `setup()`. The time a
  sketch has to reach `setup()` is about 8 seconds. For what stops in `setup()` or later, use `updateConfirmLater()`
  and a watchdog.
- This is done by the loader, and an update does not replace the loader: a board with the one from core 1.0.0 needs one
  upload by a probe or by the chip's factory bootloader. A sketch built with core 1.0.0 is started without it.
- The loader feeds a running watchdog during the install. An unconfirmed sketch that hangs and is restarted by the
  watchdog is replaced by the one before.
- Uploading again with a probe replaces the loader and the sketch. The sketch kept before no longer belongs to it, so
  `canRollBack()` is false until the next update.
- On CH32H41x the USB DFU download and the firmware drive go through the same loader.

## Differences from arduino-esp32

| arduino-esp32 | Here |
|---|---|
| `begin(size, command, ledPin, ledOn, label)` | The same. `command` is `U_FLASH` only (anything else is `UPDATE_ERROR_BAD_ARGUMENT`); `label` is ignored (no partitions) |
| `write()`, `writeStream()`, `end(evenIfRemaining)`, `abort()`, `printError()`, `errorString()`, `getError()`, `clearError()`, `hasError()`, `isRunning()`, `isFinished()`, `size()`, `progress()`, `remaining()`, `onProgress()` | The same |
| `setMD5()`, `md5String()` | Not here (the staged CRC-32 is checked instead: `crc32()`) |
| `canRollBack()`, `rollBack()` | Work with Remote Update On. With Off, false: no previous image is kept |
| — | With Remote Update On: `isTrial()`, `confirm()`, `keepPrevious()`, `updateConfirmLater()` |
| — | `capacity()`, `beginRandomAccess()` / `writeAt()` (any order, for UF2), `isPending()` / `cancelPending()`, `restart()`, `UPDATE_ERROR_VERIFY` (20) |

## Examples

- [SdUpdate](examples/SdUpdate/README.md): reads a new sketch from a file on an SD card and switches to it.
- [SerialUpdate](examples/SerialUpdate/README.md): receives a length and an image over the UART and switches to it.
- [HttpUpdate](examples/HttpUpdate/README.md): an Ethernet board fetches a new sketch from an HTTP server and switches to it.
