# ADR-0015: A menu per USART, I2C and SPI instance

[日本語](0015-per-instance-menus.ja.md)

- Status: Accepted

## Decision

USART1-10, I2C1-2 and SPI1-3 each get one Tools menu (ids `pin_usart1`-`pin_usart10`, `pin_i2c1` / `pin_i2c2`,
`pin_spi1`-`pin_spi3`). When the series has no pin set for an instance, its menu is not shown.

The entries are of four kinds.

| Entry | `CH32RV_<KIND>n_MODE` | Behaviour |
|---|---|---|
| Auto (default) | 1 (undefined means the same) | `begin()` decides the pins. Any set the variant knows is accepted |
| Off | 0 | Not in the driver table. Its code, pin sets and interrupt handler are not linked |
| A pin set (e.g. `TX:PD5, RX:PD6`) | 2 | Fixed to that set at build time (`CH32RV_<KIND>n_FIX_<ROLE>`, the AFIO values `_FIX_V1` / `_FIX_V2`) |
| Software (I2C and SPI only) | 3 | The name that instance serves (`Wire`, `SPI` and so on) becomes a software bus (SoftWire, SoftSPI) on the default pins. The hardware is not linked |

1. **Names are not tied to instance numbers.** `Serial`, `Serial1` ..., `Wire`, `Wire1`, `SPI`, `SPI1`, `SPI2` point
   to the K-th row of a table of the instances that are Auto or fixed, in instance order. An instance set to Off drops
   out of the table, so the names close up by one.
2. **A name the board cannot serve does not compile.** There are as many names as enabled instances. Each name is in a
   file of its own and is linked only when the sketch uses it.
3. **Entry ids are written with pin names.** `pin_i2c1=pc2_pc1` is SCL on PC2 and SDA on PC1. Reading the FQBN tells
   what was chosen.
4. **Debug and strap pins can be chosen too.** Such a set is marked `[debug/strap pin]`. Choosing it costs the board
   that function.
5. **A set whose value differs by chip is not offered.** When the AFIO value for the same pin set differs by die
   (V203's UART4 on PB0 / PB1), one value cannot be written for the whole board, so it is left to `setPins()` and the
   per-part tables instead of the menu.
6. **An instance without an AFIO field offers only the variant's default set** (V205, X305, X315, the larger parts'
   I2C2 / SPI2 and others with a single set).
7. **No compatibility is promised.** Menu ids, entries and the assignment of names change when needed.

## Reasons

- On small parts (V003's 16 KB and the like), the code and tables of unused USARTs, I2Cs and SPIs can be left out. Off
  links nothing of that instance.
- Fixing pins at build time removes the search for a set in `begin()`, and the board works as wired without pins in the
  sketch.
- With Auto as the default, users who never touch the menus see the same behaviour as before.
- Names are not tied to instance numbers to follow Arduino's way of counting from `Serial`. A board that uses only
  USART2 can still write `Serial` in the sketch.
- Software for I2C and SPI is for using the same name on a software bus with the hardware instance off (wiring the
  hardware pins cannot serve, working around a hardware fault). USART has no software bus of the same type, so it does
  not get the entry.

## Implementation

- Menu generation: `tools/generate/generate.py` (`PERIPH_MENU_KINDS`, `periph_menu()`). The sets come from
  ch32-device-data's pin tables and AFIO fields. Each instance's choice goes into `build.<kind>n_mode` and is collected
  in `build.periph_defines`.
- The mapping of instances to names and how modes are read: `cores/arduino/internal/ch32rv_instances.h`.
- The USART, I2C and SPI drivers (`HardwareSerial`, the Wire and SPI libraries) read `CH32RV_<KIND>n_MODE` and treat
  undefined as Auto.
