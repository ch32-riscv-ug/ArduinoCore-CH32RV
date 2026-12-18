# ADR-0002: The compiler is our own build of LLVM (ch32rv-toolchain)

[日本語](0002-toolchain-distribution.ja.md)

- Status: Accepted

## Decision

There is one toolchain: [ch32rv-toolchain](https://github.com/ch32-riscv-ug/ch32rv-toolchain). This organization's CI
builds a RISC-V-only clang and lld from upstream LLVM's official releases, puts picolibc, compiler-rt, libc++ and GDB in
the same archive, and ships it as a Board Manager tool. The adopted version and the per-host URLs and checksums are
defined by `tools/index/tools_ch32rv_toolchain.json`. GCC is not used, and there is no way to choose between GCC and
clang.

The only changes to LLVM are those in `patches/` (currently WCH's `WCH-Interrupt-fast` attribute).

## Reasons

- **Size:** clang's `-Oz` with LTO and WCH's XW (LLVM's Xwchc) made CH32V003 builds 3-22% smaller than GCC (xPack) at
  `-Os`. Upstream GCC does not know XW.
- **WCH features:** XW and an interrupt entry fitted to HPE (`WCH-Interrupt-fast`) are available. Upstream GCC has
  neither, and WCH's GCC is hard to track by source and host.
- **Distribution:** with the C library included, 48-64 MB per host (about 260 MB on Windows), about 1/8 of xPack's GCC
  (over 400 MB).
- **One path:** no per-compiler branches, no doubled tests, no menu.

The cost of building it ourselves (CI per host, LLVM updates, publishing the source of GDB and its dependencies) is
carried by this project. 32-bit Windows is not supported.
