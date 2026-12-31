# How Remote Update works (the loader and the layout)

[日本語](remote-update.ja.md)

What a build with Tools → Remote Update set to On is made of. How to use it: [Update](../../libraries/Update/README.md) and
[ArduinoOTA](../../libraries/ArduinoOTA/README.md); what each upload route does with it: [upload routes](../guide/upload-routes.md).

## Decisions

- It is for boards out of reach. Whether the power fails during an install or the new sketch does not start, the next start ends in a sketch that runs.
- It is offered on the series that have a network (V203, V208, V303, V305, V307, V317, V407, V467, H415, H416, H417). A series with USB only is updated by someone who has the board at hand.
- A build with it Off carries nothing of it (the binary is the same to the byte).
- A sketch over the limit is stopped at the build (the linker) and before sending (the tool reads the board's answer).
- The loader and the sketch are one image. A probe or USB writes both; there is no separate step for the loader.

## Parts

| Part | Where |
|---|---|
| The loader (source, build, `.bin`) | `bootloaders/update-loader/` (`build.py`; `--check` compares with the `.bin` files) |
| Its place in the image | `cores/arduino/ch32rv_update_loader.S` |
| The layout table and the records (shared by the loader and the core) | `cores/arduino/internal/ch32rv_update_layout.h` |
| Receiving, confirming, rolling back | `cores/arduino/ch32rv_update.c`, `internal/ch32rv_update.h` |
| The numbers of the layout | `_ch32rv_ld_*` in the generated linker scripts |

There is one loader `.bin` per kind of flash (256-byte units, 4 KiB units, H415 / H417, H416), and the series of a kind share it.
Its flash steps are the core's `internal/ch32rv_flash_ops.h`.

## Layout

```
| loader | sketch (CH32RV_FLASH_STORE at its end) | ... | received | kept | 3 records |
```

- The sketch's, the received and the kept area have one size: the smaller of "the zero-wait flash less the loader" and about a third of the flash.
- The three records (the sketch in place, the kept one, the work asked for) take one erase unit each, at the end of the chip's flash.
- `CH32RV_FLASH_FAR_STORE` goes to the slow flash on chips where some of it stays free, and into the sketch's area on the others.
  `CH32RV_FLASH_FAR_CONST` is always in the sketch's area (far away, the image would reach that far and could not be sent as an update).
- The layout is written at link time into a table at 0x20 of the loader's page. The loader and the sketch both read it, and a received image whose
  table differs from the one in place is refused. 0x18 holds the chip's name.

## An install

1. The sketch writes the received area, checks its CRC-32, records the request and restarts.
2. The loader checks the CRC-32 of the sketch that asked and of the received image. If either differs it drops the request (a probe wrote another sketch in between, for example).
3. It copies the sketch in place to the kept area and the received one into place. Units that already hold the right bytes are passed over, so an install cut short goes on where it was at the next start.
4. The new sketch starts on trial, first under the watchdog (IWDG, 8 seconds). After `initVariant()` and before `setup()` the core confirms it - or, with
   `updateConfirmLater()`, records that `setup()` was reached - and restarts once, which stops the watchdog. The next start runs `setup()`.
   A sketch that never gets there is reset by the watchdog, and step 5 follows.
5. A start that finds the sketch still unconfirmed puts the kept one back. If the sketch's area no longer matches the record's CRC (a probe wrote over it), it stays and the record is cleared.

An update that keeps nothing (`Update.keepPrevious(false)`) has no trial and no way back.

## What the loader works around

- **H41x: no page write with HCLK undivided.** Out of reset it is SYSCLK / 1; a word stored during a page write then never completes and the bus stops
  (the debug interface too; an erase works). The loader sets the core's divider first.
- **H41x: flash work starts right after a system reset.** A probe resets the chip twice in a row. When the second reset comes while the first start is reading the flash,
  the flash controller is not reset and a page write stops half-way. With work to do, the loader marks the RAM, makes one system reset, and only then writes.
- **A start with no work leaves the RAM alone.** `CH32RV_NOINIT` variables are at the start of the RAM. With no work in the journal and no sketch on trial, the entry code (`start.S`) goes on to the sketch using registers only. Only a start with work copies the body to the RAM.
- **H41x: nothing runs from the flash while it is written.** The loader's body runs from RAM: the first 6 KB (256-byte units), 12 KB (4 KiB units) or 16 KB (H41x).
- **Watchdog**: one started by software stops at a reset. One that runs from power-on (Watchdog Auto Start) does not, so the loader feeds it while it erases, writes and computes CRCs.

## Around it

- **The image's length** is at 0x10 of the sketch (a reserved vector, filled at the link). `Update` refuses an image shorter than that. It is 0 in
  images from core 1.0.0 and before: the length is not checked, and the loader starts them without the watchdog, which their core would not stop.
- **Reset reason**: the start after an install is a system reset, so `getResetReason()` says software.
- **Writing by probe with ch32rv**: the way that keeps the store turns into "save the store, erase the chip, write it back" when there is much to write, and the records go with it.
  Gone, the sketch counts as one the loader did not install; still there but not matching the sketch, they are not used. Both work.
- **The IP stack runs while an update is received**: ArduinoOTA writes 1 KB as four 256-byte pieces and calls `ch32rv_services_run()` in between. Written in one go,
  the receive buffers (four on some V307 parts and on the 10M MAC) overflow meanwhile. What is still lost, the tool sends again.
- **`handle()` returns after one request**, so that the sketch can feed its watchdog.
- **App Start of H415-H417** (WeAct Logic Analyzer V2) does not go with it: a build with both is a link error.

## How long it takes

From the request to the new sketch running, for images that differ in every unit.

| Chip | Image | Keeping the old one | Rolling back |
|---|---|---|---|
| V307 (256-byte units) | 94 KB | 9.6-13.2 s | 7.8-8.7 s |
| V407 (4 KiB units) | 226 KB | 7.2-9.0 s | 6.0 s |
| H417 (8 KiB units) | 257 KB | 9.6-10.8 s | 7.2 s |

## Tests

`eth-update-loader` (HTTPUpdate), `eth-ota-loader` (ArduinoOTA with ch32rv) and `usb-peer-firmware-loader` (USB DFU and the drive).
Without `-loader` in the name, the same cases run without the loader. Their images differ only in a mark, so only the units that differ are copied.
