# printf and floating point checks

[日本語](printf-float-checks.ja.md)

What was checked of the formatting, parsing and time functions in [printf and floating point](../../docs/guide/printf-float.md).

- **PC tests** (`tests/unit/test_core_format.py`): for each of the 6 menu combinations (for Float, both the integer path and the float path), the output was compared with the PC's `snprintf` (380-500 cases).
- **Doing the float arithmetic with integers:** compared on the PC with the original path that computes in float.
  - 2 million random values × 0-12 digits × 4 formats (104 million cases): all equal
  - every float bit pattern (about 4.3 billion) printed with 2 and 6 digits: all equal
  - on V003, X035 and V307 hardware, the hash of 60,000 outputs equals the PC's
- **Time functions:** newlib 4.5's sources (`strftime.c`, `gmtime_r.c`, `tzset_r.c`) were compiled on the PC and compared with the core's.
  - `strftime()`: 30 million random dates and formats (every conversion, `0` `+` and widths, `E` `O`, output sizes): all equal. `tests/unit/test_core_strftime.py` keeps newlib's output as a table
  - `gmtime_r()`: 30 million cases all equal. The test compares 3 million with the PC's `gmtime_r()`
  - `tzset()`: 3 million TZ strings including broken ones, equal down to names, offsets and DST rules. The test keeps 47 of them as a table
  - on X035 hardware, the hash of 9,000 outputs of `gmtime_r()`, `localtime_r()` and `strftime()` for TZs with DST (CET, AEST) and JST equals newlib's. V003 gives the same hash
- **`%lld`:** compared with the PC's `snprintf` on edge values and 2,000 random ones.
- **parseFloat PC tests** (`tests/unit/test_core_parse_float.py`): for each of the 3 arithmetic paths, 300,000 inputs compared with the PC's `strtof`.
  - `double`: all equal
  - `int`: 3 inputs of 12 or more digits are 1 bit off
  - `float`: about 15 % are 1 bit off (none by 2 bits or more)
- **Hardware:** checked on V003, X035 and V307.
  - With the Double choice, `Serial.print`, `String(float)` and `dtostrf()` give the same output, character for character, as before the core's own formatting replaced them.
  - With the Float choice, the output is the same on the 3 series.
  - `snprintf` truncation and return values, and the order of `printf()` and `puts()`, were checked.
  - 30 `parseFloat` inputs went through `double`, `int` and `float` on each of the 3 series; the float bits all equal the same computation on the PC.
