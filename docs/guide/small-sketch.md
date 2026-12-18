# Making sketches smaller

[日本語](small-sketch.ja.md)

How to choose settings so a sketch fits on a 16 KB chip such as CH32V003. The effects are listed with numbers, in the order
Tools menu settings, output routes and coding style. For the steps to find what made a sketch large, see
[Finding what uses flash](flash-size.md).

The numbers are flash / RAM bytes measured with ch32rv-toolchain 23.1.6-1 (the sum of `.text`, `.data` and so on from
`llvm-size -A`, excluding the interrupt vector that every sketch has (`.vector`, 156 B on V003);
[the comparison with ch32fun](../dev/size-vs-ch32fun.ja.md) (Japanese) includes it). They vary with the series and with what other
code is combined, so use them as rough figures.

## Size when you do nothing

| Sketch | V003 | X035 |
|---|---|---|
| Empty `setup()` / `loop()` | 480 / 8 | 504 / 12 |
| Blink (`pinMode()`, `digitalWrite()`, `delay()`) | 592 / 8 | 684 / 16 |
| Print a number with `Serial.print()` | 1780 / 188 | 2356 / 212 |

## Tools menu

### Optimize

The default "Small (-Oz) with LTO" is the smallest in almost every case.

| Example | Default (-Oz, LTO) | -msave-restore | -Os | No LTO |
|---|---|---|---|---|
| SerialPacketReceiver (V003) | 2580 | 2596 (+0.6 %) | 3028 (+17 %) | 6324 (2.5×) |
| I2CScanner (V003) | 5180 | 5124 (−1.1 %) | 5796 (+12 %) | 11088 (2.1×) |
| ButtonKeyboard (X035) | 19020 | 18588 (−2.3 %) | 22300 (+17 %) | 26328 (1.4×) |
| ButtonKeyboard (V203) | 19500 | 19004 (−2.5 %) | 22204 (+14 %) | 27548 (1.4×) |

- **-msave-restore** ("Smallest for large sketches"): moves the register saves on function entry and exit into shared
  routines. From about 5 KB it is 1–2.5 % smaller, but function calls get slower, and sketches under 3 KB get slightly
  larger instead. It is something to try when a sketch is just short of fitting.
- **-Os / -O2 / -O3**: larger, for speed.
- **No LTO**: unused parts cannot be dropped, so the size grows a lot. It is not a choice for making things smaller.
  The LTO choices also drop virtual functions that nothing calls (`-fvirtual-function-elimination`). Even when you use
  `Serial`, `end()` or `peek()` are not included if you do not call them. Every choice merges functions with identical
  contents into one (`--icf=safe` at link time).

### Floating Point and parseFloat

The default is "Float (32-bit) + printf %f". The size of `Serial.print(float)` changes a lot between Float and Double in
this menu.

| Sketch | Float, no %f | Float + %f (default) | Double + %f |
|---|---|---|---|
| `Serial.println(v, 2)` (V003) | 3348 | 3348 | 5940 |
| `Serial.printf("%.2f\n", v)` (V003) | 4196 (%f is not printed) | 5220 | 9012 |

- `Serial.print(float)` does not change with or without %f (it uses the core's fixed-point code). Double pulls in all of the
  double arithmetic, adding about 2.6 KB.
- If you do not use printf's `%f`, "Float (32-bit)" (no %f) saves about 1 KB of printf code.
- If you use `Stream::parseFloat()`, "Float" in the parseFloat menu is the smallest (once in 8 times the last digit is off
  by one).

### Pin assignment (USART, I2C, SPI)

If you use no peripheral of a kind, leaving it at Auto costs nothing. Once you use one, the other Auto instances keep their
tables as targets for `setPins()` and `begin()` with pins. Setting the ones you do not use to "Disabled" removes that cost.

| Example | All Auto | Unused ones Disabled |
|---|---|---|
| Only `Serial` on X035 (a part with USART2–4) | 2356 / 212 | 2052 / 192 |
| Only `Wire` on V203 (I2C2) | 3348 / 152 | 3124 / 148 |
| Only `SPI` on V307 (SPI2, SPI3) | 2376 / 64 | 2136 / 52 |

With Disabled, the names `Serial`, `Serial1` … close up (they are the enabled USARTs named in number order).

### Stack Size and Stack Check

Stack Size is a RAM reservation and does not change flash. On chips with 4 KB of RAM or less, 384 B can also be chosen (on
V003, Serial's print / printf use about 280 B and SerialSoftUSB about 340 B, so there is not much to spare; check with Stack
Check). Sketches that keep large data in global variables can give what the reservation saves to global variables (if you
use local variables deeply, you cannot reduce it). Stack Check (On) adds flash for the overflow watch (+240 / +4 on both
V003 and X035 for a `Serial` sketch). To keep things small, leave it at the default Off.

## Output routes

Debug output can be smaller than the UART's `Serial`. All of these are used with a debugger (a WCH-LinkE or an OEP probe)
connected.

| Route | V003 | X035 | Direction | Requirement |
|---|---|---|---|---|
| `Serial` (UART) | 1780 / 188 | 2356 / 212 | Both ways | UART pins |
| `SerialSDI` | 1004 / 36 | 972 / 40 | Chip → PC only | A chip supported by the WCH-LinkE's SDI print |
| `SerialDMDATA` | 1236 / 52 | 1196 / 56 | Both ways | A debugger |
| `SerialDMSeq` | 1940 / 76 | 1848 / 80 | Both ways | A debugger. Finds gaps with sequence numbers and a CRC |

- The smallest is `SerialSDI` (on V003 about 780 B of flash and 150 B of RAM less than `Serial`). If you do not need to
  receive replies, it is enough.
- `SerialDMSeq` is built to find gaps and overlaps, and on V003 it is a little larger than `Serial`.
- The debug routes may reconfigure the clock when attaching to a running chip, and on V103 / V205 one register may be
  corrupted ([series caveats](../reference/chip-caveats.md)). The serial monitor's default, Auto, reads every route the sketch uses at
  once ([debug output](debug-output.md)).

## Coding style

The growth compared with a sketch that prints a number with `Serial` (1780 B on V003).

| Style | V003 | X035 | Growth (V003) |
|---|---|---|---|
| `Serial.print("count "); Serial.println(n);` | 1780 | 2356 | Baseline |
| `Serial.printf("count %u\n", n);` | 4372 | 4708 | +2.6 KB |
| `String s = "count " + String(n); Serial.println(s);` | 2996 | 3812 | +1.2 KB and heap |
| `Serial.println(v, 2)` (`float v`) | 3348 | 3908 | +1.6 KB |
| `Serial.printf("%.2f\n", v)` | 5220 | 5572 | +3.4 KB |

- **`print()` / `println()` rather than `printf()`**: parsing printf's format alone costs 2.6 KB. Using printf in even one
  place brings this in.
- **Avoid `String`**: every concatenation uses the heap, and on chips with little RAM fragmentation is a worry too. Calling
  `print()` several times gives the same output.
- **Avoid `float`**: floating-point arithmetic and printing add 1.6 KB. Keep the value as an integer 100 times larger and
  print the integer and fraction parts separately, and no floating-point parts come in. `double` is larger still.
- **Use one style for one job**: mixing `print()` and `printf()`, or `float` and `double`, brings in the parts for both.

## How to measure

To check your own sketch, keep the build artifacts and look with `llvm-size` (steps in
[Finding what uses flash](flash-size.md)). To compare menu settings, pass them as FQBN options.

```sh
arduino-cli compile -b ch32-riscv-ug:ch32rv:CH32V003:opt=oz_saverestore,float=float --build-path /tmp/b <sketch>
llvm-size -A /tmp/b/<sketch>.ino.elf
```
