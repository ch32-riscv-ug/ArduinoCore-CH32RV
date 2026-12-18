# Responsibilities of board, series, part and sketch

[日本語](board-layer-rules.ja.md)

## Series

A generic board stands for a silicon series. The series / variant is responsible for:

- The available pads and peripheral routes
- Pin capabilities, ADC channels, timer channels, IRQs
- The default clock settings, using HSI or a PLL from HSI
- The default pins of the Arduino peripherals
- The default assignment of internal resources such as timers

A generic board does not stand for a real board, so it assumes no `LED_BUILTIN`, no crystal and no external parts.

## Part number

The `part` menu chooses only these for the exact part:

- The flash / RAM size and the linker script
- The package and the pads bonded in it
- Part-specific vectors / die variants

`ANY` uses the smallest flash / RAM in the series. It is not a menu for choosing a board's pin layout or features.

`ANY` is on the safe side (smallest) for capacity, and the largest (the union of all parts) for pins and peripherals.

| Item | `ANY` | With a part chosen |
|---|---|---|
| Flash / RAM, linker script | The smallest in the series | That part's values |
| Usable pads (`digitalPinIsValid()`, `CH32RV_PORT_MASK_*`) | The union of all parts | The pads bonded in that package |
| Peripheral instances | All present | An instance not bonded goes away with `CH32RV_<name>_ABSENT` |
| Route tables (`setRoute()` / `setPins()`, the board menu's FIX) | The union of all parts | That part's table (when pads move with the package) |
| Default pins (`begin()` without pins) | Pads present on as many parts as possible; no debug / strap pads | By the same rule, pads present on that part |

A sketch written for `ANY` is not stopped from using a pad the actual part lacks. To check that it runs on every part,
test with `digitalPinIsCommon()` (`CH32RV_PORT_COMMON_MASK_*`, the pads bonded on every part). This is a hint; it does
not limit the pads usable with `ANY`.

## Product boards

A product board reuses the series' definitions and adds only what the board settles:

- A table from the silkscreened pin numbers to pads
- Names for LEDs, buttons, connectors and the like
- An external clock source
- The bootloader and the upload protocol
- Wiring that depends on the board revision

A product board's ID includes the board revision, so that a pin layout changed between revisions does not change the
meaning of an existing FQBN.

## Sketches and libraries

Code for generic boards uses pad / role names such as `PA1`, `SDA` and `SCK`, and does not hard-code integer pins. 0-63
are invalid on generic boards. Only product boards may assign silkscreen numbers to that range.

When an example needs particular wiring, the pads and external parts are stated at the top of the sketch. LED or
connector names are not added to a generic variant for an example's convenience.

## Generation

Generic boards, the part menu, variants and linker scripts are generated from device-data. Only the board-specific
information of product boards is maintained in this repository. This boundary keeps silicon facts and individual
boards' circumstances apart.

The related decisions are [ADR-0005](../adr/0005-board-structure-and-fqbn.md) and
[ADR-0010](../adr/0010-pin-numbering.md).
