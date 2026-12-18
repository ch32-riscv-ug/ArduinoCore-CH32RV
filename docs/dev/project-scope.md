# Project scope

[日本語](project-scope.ja.md)

## In scope

ArduinoCore-CH32RV is a platform that makes WCH's CH32 RISC-V microcontrollers usable from the Arduino IDE and
arduino-cli.

- Generic boards are provided per silicon series
- Each part number's flash, RAM and package are chosen in the Part Number menu
- The standard Arduino API, plus bundled libraries for CH32-specific features
- The compiler, the upload tool and the Board Manager package are pinned reproducibly
- Support is shown split into "builds", "uploads" and "checked on hardware"

The state of each series and part is defined by [what each series supports](../reference/support-status.md), and the
state of each API by the [peripheral support table (by family)](../reference/peripheral-support.ja.md) (Japanese).

## How the design proceeds

The ideal shape of the whole core and the boundaries for extension are drawn first, their extent is checked against
measurements and real uses to settle the specification, and then the implementation steps to get there are set. Whether
users can learn how to split resources and processing on a small microcontroller is part of the evaluation.

## Awaiting a decision on scope (not implemented)

Features are, as a rule, all built. The following stay unimplemented because their scope itself needs a decision
(priority 3 in [unimplemented features](../reference/unimplemented.ja.md) (Japanese)). Only BLE (features that need a
radio stack) has been decided against by the user.

- The Arm-based CH32F
- Radio SoC features that need a radio stack, such as CH32V208W, CH58x and CH59x (BLE is not built)
- A WCH EVT / SPL compatible API
- An RTOS built into the core
- Binary compatibility with vendor IDE projects
- General device drivers for sensors, displays, file systems and the like

Features that need these are implemented at the boundary of the Arduino API or of a separate library. No compatibility
layer for vendor APIs goes into the core, to keep series differences and SDK updates away from the users' API.

## What "supported" means

"Supported" is not one state.

1. There is generated data and the target FQBN builds
2. The bundled `ch32rv` identifies the target and writes it safely
3. The core's behaviour has been checked on hardware

README text and board names alone do not imply 3; it is stated in [what each series supports](../reference/support-status.md).
