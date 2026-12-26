# Architecture

[日本語](architecture.ja.md)

## Repository layout

The repository's root is the Arduino platform folder itself.

| Place | Contents |
|---|---|
| `platform.txt` | How to build, upload, monitor and debug |
| `boards.txt` | Boards and menus. Generated: not edited by hand |
| `cores/arduino/` | The core, and a pinned copy of ArduinoCore-API (`api/`) |
| `variants/` | Pin definitions and linker scripts per series. Generated |
| `libraries/` | The bundled libraries and examples |
| `bootloaders/` | HID bootloader images ([USB bootloaders](../../bootloaders/README.md)) |
| `debug/` | The debugger's configuration and SVD files |
| `tools/generate/` | Generation from `ch32-device-data`, and of the examples' profiles |
| `tools/index/` | Generation of what Board Manager distributes |
| `tools/vendor/`, `vendor/` | Versions, hashes and licences of third-party source, and their check |
| `tools/docs/` | The documents' link check |
| `docs/` | How to use it, reference tables, documents for developers, design decisions ([the list](../README.md)) |
| `tests/` | Checks that need no hardware, and the hardware tests of the bench ([tests](../../tests/README.md)) |

`PLATFORM_ENTRIES` in `tools/index/gen_index.py` decides what goes into the distributed archive: only what it names.

## Direction of dependencies

```text
sketch / external library
        ↓
ArduinoCore-API + bundled library APIs
        ↓
core implementation / internal CH32RV HAL
        ↓
generated variant data and owned register definitions
        ↓
CH32 hardware
```

Each layer depends only on the layers below it. Series-specific conditions do not leak into the Arduino API or into
sketches; the differences are absorbed by the variant, generated headers and the internal HAL.

## The Arduino API boundary

`cores/arduino/api/` is a pinned copy of ArduinoCore-API 1.5.2. The normal Arduino API uses these types, and
CH32-specific APIs go into bundled libraries. No local change to `api/` is allowed other than the patches recorded in
the lock file.

The boundary is fixed to keep the Arduino types external libraries depend on apart from this core's low-level
implementation.

## What the core owns

`cores/arduino/` owns:

- The shared parts of the startup, CRT, vector table and linker scripts
- The Arduino API implementation of GPIO, interrupts, time, ADC, PWM, tone and UART
- The internal implementation of clocks, pins, routes, timers and register access
- The parts the C library (picolibc) leaves to the program (stdio, sbrk, system calls) and the minimal C++ runtime
  support

WCH EVT sources and headers are not brought in. The register definitions needed are owned by this project, and the
per-device facts are generated from `ch32-device-data`. This keeps the EVT's redistribution terms and directory layout
out of the core's public API.

## Variants and boards

Generic boards are per series. A variant describes a series' pads, peripheral routes, capabilities and default pins,
and the Part Number menu chooses each part's memory layout. A product board uses the same series implementation and
adds only what is specific to the board: printed numbers, LEDs, bootloader and upload protocol.

Details are in [responsibilities of board, series, part and sketch](board-layer-rules.md) and
[ADR-0005](../adr/0005-board-structure-and-fqbn.md).

## Bundled libraries

A library is bundled when it is one of these:

- An API that is the de facto standard in Arduino (`Wire`, `SPI`, `Servo`, `SoftwareSerial`, `Arduino_CAN` and the like)
- An API in arduino-esp32's shape that sits on the core's own features (`Network`, `WebServer`, `HTTPClient`, `FS`, `SD`, `Preferences`, `Update`, `ArduinoOTA`, `Ticker`, `I2S` and the like)
- One that exposes a CH32 peripheral (`CH32RV`, the debug-line serials, `CH32RVUsbDevice`, `CH32RVUsbHost`, `CH32RVUsbPd`, `CH32RVTimerOutput` and the like)
- One that cannot be moved out because it shares the arbitration of a hardware resource with the core

General device drivers (sensors, displays) and higher protocols such as MQTT are not bundled. The full list is in
[Bundled libraries](../reference/libraries.md). Examples go under the libraries so the Arduino IDE shows them, and the core
API's examples are in `libraries/CH32RV/`.

## Tools and generated data

- `tools/generate/` generates `boards.txt` and `variants/` from the pinned `ch32-device-data`
- `tools/index/` generates the release archive and the package index
- `ch32rv` handles upload, port discovery and monitors
- ch32rv-toolchain (clang, lld, picolibc, compiler-rt, libc++, GDB) handles compiling and linking

A normal sketch build needs neither the generator nor the network. Updating the source data is maintenance work: the
difference is reviewed, and the generated files and the lock file go into the same commit.
