# ADR-0005: A generic board per series, the part number chosen in a menu

[日本語](0005-board-structure-and-fqbn.ja.md)

- Status: Accepted

## Decision

- The FQBN is `ch32-riscv-ug:ch32rv:<board>`
- A generic board is shown as `Generic <SERIES>` and stands for one silicon series
- The `part` menu (Part Number) starts with `ANY`, followed by exact part numbers
- `ANY` declares the series' smallest flash / RAM
- The board ID does not change with the part menu; part and series are passed as `CH32RV_PART_*` and `CH32RV_SERIES_*`
- What has been checked on hardware is not put into board names; it is kept in `docs/reference/support-status.md`
- `boards.txt` and the generic variants are generated from device-data

## Reasons

Users cannot tell EVT family names from the chip's marking, and vectors and memory layout can differ within one family.
Per series, the shown name matches the marking and the differences needed to run are unique.

A user who does not know the exact part can still pick a safe, small memory layout with `ANY`. The verification state is
kept out of board names so the FQBN and the shown name do not change each time more is checked.

The architecture is `ch32rv` to tell it apart from the `ch32v` other CH32 cores use, so libraries do not pick another
core's API by mistake.
