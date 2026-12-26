# printf and floating point

[日本語](printf-float.ja.md)

Using decimals and `printf()`, what they cost on small chips, and which menu item to choose.

## In short

- `Serial.print(1.5)`, `Serial.printf("%.2f", v)` and `Serial.parseFloat()` work with the defaults.
- **By default decimals are computed in float (about 7 significant digits).** Only variables declared `double` are double. That is the precision of AVR Arduino; on most CH32 series, double makes a sketch several KB larger.
- To change it, use Tools → Floating Point.

| What you want | Floating Point |
|---|---|
| The usual case | Float, printf %f (default) |
| No decimals, `printf()` for integers only, and every KB counts | Float |
| GPS latitude and longitude, adding small values tens of thousands of times, the same results as ESP32 | Double, printf %f |
| Printing with `%e` or `%g` | Double, libc printf %f %e %g |
| Reading decimals with `sscanf("%f")` | An item with "libc scanf %f". `Serial.parseFloat()` is smaller if it does the job |

## The Floating Point menu

| Item id | Arithmetic | printf `%f` | scanf `%f` |
|---|---|---|---|
| **`float_printf` (default)** | float | printed | not read |
| `float` | float | not printed | not read |
| `double` | double | not printed | not read |
| `double_printf` | double | printed | not read |
| `double_libc_printf` | double | printed, `%e` and `%g` too | not read |
| `double_libc_scanf` | double | not printed | read |
| `double_printf_scanf` | double | printed | read |
| `float_printf_scanf` | float | printed | read |
| `double_libc_printf_scanf` | double | printed, `%e` and `%g` too | read |

- With a "not printed" item, `%.2f` comes out as the characters `%.2f`.
- `Serial.print(float)`, `String(float)` and `dtostrf()` work with every item.
- Items with "libc" add 5 to 9 KB. On V003 (16 KB) they may not fit.

### When the arithmetic is float

- Constants such as `3.3` are float too. Where you need an exact double, write it with an `L`: `(double)3.14159265358979L`.
- Arithmetic on variables declared `double` stays double. Using it adds up to about 3.7 KB on V003.
- Printing decimals alone does not bring in the arithmetic.

## The parseFloat menu

How `Serial.parseFloat()` makes a float from the digits it reads. The default `auto` is fine for most sketches.

| Item id | Accuracy | Size |
|---|---|---|
| **`auto` (default)** | As `int` with the Float items, as `double` with the Double items | |
| `int` | The nearest float for numbers of up to 11 digits | in between |
| `float` | The last bit is off about 1 time in 8 | smallest |
| `double` | Always the nearest float | large in a sketch that does not use double |

## Formats printf takes

| | What works |
|---|---|
| Conversions | `d i u o x X c s p %`, and `%f %F` with the items that print it |
| Flags | `-` `0` `+` space `#` |
| Width and precision | A number or `*`. `%.5d` fills with zeros to 5 digits, `%.3s` prints up to 3 characters, `%.2f` gives 2 decimals |
| Length | `hh h l ll j z t`. 64-bit values such as `%lld` are printed too |

- `%e`, `%g`, `%a`, `%n` and `%Lf` come out as the characters you wrote. The arguments after them do not shift.
- `Serial.printf()` has no length limit: a line is sent a little at a time, without being built first.
- `printf()`, `puts()`, `putchar()` and `std::cout` go to `Serial`. Call `setDebugOutput(true)` on another object to send them there.
- One `printf()` uses 240 to 340 bytes of stack.

### Differences from C's printf

- **Rounding of exact halves:** this core rounds up. `123456.78125` with `%.4f` gives `.7812` in C and `.7813` here.
- **Values that are too large:** decimals beyond ±4294967040 are printed as `ovf`, as with `Serial.print()`.

## Time functions

`time()`, `localtime()`, `gmtime()`, `mktime()` and `strftime()` work as in standard C. Setting the clock is described in [Low power and time](low-power-and-time.md).

- After changing the time zone with `setenv("TZ", ...)`, call `tzset()`. `configTzTime()` does it for you.

## How much it takes

Flash in bytes on V003 as features are added.

| Sketch | `float_printf` (default) | `float` | `double` |
|---|---|---|---|
| Only `Serial.begin()` | 2056 | 2056 | 2056 |
| + an integer with `Serial.printf()` | 4808 | 3788 | 3788 |
| + `Serial.println()` of `analogRead() * 3.3 / 1023` | 6908 | 6472 | 8684 |
| + `Serial.printf("%.2f")` | 6924 | 6520 (prints `%.2f` as is) | 8924 (prints `%.2f` as is) |

`printf()` itself takes about 1.7 KB, so use `Serial.print()` to be smallest. Other ways are in [Making sketches smaller](small-sketch.md), and
how it is built and measured per series in [How printf and floating point are built](../dev/printf-float-internals.md).
