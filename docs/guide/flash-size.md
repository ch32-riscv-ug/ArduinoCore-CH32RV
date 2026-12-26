# Finding what uses flash

[日本語](flash-size.ja.md)

How to find, from the build's output, why a sketch became large. What each setting and way of writing saves is in [Making sketches smaller](small-sketch.md). Try those settings first, and come here when that is not enough.

## What tends to get large

- **Computing decimals in double.** The arithmetic takes up to about 3.7 KB ([printf and floating point](printf-float.md)).
- **Using both `printf()` and `Serial.print()`.** Two sets of formatting code come in. Keep to one.
- **C++'s `<iostream>` and `<sstream>`.** They add about 80 KB once used (about 110 KB on H41x's V5F), and do not fit a chip with 64 KB of flash or less.
- **Communication functions you do not use.** Declaring a library's object and calling `begin()` brings in all of that function.

With `String`, RAM usually runs out before flash does.

`F()` and `PROGMEM` do no harm, but change nothing: on CH32, strings are in flash from the start and use no RAM.

## 1. Keep the build's output

```sh
arduino-cli compile \
  --fqbn ch32-riscv-ug:ch32rv:CH32V003:part=ANY \
  --build-path /tmp/ch32rv-build \
  <sketch>
```

This leaves `<sketch>.ino.elf` and `<sketch>.ino.map` in `/tmp/ch32rv-build`.

`llvm-size` and `llvm-nm` below are in the toolchain the board manager installed (on Linux, `~/.arduino15/packages/ch32-riscv-ug/tools/ch32rv-toolchain/<version>/bin/`).

## 2. See what is large

The totals:

```sh
llvm-size -A /tmp/ch32rv-build/<sketch>.ino.elf
```

`.text` is functions, `.rodata` strings and tables, `.data` and `.bss` variables (RAM).

The largest functions and variables first:

```sh
llvm-nm --size-sort -S -r --radix=d /tmp/ch32rv-build/<sketch>.ino.elf | head -30
```

A name you do not know is usually one of these.

| Name | What it is |
|---|---|
| `__adddf3`, `__muldf3`, `__divdf3` | double addition, multiplication, division |
| `__addsf3`, `__mulsf3`, `__divsf3` | float addition, multiplication, division (chips without an FPU) |
| `__udivdi3`, `__divdi3` | 64-bit division |
| `ch32rv_vformat` and others starting with `ch32rv_` | the core (this one is the formatting of `printf()`) |
| `malloc`, `free` | `String`, `new`, and memory taken by libraries |

## 3. See why it came in

Let the linker write down what called for each part.

```sh
arduino-cli compile --fqbn … --build-path /tmp/ch32rv-build \
  --build-property "compiler.c.elf.extra_flags=-Wl,--why-extract=/tmp/why.txt" <sketch>
```

```text
reference                       extracted                                         symbol
.../<sketch>.ino.elf.lto.o      .../libclang_rt.builtins.a(adddf3.c.obj)          __adddf3
```

This line says the sketch (`.lto.o`) used double addition. Look for a variable declared `double`, or a constant with an `L`, among the decimals.

The map file is a table of addresses, sizes (hexadecimal) and where each piece came from. What was dropped as unused is not in it, so removing something that is not in the map makes nothing smaller.

## 4. Make it smaller

1. Keep all decimals in float. If you only print them, hold them as integers and print the point yourself.
2. Keep to `printf()` or to `Serial.print()`.
3. Remove declarations of libraries you do not use.
4. Try the menu settings in [Making sketches smaller](small-sketch.md).

There is no need to add `-Os`, `--gc-sections` or the like. The default settings already give a smaller result.
