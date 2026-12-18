# ADR-0001: The device data lives in its own repository

[日本語](0001-device-data-repository.ja.md)

- Status: Accepted

## Decision

The source of truth for devices, part numbers, packages, memory, pins, routes, interrupts and the like is
[`ch32-device-data`](https://github.com/ch32-riscv-ug/ch32-device-data). ArduinoCore-CH32RV consumes it at a pinned
revision and keeps only the generated files and a lock file.

## Reasons

The same data serves the uploader, the probe, viewers and others. Making an Arduino-specific format the source would
duplicate it per consumer and let the copies drift apart. With the schema, the provenance and the validator managed on
their own, and each consumer pinning the same revision, the facts are shared even though the uses and the release
cycles differ.

## Maintenance contract

- A normal build does not fetch device-data
- The adopted commit and the manifest hash are recorded in `vendor/ch32-device-data.lock.toml`
- Handwritten exceptions are not added; a fix others can use goes upstream and the files are regenerated

Details are in [Using device data](../dev/device-data.ja.md) (Japanese).
