# Size compared with ch32fun

[日本語](size-vs-ch32fun.ja.md)

The yardstick for "light enough that nobody flees to ch32fun" (a reason in [ADR-0016](../adr/0016-execution-model.md)).
Compatibility is not a goal. What is checked is whether the gap stays small enough that someone coming from Arduino does
not think "it's heavy, let's use ch32fun".

## How it is measured

- ch32fun is cnlohr/ch32fun at a800cbd: `examples/blink`, and an empty `main()` with only `SystemInit()`.
  `make TARGET_MCU=<MCU> PREFIX=riscv-none-elf <name>.elf`, built with the upstream GCC ch32fun recommends
  (xPack GCC 14.3.0-1).
- This core builds Arduino sketches with the same behaviour using the default menus: empty `setup()` / `loop()`, and a
  Blink that toggles the same 4 pins (PD0, PD4, PD6, PC0) every 250 ms. The tools are ch32rv-toolchain 23.1.8-1 (clang,
  `-Oz`, LTO).
- Flash is the sum of `.vector`, `.text`, `.rodata` and `.data`; RAM is the sum of `.data` and `.bss`. The stack
  reservation is not included.

| | ch32fun | This core | Difference |
|---|---:|---:|---:|
| Empty, CH32V003 | 544 B / 0 B | 812 B / 16 B | +268 B / +16 B |
| Empty, CH32X035 | 572 B / 0 B | 836 B / 16 B | +264 B / +16 B |
| Blink (4 pins), CH32V003 | 692 B / 0 B | 1064 B / 16 B | +372 B / +16 B |

Against V003's 16 KB, Blink's difference is 2.3 %.

## What the difference is (empty sketch, CH32V003)

| Part | Size | Contents |
|---|---:|---|
| Interrupt table (`.vector`) | 156 B | Entries for every interrupt of the chip |
| Start-up (`handle_reset`) | about 170 B | Copying `.data`, clearing `.bss`, C++ constructors |
| `SystemInit()` | 258 B | Returns RCC to a known state, and raises the flash wait states before changing the clock dividers (lowers them afterwards) |
| `SysTick_Handler` | 186 B | The 1 ms interrupt for `millis()`. Catches up the ms an interrupt was late, and redoes `SystemInit()` when a debugger has rewritten the clock |
| `main` | 34 B | Calls `setup()` and `loop()` |
| RAM | 16 B | The `millis()` count, SysTick's reference value, the tick hook, the `SystemInit()` mark |

ch32fun's `Delay_Ms()` only spins the CPU and keeps no time, and `funDigitalWrite()` is a macro writing the register
directly. The 252 B added by Blink are `pinMode()` / `digitalWrite()`, which look up port and bit from the pin number and
check the range, and `delay()`, which waits on `millis()`.

All of it is the Arduino API (`millis()`, pin numbers, C++) or recovery when a debugger attaches, not a fixed cost of
unused features. The system registration mechanism (ADR-0016), CH32RVSyncKit and CH32RVTaskKit add nothing to these
numbers when unused.
