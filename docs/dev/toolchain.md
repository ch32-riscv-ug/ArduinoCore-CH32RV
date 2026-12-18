# Toolchain

[日本語](toolchain.ja.md)

## Sources of truth

- Compiler / linker / binutils / libc / runtime / debugger: [ch32rv-toolchain](https://github.com/ch32-riscv-ug/ch32rv-toolchain)
  (clang and lld, LLVM's binutils equivalents, picolibc, compiler-rt, libc++, GDB)
- Per-host URLs, archive sizes, SHA-256: `tools/index/tools_ch32rv_toolchain.json`
- C/C++ options and link recipes: `platform.txt`
- Per-series ISA / ABI: the generator input of `boards.txt`

Versions and host counts are not copied here. To check what is adopted, read the machine-readable files above.

## Compiler requirements

- One distribution covers RV32E + ILP32E and the RV32I/M/A/F/C variants the target series need
- Archives for Linux, macOS and Windows can be fetched with pinned checksums
- The compiler is upstream LLVM. WCH-specific instructions (XW, LLVM's Xwchc) and attributes are used only when they
  are upstream (XW) or kept in ch32rv-toolchain's `patches/`
- The upstream sources and build metadata can be traced

CH32V002/V004/V005/V006/V007/M007 multiply with Zmmul and have no integer divide instruction. With `rv32emc` the
compiler emits `div` / `rem`, which are illegal instructions there, so these build with `rv32ec_zmmul_zicsr` /
`ilp32e`. This ISA choice is a requirement for running at all, not a performance choice.

XW (WCH's compressed instructions) is enabled only when every core of the series has it (`build.march_xw`). The only
series without it is CH32V103 (QingKe V3A). libc and the other libraries are also built with XW, and clang picks the
matching build from `-march` / `-mabi` (the toolchain's `lib/clang-runtimes/multilib.yaml`). V103 uses the rv32imac
build without XW.

## Runtime

libc is picolibc, the runtime routines are compiler-rt, and C++ is libc++ with GNU++17. Exceptions, RTTI and
thread-safe statics are off. picolibc's printf / scanf are built with the integer-only variant as the default. The
printf family runs on the core's formatter, and floating point (double / float, `%f`, picolibc's printf / scanf) is
chosen with the Floating Point menu (`float`) ([printf and floating point](../guide/printf-float.md)).

What picolibc leaves to the program (`stdin` / `stdout` / `stderr`, `sbrk`, `write`, `_exit`, and the time functions
`gettimeofday` / `times`) is defined by the core (`cores/arduino/ch32rv_stdio_file.c`, `ch32rv_sbrk.c`, `syscalls.c`).

Optimisation is chosen with the Optimize menu (`opt`). The default is `-Oz` with LTO.

When a float-to-integer conversion is out of range (undefined behaviour in C), series without an FPU give
compiler-rt's result and do not saturate to the maximum or minimum. Series with an FPU (V30x, X315, H41x float) saturate
in the instruction. The smaller choice is kept; the core does not make them agree.

The hosts are Linux (x86_64, arm64), macOS (Apple Silicon) and 64-bit Windows. 32-bit Windows and Intel Macs are not
supported.

The reasons in full are in [ADR-0002](../adr/0002-toolchain-distribution.md) and
[ADR-0004](../adr/0004-runtime-and-cxx.md).

### What was measured for these choices

- `-Oz` with LTO is the default for size: on CH32V003 it is 3-22 % smaller than GCC's `-Os`. `-Os` keeps more speed
  (the interrupt path on CH32L103 at 8 MHz is 40 µs against 55 µs with `-Oz`, for 8 % more flash). LTO cuts flash by
  9-24 % on X035 at the same speed.
- XW is missing only on V3A (V103) and V4A, as the QingKe processor manual's table says. With XW instructions V103 stops
  part-way through start-up (the other series run with the same result). On H417, clang emits no XW instructions when
  `-march` has B (Zba, Zbb, Zbs).
- libc is picolibc: every example links without workarounds, at about the same size as newlib-nano or smaller (1 KB
  smaller on V307's HttpsGet). malloc, strtol, strtod and ctype are small. LLVM libc lacked getenv and others, and C++
  would have had to move along with libc++.
- The core keeps its own time functions (1.3-9.4 KB smaller than picolibc's), division, number conversion and clz / ctz
  (all small). memcpy and friends use the core's versions for speed, and `random()` to avoid a name clash.
- arduino-cli passes .c files through the C++ command too when it searches for libraries. clang++ makes lwIP's
  `"%"U16_F` an error, so the C++ flags include `-Wno-reserved-user-defined-literal` (platform.txt).

## Using it outside the core

ch32rv-toolchain is a bare-metal toolchain that does not depend on the Arduino core. How to use it on its own (how the
libraries are chosen, the libraries to list when linking, what picolibc leaves to the program, the printf variants,
`WCH-Interrupt-fast`, GDB) is in the
[ch32rv-toolchain README](https://github.com/ch32-riscv-ug/ch32rv-toolchain#readme). It also ships libraries for
`-march` without XW, and lld as the default linker. The core uses the XW builds (only V103 uses rv32imac without XW).

## Update rules

A toolchain update changes the JSON, the package index dependency and the generated size baselines in the same change.
ch32rv-toolchain is built in CI from the upstream sources (LLVM, picolibc, GDB and its dependencies), and the release
carries the source archives of GDB and its dependencies (GPL / LGPL).
