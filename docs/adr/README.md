# Architecture Decision Records

[日本語](README.ja.md)

An ADR keeps only a decision that binds the current implementation, and the reasons needed to change it. The discussion,
the approval history and experiment logs are in the Git history.

Every ADR listed is **Accepted**. Proposals that are not implemented and future candidates are not ADRs.

| ADR | Decision |
|---|---|
| [0001](0001-device-data-repository.md) | The device data lives in its own repository |
| [0002](0002-toolchain-distribution.md) | The compiler is our own build of LLVM (ch32rv-toolchain) |
| [0003](0003-owned-startup-vector-linker.md) | This project owns the startup, the vectors and the linker scripts |
| [0004](0004-runtime-and-cxx.md) | picolibc, compiler-rt, libc++ and GNU++17 by default |
| [0005](0005-board-structure-and-fqbn.md) | A generic board per series, the part number chosen in a menu |
| [0006](0006-rtos-policy.md) | The core is bare metal and bundles no RTOS |
| [0007](0007-user-build-option-injection.md) | `build.extra_flags` is reserved for users |
| [0008](0008-upload-strategy.md) | Upload, discovery and monitor go through `ch32rv` alone |
| [0009](0009-arduinocore-api-import.md) | ArduinoCore-API 1.5.2 is kept as a pinned copy |
| [0010](0010-pin-numbering.md) | Pads are stable, sparse pin numbers |
| [0012](0012-usb-stack.md) | The USB stack is the core's own. Interrupts only record, the work runs in the normal context, the API follows EspUsbDevice / EspUsbHost |
| [0013](0013-bundled-libraries.md) | The bundled libraries and examples are limited |
| [0015](0015-per-instance-menus.md) | A menu per USART, I2C and SPI instance: Auto, Off, pin sets, Software; names count up over the enabled instances |
| [0016](0016-execution-model.md) | System services start by themselves on begin; users' code runs where it is written |
| [0017](0017-option-byte-menus.md) | Option byte menus. The first entry keeps the chip as it is. Protection, DATA and the boot path are not menus |
| [0018](0018-system-primitives.md) | Runtime interrupts dispatched from Default_Handler, DMA as a class, H41x's heap locked through --wrap, PMP only inside Stack Check |

Numbers 0011 and 0014 were tool distribution proposals the current platform does not depend on, and were removed.
Numbers are not reused.
