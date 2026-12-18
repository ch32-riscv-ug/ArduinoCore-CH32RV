# ADR-0004: picolibc, compiler-rt, libc++ and GNU++17 by default

[日本語](0004-runtime-and-cxx.ja.md)

- Status: Accepted

## Decision

- The C library is picolibc, the runtime routines are compiler-rt, and C++ is libc++ (all in ch32rv-toolchain,
  ADR-0002). picolibc is built with the integer-only printf / scanf as the default
- C++ is GNU++17, with exceptions, RTTI and thread-safe statics off
- The printf family (`Serial.printf`, `printf`, `sprintf`, `snprintf` and so on), `Serial.print(float)`,
  `String(float)` and `dtostrf()` run on the core's formatter (`cores/arduino/ch32rv_format.c`). The `float` menu
  (shown as Floating Point) chooses double or float arithmetic and whether printf has `%f`. picolibc's floating-point
  printf / scanf stay available as choices
- `strftime()`, `mktime()`, `gmtime_r()`, `localtime_r()`, `tzset()` and some runtime routines (32-bit division, float
  and double conversion, `__clzsi2` / `__ctzsi2`) are the core's own, smaller than the C library's or compiler-rt's

The `float` values are the four combinations of double / float arithmetic with or without printf's `%f`
(`float_printf`, `float`, `double`, `double_printf`), and picolibc's `double_libc_printf`, `double_libc_scanf`,
`double_printf_scanf`, `float_printf_scanf` and `double_libc_printf_scanf`. `parseFloat`'s arithmetic (double /
integer / float) is a separate menu, `parsefloat` (`auto`, `int`, `float`, `double`), and any combination can be
chosen ([printf and floating point](../guide/printf-float.md)).

The defaults are `float_printf` (float arithmetic, printf with `%f`) and parseFloat `auto` (integer with float
arithmetic). A sketch that uses decimals does not pull in soft-double, and `%f` costs a few hundred bytes. On series
without an FPU, the float arithmetic for printing decimals is done as integer operations on the bits (the output is the
same). The menu lists the default first and the rest from the fewest parts linked.

## Reasons

The smallest targets have 16 KB of flash and 2 KB of RAM. With floating-point stdio as the default even a basic sketch
would not fit, so users choose only the conversions they need. picolibc is smaller than newlib-nano (double printf is
about 6 KB against newlib's about 21 KB), so even a 16 KB part can have floating point in either printf or scanf. The
sizes of GNU++11/14/17 do not really differ, and GNU++17 is chosen for compatibility with ArduinoCore-API and common
libraries.

The printf family runs on the core's formatter because the C library's formatting used 500-700 B of stack for one
printf (measured with newlib-nano), overrunning the default 512 B stack reservation. The core's formatter runs in
240-340 B of stack, and `Serial.print(float)` follows the `float` choice too (float arithmetic when float is chosen).
