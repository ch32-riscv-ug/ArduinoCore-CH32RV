# ADR-0003: This project owns the startup, the vectors and the linker scripts

[日本語](0003-owned-startup-vector-linker.ja.md)

- Status: Accepted

## Decision

- The reset code is the shared `cores/arduino/crt0_ch32.S`
- Series differences come from generated vector includes, IRQ definitions and clock definitions
- The memory layout comes from a generated linker script per part number
- The vector table sits at the start of flash, with entry 0 a jump to reset
- WCH EVT's startup sources are not brought in

## Reasons

Copying the EVT startup per series scatters fixes and leads to missing vectors and CRT behaviour that does not match.
Splitting it into a shared reset and differences that come from data keeps constructors, data/bss initialisation, the
heap and the vector placement as one contract. The platform also does not depend on the EVT's directory layout and
redistribution terms.

The vector table is fixed at the start of flash because QingKe V2 cannot hold the low bits of `mtvec` and does not reach
a table placed elsewhere correctly. The same placement on every series also removes per-generation exceptions.
