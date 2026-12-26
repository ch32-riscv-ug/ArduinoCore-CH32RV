# Making sketches smaller

[日本語](small-sketch.ja.md)

How to choose settings so a sketch fits on a 16 KB chip such as CH32V003. The effects are listed with numbers, in the order
Tools menu settings, output routes and coding style. For the steps to find what made a sketch large, see
[Finding what uses flash](flash-size.md).

The numbers are the flash / RAM bytes the IDE shows at the end of a build (ch32rv-toolchain 23.1.8-3, Part Number ANY).
They vary with the series and with what other code is combined, so use them as rough figures.

## Size when you do nothing

| Sketch | V003 | X035 |
|---|---|---|
| Empty `setup()` / `loop()` | 816 / 16 | 848 / 16 |
| Blink (`pinMode()`, `digitalWrite()`, `delay()`) | 928 / 16 | 1024 / 20 |
| Print a number with `Serial.print()` | 2120 / 196 | 2712 / 216 |

## Tools menu

### Optimize

The default "Small (-Oz) with LTO" is the smallest in almost every case.

| Example | Default (-Oz, LTO) | -msave-restore | -Os | No LTO |
|---|---|---|---|---|
| SerialPacketReceiver (V003) | 3000 | 3016 (+0.5 %) | 3288 (+10 %) | 6960 (2.3×) |
| I2CScanner (V003) | 5480 | 5424 (−1.0 %) | 5968 (+9 %) | 8672 (1.6×) |
| ButtonKeyboard (X035) | 19840 | 19392 (−2.3 %) | 22656 (+14 %) | 27280 (1.4×) |
| ButtonKeyboard (V203) | 20224 | 19760 (−2.3 %) | 22720 (+12 %) | 28488 (1.4×) |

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
| `Serial.println(v, 2)` (V003) | 3688 | 3688 | 6296 |
| `Serial.printf("%.2f\n", v)` (V003) | 4552 (%f is not printed) | 5576 | 9384 |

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
| Only `Serial` on X035 (a part with USART2–4) | 2712 / 216 | 2408 / 196 |
| Only `Wire` on V203 (I2C2) | 3816 / 156 | 3592 / 152 |
| Only `SPI` on V307 (SPI2, SPI3) | 2920 / 68 | 2680 / 56 |

With Disabled, the names `Serial`, `Serial1` … close up (they are the enabled USARTs named in number order).

### Stack Size and Stack Check

Stack Size is a RAM reservation and does not change flash. On chips with 4 KB of RAM or less, 384 B can also be chosen (on
V003, Serial's print / printf use about 280 B and SerialSoftUSB about 340 B, so there is not much to spare; check with Stack
Check). Sketches that keep large data in global variables can give what the reservation saves to global variables (if you
use local variables deeply, you cannot reduce it). Stack Check (On) adds flash for the overflow watch (+256 on both
V003 and X035 for a `Serial` sketch). To keep things small, leave it at the default Off.

## Output routes

The three routes over the debug wires need less RAM than the UART's `Serial`. All of them are used with a debugger (a
WCH-LinkE or an OEP probe) connected.

| Route | V003 | X035 | Direction | Requirement |
|---|---|---|---|---|
| `Serial` (UART) | 2120 / 196 | 2712 / 216 | Both ways | UART pins |
| `SerialSDI` | 2376 / 104 | 2408 / 104 | Chip → PC only | A debugger |
| `SerialDMDATA` | 2472 / 156 | 2504 / 156 | Both ways | A debugger |
| `SerialDMSeq` | 2712 / 160 | 2664 / 160 | Both ways | A debugger. Finds gaps with sequence numbers and a CRC |

- **`SerialSDI` takes the least RAM** (on V003 about 90 B less than `Serial`). If you do not need to receive replies, it is
  enough.
- Flash is about the same for all of them (on V003 `Serial` is the smallest). The three over the debug wires contain what
  keeps the sketch from stopping while no PC reads. Used together with the UART, both parts come in.
- The debug routes may reconfigure the clock when attaching to a running chip, and on V103 / V205 one register may be
  corrupted ([series caveats](../reference/chip-caveats.md)). The serial monitor's default, Auto, reads every route the sketch uses at
  once ([debug output](debug-output.md)).

## Coding style

The growth compared with a sketch that prints a number with `Serial` (2120 B on V003).

| Style | V003 | X035 | Growth (V003) |
|---|---|---|---|
| `Serial.print("count "); Serial.println(n);` | 2120 | 2712 | Baseline |
| `Serial.printf("count %u\n", n);` | 4728 | 5096 | +2.6 KB |
| `String s = "count " + String(n); Serial.println(s);` | 3336 | 4168 | +1.2 KB and heap |
| `Serial.println(v, 2)` (`float v`) | 3688 | 4264 | +1.6 KB |
| `Serial.printf("%.2f\n", v)` | 5576 | 5944 | +3.5 KB |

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
