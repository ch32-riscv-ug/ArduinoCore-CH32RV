# How printf and floating point are built

[日本語](printf-float-internals.ja.md)

How to use them and which menu item to choose is in [printf and floating point](../guide/printf-float.md). This page has the size of each part, why the defaults are what they are, and the measurements per series.

Formatting is `cores/arduino/ch32rv_format.c`, and parseFloat's arithmetic `cores/arduino/internal/ch32rv_parse_float.h`.

- The items whose arithmetic is float are built with `-fsingle-precision-constant`.
- On series without an FPU, the arithmetic for printing decimals is integer arithmetic on the bits of the float value. It rounds as float arithmetic does, so not one character of the output differs.
- With picolibc's printf items (`double_libc_printf`, `double_libc_printf_scanf`), the printf family goes back to picolibc's formatting.
- scanf in the items without `%f` is picolibc's integer-only version.

## What sets the size

A sketch's size is set almost entirely by which of these parts come in (ch32rv-toolchain 23.1.8-3).

| Part | Contents | Size | When it comes in |
|---|---|---|---|
| soft-double | Functions doing double arithmetic in software (compiler-rt) | About 4 KB on V003 with all of them (addition 1,148 B, multiplication 950 B, division 1,382 B, comparison, conversion). Only the operations used | Using decimals with a Double choice (even just `* 3.3` or `print(float)`). Computing parseFloat in double. Using variables declared `double` |
| soft-float | Functions doing float arithmetic in software (compiler-rt) | Only the operations used (V30x, X3x5 and H41x have an FPU) | Computing with decimals with a Float choice (printing alone does not bring it in) |
| printf `%f` | The decimal handling inside printf | About 0.9–1.0 KB with Float, about 4.2–4.8 KB with Double (V003 / X035 / V307; this much even without using decimals) | Using printf with a choice that has `%f` |
| parseFloat integer arithmetic (`int`) | 64-bit division | 0.1 / 0.1 / 0.7 KB more than the `float` arithmetic (V003 / X035 / V307) | Computing parseFloat as integers |

Conversion between float and double (`__extendsfdf2`, `__truncdfsf2`), counting leading and trailing zero bits
(`__clzsi2`, `__ctzsi2`) and 32-bit division (`ch32rv_div.S`, on V00x, which has no divide instruction) use the core's
versions. They are smaller than compiler-rt's (on rv32ec: 98 B and 190 B for the conversions against 210 B and 332 B, 78 B
for clz against 104 B, 146 B for the four divisions against 684 B) and give the same results (NaN is made the same shape as
the RISC-V instructions give). Subtraction is compiler-rt's (it just calls addition).

## Why the default is `float_printf`

- **Sketches that use neither decimals nor printf** are the same size with every choice. To be smallest on V003, write
  sketches this way.
- **Sketches that use decimals** do not bring in soft-double (up to about 4 KB on V003) with Float. Adding `%f` costs only tens
  of bytes.
- **Only sketches that use printf without decimals lose** (+1.0 KB on V003, +0.9 KB on X035, +1.0 KB on V307). On a 16 KB
  part printf is already a luxury, so being able to write `%f` too was judged less confusing.
  - To leave it out, choose the `Float (32-bit)` choice (`float`).
- **When you need Double**, choose `double` or `double_printf`: for GPS latitude and longitude (float gives an error of about
  0.5 m) or for adding small values tens of thousands of times. The same goes when you want the same results as ARM or
  ESP32 Arduino.

## Order

Both menus put the default first. The rest of Floating Point is in order of fewest parts brought in.

1. `float_printf` (default)
2. `float` (soft-float only)
3. `double` (soft-double when decimals are used)
4. `double_printf` (soft-double when printf is used)
5. picolibc's `double_libc_printf`, `double_libc_scanf`, `double_printf_scanf`, `float_printf_scanf`,
   `double_libc_printf_scanf` (+5–11 KB)

The sizes of the picolibc items are the increase over `double` for a sketch that uses `sscanf("%f")` and
`snprintf("%f %e %g")` once each.

| Item | X035 | V003 |
| --- | ---: | ---: |
| `double_libc_printf` | +5.8 KB | +6.7 KB |
| `double_libc_scanf` | +5.0 KB | +5.8 KB |
| `double_printf_scanf` | +9.1 KB | +10.4 KB |
| `float_printf_scanf` | +5.9 KB | +6.9 KB |
| `double_libc_printf_scanf` | +9.2 KB | +10.7 KB |

On V003 (16,384 B) this sketch alone takes 16,088 B with `double_printf_scanf` and 16,296 B with
`double_libc_printf_scanf`.

## Measured sizes (whole-sketch flash, ch32rv-toolchain 23.1.8-3)

| Sketch | Series | `double` | `double_printf` | `float` | `float_printf` |
|---|---|---|---|---|---|
| An integer with `Serial.printf` | V003 | 3704 | 8536 | 3704 | 4728 |
| | X035 | 4168 | 8360 | 4168 | 5096 |
| | V307 | 4888 | 9112 | 4888 | 5832 |
| An analog value as float with `Serial.print` | V003 | 6984 | 6984 | 4760 | 4760 |
| | X035 | 7048 | 7048 | 5000 | 5000 |
| | V307 | 6344 | 6344 | 3912 | 3912 |
| An integer with `printf()` | V003 | 3752 | 8552 | 3752 | 4808 |
| An integer with `snprintf` | V003 | 3864 | 8648 | 3864 | 4888 |
| `String(float)` | V003 | 7688 | 7688 | 5432 | 5432 |
| | X035 | 8024 | 8024 | 5944 | 5944 |

- **The cost of enabling `%f`:** if printf's formatting contains `%f` handling, the floating-point arithmetic is linked even
  if you never write `%f`.
  - With double: about 4.2–4.8 KB
  - With float: about 0.9–1.0 KB (because float arithmetic is done with integers). About the same on V307, which has a
    single-precision FPU
- If the sketch already prints floating-point values, that code is already there, so the increase is a few hundred bytes.
- **A sketch that prints decimals is about 2.0–2.4 KB smaller with float** (V003, X035, V307).
- **Making only one of the constants and `printFloat` float makes things larger instead** (both float and double code come
  in). That is why the menu switches them together.

## parseFloat arithmetic

`Stream::parseFloat()`, as in `Serial.parseFloat()`, builds a float from the digits it reads. The parseFloat menu chooses
one of three ways to compute it (the default `auto` is `int` with the Float items and `double` with the Double items). It is
a choice between correctness and size.

| parseFloat | Result | What it pulls in |
|---|---|---|
| `double` | The nearest float for every input (the same as upstream Arduino) | double arithmetic |
| `int` Integer | The nearest float for inputs of up to 11 significant digits | 64-bit integer division |
| `float` | For about 1 input in 8, the last bit is off | float arithmetic only |

- With `int`, an input of 12 digits or more is off by one bit only when the value lies within finer than the 11th digit of
  the exact midpoint between two floats.
- Every choice uses double's `0.1`.

### Size (whole sketch, ch32rv-toolchain 23.1.8-3)

| Sketch (Floating Point + parseFloat) | Series | `double`+`double` | `double`+`int` | `double`+`float` | `float`+`double` | `float`+`int` | `float`+`float` |
|---|---|---|---|---|---|---|---|
| `Serial.println(v, 6)` of the `parseFloat` value | V003 | 6184 | 7528 | 7576 | 6056 | 5208 | 5112 |
| | X035 | 6376 | 7496 | 7592 | 6248 | 5416 | 5336 |
| | V307 | 7144 | 7544 | 6968 | 6792 | 5160 | 4424 |
| The `parseFloat` value times 1000, printed as an integer | V003 | 5992 | 4552 | 4456 | 5992 | 4552 | 4456 |
| | X035 | 6152 | 4744 | 4696 | 6152 | 4744 | 4696 |
| | V307 | 6296 | 4664 | 3960 | 6296 | 4664 | 3960 |

- **For sketches that already have double arithmetic** (those that print float with a Double choice), `double` is the
  smallest on chips without an FPU.
- **Otherwise**, `int` and `float` are 0.8–2.4 KB smaller.

## How printf works

- 64-bit conversions such as `%lld`, `%llu` and `%llx` are printed 16 bits at a time with 32-bit division, without the
    runtime's 64-bit division. Sketches that use printf grow by about 50 B on V003 (about 25 B on X035) even if they never
    use them.
- In exchange, printf's numbers take four divisions per digit. `Serial.print(int)` is separate code and does not change.
- **printf called from inside picolibc:** when a picolibc function calls `snprintf` or the like, the core's definition is
  found first, so it runs with the core's formatting.
  - The core's names and picolibc's names do not clash and fail to link.
- **How output is written:** it writes to the destination a little at a time, without building the line in a temporary
  buffer. It does not use the heap either.
- **`printf()`, `puts()`, `putchar()`:** they write straight to the standard output's destination (such as `Serial`)
  without going through picolibc's FILE.
  - Mixing these three keeps the order.
  - Writing to `stdout` with `fputs()`, `fwrite()` or `fprintf()` goes through picolibc's FILE, but it has no buffer and
    writes each character at once, so mixing them does not change the order (`cores/arduino/ch32rv_stdio_file.c`).
- **With the picolibc choices**, the printf family goes back to picolibc's.

## Time functions

`strftime()`, `gmtime_r()`, `gmtime()`, `localtime_r()`, `localtime()` and `tzset()` are the core's
(`cores/arduino/ch32rv_strftime.c`, `ch32rv_gmtime.c`, `ch32rv_localtime.c`, `ch32rv_tzset.c`). `mktime()` is the core's
too (`ch32rv_mktime.c`). The characters printed and the results are the same as newlib 4.5. `time()`, `ctime()` and the
like are picolibc's.

Compared with picolibc's, the core's are all smaller (flash, ch32rv-toolchain 23.1.5-2).

| Sketch (Float + printf %f) | Series | picolibc | Core |
|---|---|---|---|
| `Serial.print` of the result of `gmtime_r()` | V003 | 5160 | 3876 |
| | X035 | 4976 | 3684 |
| `gmtime_r()` and `strftime("%F %T %s")` | V003 | Does not fit (4.2 KB over) | 10684 |
| | X035 | 19552 | 10176 |
| `setenv("TZ")`, `tzset()`, `localtime_r()`, `strftime("%F %T %Z %z")` | V003 | Does not fit (5.8 KB over) | 14672 |
| | X035 | 21156 | 14120 |
| `mktime()` | V003 | 9148 | 6516 |

There are only two differences from newlib.

- **`%s`, `%z` and `%Z` in `strftime()`:** they do not call `tzset()`. They use the time zone last read by `tzset()`,
  `configTzTime()` or `localtime_r()`. A TZ changed only with `setenv("TZ", ...)` is used after the next `tzset()`.
- **`strftime()` with size 0:** it writes nothing and returns 0 (newlib wrote outside the given buffer).

`tzset()` remembers a hash (32 bits) of the TZ string it last read and does not read it again if it is the same (newlib took
a copy on the heap and compared).

`gmtime_r()`, like newlib, counts days in 32 bits. Beyond about 5.8 million years from the epoch, the day count wraps.
