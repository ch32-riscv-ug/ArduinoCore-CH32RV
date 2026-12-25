# printf and floating point

[日本語](printf-float.ja.md)

This page covers formatting with `Serial.printf()`, `printf()`, `sprintf()` / `snprintf()`, `Serial.print(float)`,
`String(float)` and `dtostrf()`, reading with `Serial.parseFloat()`, and time functions such as `strftime()`. Formatting
runs in the core (`cores/arduino/ch32rv_format.c`), and so does the arithmetic for reading
(`cores/arduino/internal/ch32rv_parse_float.h`). Floating-point handling is chosen with two menus, **Floating Point**
(`float`) and **parseFloat** (`parsefloat`). Any combination of their items can be chosen.

## The Floating Point menu

| Item id | Arithmetic | printf `%f` | scanf `%f` |
|---|---|---|---|
| **`float_printf` (default)** Float (32-bit) + printf %f | float | Core | None |
| `float` Float (32-bit) | float | Not printed (the format stays as is) | None |
| `double` Double (64-bit) | double | Not printed | None |
| `double_printf` Double (64-bit) + printf %f | double | Core | None |
| `double_libc_printf` Double (64-bit) + picolibc printf %f %e %g | double | picolibc | None |
| `double_libc_scanf` Double (64-bit) + picolibc scanf %f | double | Not printed | picolibc |
| `double_printf_scanf` Double (64-bit) + printf %f + picolibc scanf %f | double | Core | picolibc |
| `float_printf_scanf` Float (32-bit) + printf %f + picolibc scanf %f | float | Core | picolibc |
| `double_libc_printf_scanf` Double (64-bit) + picolibc printf/scanf %f %e %g | double | picolibc | picolibc |

scanf can be used even with the "None" items. It is the integer-only version (picolibc's default) and does not read `%f`.

## The parseFloat menu

The arithmetic of `Serial.parseFloat()` (see "parseFloat arithmetic" below).

| Item id | Arithmetic |
|---|---|
| **`auto` (default)** | Follows the arithmetic setting: integer with the Float items, double with the Double items |
| `int` | Integer |
| `float` | float |
| `double` | double |

- **Choices whose arithmetic is float** (`float`, `float_printf`, `float_printf_scanf`):
  - Decimal constants (such as `3.3`) are treated as float (`-fsingle-precision-constant`).
  - `Serial.print(float)`, `String(float)`, `dtostrf()` and `%f` also compute in float.
  - On series without an FPU (V00x, X035, L103 and so on), this float arithmetic is done as integer arithmetic on the bits
    of the float value. The rounding is the same as float arithmetic, so the output does not change by a single
    character. Soft-float is not pulled in just to print decimals.
  - The precision is the same as AVR Arduino (where double is 32 bits): about 7 significant digits.
  - When you need an exact double constant, write `(double)3.14159265358979L`. A cast without the `L` keeps float
    precision.
- **Choices whose arithmetic is double:** `Serial.print(float)`, `String(float)` and `dtostrf()` compute in double.
- **picolibc choices** (`double_libc_printf`, `double_libc_printf_scanf`): the printf family goes back to picolibc's
  formatting (the double version). `%e` and `%g` can be printed too. picolibc's floating-point formatting comes in, adding
  about 6 KB.
- **Choices without printf `%f`:** `%f` is printed as the format string (such as `%.2f`). No floating-point code is linked
  at all.

## The default and how to choose

### What sets the size

A sketch's size is set almost entirely by which of these parts come in (ch32rv-toolchain 23.1.5-2).

| Part | Contents | Size | When it comes in |
|---|---|---|---|
| soft-double | Functions doing double arithmetic in software (compiler-rt) | About 3.7 KB on V003 (addition 1,084 B, multiplication 874 B, division 1,244 B, comparison, conversion). Only the operations used | Using decimals with a Double choice (even just `* 3.3` or `print(float)`). Computing parseFloat in double. Using variables declared `double` |
| soft-float | Functions doing float arithmetic in software (compiler-rt) | Only the operations used (V30x, X3x5 and H41x have an FPU) | Computing with decimals with a Float choice (printing alone does not bring it in) |
| printf `%f` | The decimal handling inside printf | About 0.9–1.0 KB with Float, about 4.3–5.0 KB with Double (V003 / X035 / V307; this much even without using decimals) | Using printf with a choice that has `%f` |
| parseFloat integer arithmetic (`int`) | 64-bit division | 0.8 / 0.4 / 1.5 KB (V003 / X035 / V307), measured with GCC | Computing parseFloat as integers |

Conversion between float and double (`__extendsfdf2`, `__truncdfsf2`), counting leading and trailing zero bits
(`__clzsi2`, `__ctzsi2`) and 32-bit division (`ch32rv_div.S`, on V00x, which has no divide instruction) use the core's
versions. They are smaller than compiler-rt's (on rv32ec: 98 B and 190 B for the conversions against 210 B and 332 B, 78 B
for clz against 104 B, 146 B for the four divisions against 684 B) and give the same results (NaN is made the same shape as
the RISC-V instructions give). Subtraction is compiler-rt's (it just calls addition).

Measured on V003 while adding features.

| Sketch | `float_printf` (default) | `float` | `double` |
|---|---|---|---|
| Only `Serial.begin()` | 2056 | 2056 | 2056 |
| + an integer with `Serial.printf` | 4808 | 3788 | 3788 |
| + `Serial.println` of `analogRead() * 3.3 / 1023` | 6908 | 6472 | 8684 |
| + `Serial.printf("%.2f")` | 6924 | 6520 (prints `%.2f` as is) | 8924 (prints `%.2f` as is) |

### Why the default is `float_printf`

- **Sketches that use neither decimals nor printf** are the same size with every choice. To be smallest on V003, write
  sketches this way.
- **Sketches that use decimals** do not bring in soft-double (about 3.7 KB on V003) with Float. Adding `%f` costs only tens
  of bytes.
- **Only sketches that use printf without decimals lose** (+1.0 KB on V003, +0.9 KB on X035, +1.0 KB on V307). On a 16 KB
  part printf is already a luxury, so being able to write `%f` too was judged less confusing.
  - To leave it out, choose the `Float (32-bit)` choice (`float`).
- **When you need Double**, choose `double` or `double_printf`: for GPS latitude and longitude (float gives an error of about
  0.5 m) or for adding small values tens of thousands of times. The same goes when you want the same results as ARM or
  ESP32 Arduino.

### Order

Both menus put the default first. The rest of Floating Point is in order of fewest parts brought in.

1. `float_printf` (default)
2. `float` (soft-float only)
3. `double` (soft-double when decimals are used)
4. `double_printf` (soft-double when printf is used)
5. picolibc's `double_libc_printf`, `double_libc_scanf`, `double_printf_scanf`, `float_printf_scanf`,
   `double_libc_printf_scanf` (+5–9 KB)

The sizes of the picolibc items are the increase over `double` for a sketch that uses `sscanf("%f")` and
`snprintf("%f %e %g")` once each. On X035: `double_libc_printf` +5.8 KB, `double_libc_scanf` +5.0 KB, `double_printf_scanf`
+9.3 KB, `float_printf_scanf` +5.9 KB, `double_libc_printf_scanf` +9.3 KB. V003 and V307 are within 1 KB of these; on V003
(16 KB), `double_printf_scanf` came to 16,328 B and `double_libc_printf_scanf` overflowed by 16 B.

### Measured sizes (whole-sketch flash, ch32rv-toolchain 23.1.5-2)

| Sketch | Series | `double` | `double_printf` | `float` | `float_printf` |
|---|---|---|---|---|---|
| An integer with `Serial.printf` | V003 | 4036 | 9000 | 4036 | 5052 |
| | X035 | 4192 | 8496 | 4192 | 5088 |
| | V307 | 5024 | 9364 | 5024 | 5980 |
| An analog value as float with `Serial.print` | V003 | 7164 | 7164 | 4852 | 4852 |
| | X035 | 6880 | 6880 | 4800 | 4800 |
| | V307 | 6288 | 6288 | 3820 | 3820 |
| An integer with `printf()` | V003 | 4088 | 9020 | 4088 | 5124 |
| An integer with `snprintf` | V003 | 4196 | 9124 | 4196 | 5212 |
| `String(float)` | V003 | 7068 | 7068 | 4852 | 4852 |
| | X035 | 7144 | 7144 | 5140 | 5140 |

- **The cost of enabling `%f`:** if printf's formatting contains `%f` handling, the floating-point arithmetic is linked even
  if you never write `%f`.
  - With double: about 4.3–5.0 KB
  - With float: about 0.9–1.0 KB (because float arithmetic is done with integers). About the same on V307, which has a
    single-precision FPU
- If the sketch already prints floating-point values, that code is already there, so the increase is a few hundred bytes.
- **A sketch that prints decimals is about 2.1–2.5 KB smaller with float** (V003, X035, V307).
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

### Size (whole sketch)

| Sketch (Floating Point + parseFloat) | Series | `double`+`double` | `double`+`int` | `double`+`float` | `float`+`double` | `float`+`int` | `float`+`float` |
|---|---|---|---|---|---|---|---|
| `Serial.println(v, 6)` of the `parseFloat` value | V003 | 11148 | 13352 | 12588 | 8104 | 6476 | 5732 |
| | X035 | 11132 | 12888 | 12500 | 8272 | 6396 | 6036 |
| | V307 | 16948 | 16992 | 15788 | 11816 | 5320 | 3872 |
| The `parseFloat` value times 1000, printed as an integer | V003 | 8240 | 5836 | 5076 | 8240 | 5836 | 5076 |
| | X035 | 8412 | 5740 | 5376 | 8412 | 5740 | 5376 |
| | V307 | 11552 | 5056 | 3596 | 11552 | 5056 | 3596 |

- **For sketches that already have double arithmetic** (those that print float with a Double choice), `double` is the
  smallest.
- **Otherwise**, `int` and `float` are 1.6–11 KB smaller.

## Formats printf handles

What the core's formatting handles (all choices except picolibc's).

- **Conversions:** `d i u o x X c s p %`, `%f %F` (when enabled in the menu)
- **Flags:** `-` `0` `+` space `#`
- **Width and precision:** a number or `*`
  - Precision is the minimum number of digits for integers (`%.5d` → `00042`), the maximum number of characters for strings
    (`%.3s`), and the number of digits after the decimal point for `%f`.
- **Length:** `hh h l ll j z t`
  - 64-bit conversions such as `%lld`, `%llu` and `%llx` are printed 16 bits at a time with 32-bit division, without the
    runtime's 64-bit division. Sketches that use printf grow by about 50 B on V003 (about 25 B on X035) even if they never
    use them.
  - In exchange, printf's numbers take four divisions per digit. `Serial.print(int)` is separate code and does not change.

What it cannot print (`%e %g %a`, `%n`, and a `long double`: `%Lf`) is output **as the format string**. Nothing is silently dropped, and the following
arguments do not shift.

### Differences from C's printf

- **Rounding of `%f`:** as with `Serial.print(double)`, 0.5 of the last digit is added and the rest truncated. For exact
  halves (`123456.78125` to 4 digits), C rounds to even and gives `.7812`; this core gives `.7813`.
- **Values that are too large:** above an absolute value of 4294967040 it prints `ovf` (the same as `Serial.print`).
- **`nan` and `inf`:** `%f` prints `nan`, `inf` and `-inf`. `Serial.print` prints unsigned `nan` and `inf` as before.
- **printf called from inside picolibc:** when a picolibc function calls `snprintf` or the like, the core's definition is
  found first, so it runs with the core's formatting.
  - The core's names and picolibc's names do not clash and fail to link.
  - `strftime()` is in the core (next section).

### Stack and how output is written

- **Stack:** one printf uses 240–340 B.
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

Use them as in standard C. There are only two differences from newlib.

- **`%s`, `%z` and `%Z` in `strftime()`:** they do not call `tzset()`. They use the time zone last read by `tzset()`,
  `configTzTime()` or `localtime_r()`. A TZ changed only with `setenv("TZ", ...)` is used after the next `tzset()`.
- **`strftime()` with size 0:** it writes nothing and returns 0 (newlib wrote outside the given buffer).

`tzset()` remembers a hash (32 bits) of the TZ string it last read and does not read it again if it is the same (newlib took
a copy on the heap and compared).

`gmtime_r()`, like newlib, counts days in 32 bits. Beyond about 5.8 million years from the epoch, the day count wraps.
