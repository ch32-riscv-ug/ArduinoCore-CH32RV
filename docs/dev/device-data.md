# Using device data

[日本語](device-data.ja.md)

## The source of truth and pinning

The source of truth for devices, part numbers, packages, memory, pins, routes, interrupts and the like is
[`ch32-riscv-ug/ch32-device-data`](https://github.com/ch32-riscv-ug/ch32-device-data). This repository is a consumer
and does not reach upstream during a normal build.

The adopted revision is pinned in `vendor/ch32-device-data.lock.toml` by:

- The Git commit
- The schema version of the consumer surface
- The SHA-256 of `index/manifest.csv`

The manifest holds the hash of every file a consumer reads, so together with the pinned commit it makes the input
unique.

## What lives in this repository

- `boards.txt`
- `variants/<SERIES>/pins_arduino.h`
- A linker script per part number
- The generated headers needed for vectors, IRQs, EXTI and clock initialisation
- The lock file that identifies the source

These are committed so that a release builds without the network. Generated files are not edited by hand; the
generator recreates them.

## Updating

```sh
uv run --no-project python tools/generate/generate.py \
  --tables /path/to/ch32-device-data --platform .
uv run --no-project python tools/generate/generate.py \
  --tables /path/to/ch32-device-data --platform . --check
```

The exact steps for fetching, checking the difference and updating the lock are in
[`tools/generate/README.ja.md`](../../tools/generate/README.ja.md) (Japanese).

An update reviews the input revision, the lock and the generated files as one change. Missing data is not made
permanent as a handwritten exception in this repository; facts others can use are fixed in `ch32-device-data`.

## Why a separate repository

The device data is used not only by the Arduino core but also by the uploader, the probe, viewers and document
generation. As an independent source of truth it is not locked into an Arduino-specific format, and every consumer
refers to the same provenance and schema.
