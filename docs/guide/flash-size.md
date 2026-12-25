# Finding what uses flash

[日本語](flash-size.ja.md)

On small CH32 parts, one feature of the standard library can be larger than the sketch itself. Rather than avoiding APIs
by guesswork, find the cause from the ELF and the linker map. For rough figures on how much each menu setting and coding
style saves, see [Making sketches smaller](small-sketch.md).

## What tends to get large

- `Serial.print(double)` pulls in software floating-point arithmetic
- printf's `%f` and `scanf("%f")` pull in the conversion code enabled in the Floating Point menu (`float`)
  ([printf and floating point](printf-float.md))
- Using both `printf` and `Serial.print` leaves two separate formatting implementations
- With `String` and dynamic allocation, RAM / heap limits can become the problem before flash does
- C++'s `<iostream>` and `<sstream>` add about 80 KB once they are used (about 110 KB on CH32H41x's V5F), so they do not
  fit a part with 64 KB of flash or less. Including them alone adds nothing. `std::cout` goes where `printf()` goes
  (standard output: `Serial` and so on)

The default (`float_printf`) computes in float and prints printf's `%f`. `Serial.print(float)` and printf's `%f` use the
same fixed-point code. Soft-float subtraction is done with addition, so using both costs only one addition.

## Building with the artifacts kept

```sh
arduino-cli compile \
  --fqbn ch32-riscv-ug:ch32rv:CH32V003:part=ANY \
  --build-path /tmp/ch32rv-build \
  <sketch>
```

`platform.txt` writes the ELF, map, hex and bin to `--build-path`.

Overview of all sections:

```sh
llvm-size -A /tmp/ch32rv-build/<sketch>.ino.elf
```

Largest symbols first:

```sh
llvm-nm --size-sort -S -r --radix=d \
  /tmp/ch32rv-build/<sketch>.ino.elf | head -30
```

The tools are in `bin/` of the ch32rv-toolchain the Boards Manager installed, or in `.tools/`.

## Reading the map file

The linker is lld. The map is a table with one item per line, and the columns are `VMA LMA Size Align Out In Symbol`.
A section line (such as `.text.<function name>`) shows the address it was placed at, its size (hex) and which object it
came from.

```text
     718      718      42e     2         .../libclang_rt.builtins.a(adddf3.c.obj):(.text.__adddf3)
     718      718      42e     1                 __adddf3
```

In this example (CH32V003, Floating Point set to Double, `Serial.println` of `analogRead(A1) * 0.25 + 1.5`), the double
addition `__adddf3` (0x42e = 1,070 B) comes from compiler-rt's software floating-point routines.

lld's `--why-extract` writes out which reference pulled in each library member.

```sh
arduino-cli compile ... --build-property "compiler.c.elf.extra_flags=-Wl,--why-extract=/tmp/why.txt" <sketch>
```

```text
reference                       extracted                                         symbol
.../<sketch>.ino.elf.lto.o      .../libclang_rt.builtins.a(adddf3.c.obj)          __adddf3
.../libclang_rt.builtins.a(muldf3.c.obj)  .../libclang_rt.builtins.a(muldi3.c.obj)  __muldi3
```

The first line shows that the sketch after LTO (`.lto.o`) called the double addition. As in the second line, one library
member can bring in another.

Sections removed by `--gc-sections` do not appear in the map. Cutting source that is not in the map does not make the final
binary smaller.

## What to cut first

1. If you do not need floating-point output, keep and print values as fixed-point integers
2. Settle on either `printf` or `Serial.print`
3. On parts with little RAM, also check the heap use of `String` and temporary buffers
4. Split sketches / libraries by API, so the boundaries let the linker remove unused code

`-Os`, `-ffunction-sections`, `-fdata-sections` and `--gc-sections` are the default. Adding them makes no difference.

`F()` and `PROGMEM` are AVR-compatibility macros. On CH32, string literals are in flash `.rodata` from the start, and adding
these does not move them to another address space.

For why this runtime was chosen, see [ADR-0004](../adr/0004-runtime-and-cxx.md).
