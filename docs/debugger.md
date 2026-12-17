# GDB debugger

[日本語](debugger.ja.md)

With `arduino-cli debug` and the Arduino IDE 2 debugger you can set breakpoints, step, get backtraces, and read and write
variables. GDB is in ch32rv-toolchain and the GDB server is in the bundled ch32rv, so **you do not need to install OpenOCD
or anything else**. It works with both a WCH-Link and an OEP probe.

## How it works

arduino-cli and IDE 2 (cortex-debug) can only start OpenOCD as the GDB server. When the bundled ch32rv is started with
OpenOCD's arguments, it answers GDB the same way OpenOCD does.

| Started by | How it connects to GDB |
|---|---|
| `arduino-cli debug` | Standard input/output (`-c "gdb_port pipe"`) |
| IDE 2 (cortex-debug) | TCP (`-c "gdb_port N"`; when it starts listening it prints `Info : Listening on port N for gdb connections`) |

- **Chip:** the part selected in the board menu is passed (the series if Part Number is ANY).
- **Probe:** the port selected with `arduino-cli debug -p <port>` is passed. IDE 2 passes no port, so if exactly one
  WCH-Link or OEP probe is connected in total, that one is used. With two or more, it prints the candidates
  (`wchlink://…` / `oep://…`) and fails (exit 14). In that case unplug the probes you do not use, or choose one with
  `arduino-cli debug -p`.
- **Connecting does not change the flash.** Writing with `load` writes and verifies the same way as an upload.
- The monitor commands `reset halt`, `halt`, `reset`, `resume` and `gdb_sync` are accepted (IDE 2's start and reset
  buttons use them).
- For other debuggers that start it in the same OpenOCD form as arduino-cli (such as VS Code's cppdbg), the
  `-c init -c "reset halt"` at the end of the start arguments resets the chip and stops it at the reset vector before GDB
  connects (so you can follow from `setup()`). `monitor shutdown` when debugging ends quits ch32rv (no Windows-side
  ch32rv.exe started from WSL is left behind either). IDE 2 and arduino-cli use neither.
- On CH32H41x the two cores share the debug registers, so while ch32rv reads or writes one core it stops the other and
  resumes it afterwards.
- The settings are in the debug section of platform.txt. `debug/ch32rv.cfg` is an explanatory file that ch32rv does not
  read.

## Register view (SVD)

The **Peripherals** pane of the IDE 2 debug view lists the registers of GPIO, USART, TIM, RCC and so on, with names and
bit fields. You can change values as well as read them. It has no effect in arduino-cli's command-line GDB.

- The source is the register tables of ch32-device-data (checked against the EVT headers and the reference manuals). The
  vendor's SVD files are not used. `tools/generate/svd.py` creates `debug/svd/<family>.svd` per family, and the board's
  `build.svd` selects the family to use (CH32V203 and V208 use CH32V20x, X033 uses CH32X035, and so on).
- **There is one per family**, so peripherals the selected part lacks (such as Ethernet on V203) are listed too. Reading a
  peripheral that does not exist returns 0 or meaningless values.
- Not included: the names EVT gives to single bits inside a field (`MODE0_0`, `CKD_1`; look at the wider field `MODE0`,
  `CKD`) and the names of enumerated values. Other views of the same address (unions, such as PIOC's 8 / 32-bit views) are
  listed with `alternateRegister`.

## Optimizing for debugging

With the default Optimize (`-Oz` and LTO), `loop()` is inlined into `main()`, so you cannot put a breakpoint on it, and
variables are optimized away. Build sketches you debug with **Sketch → Optimize for Debugging** in IDE 2
(`compile --optimize-for-debug` in arduino-cli). This gives `-Og` without LTO and takes precedence over the Optimize menu.
The size grows to 1.4–2.5 times that with LTO.

## Using arduino-cli

```sh
arduino-cli compile --optimize-for-debug --fqbn ch32-riscv-ug:ch32rv:CH32V203:part=CH32V203C8T6 ./MySketch
arduino-cli debug --fqbn ch32-riscv-ug:ch32rv:CH32V203:part=CH32V203C8T6 \
  -P wch-link -p wchlink://<serial> ./MySketch
```

When the GDB prompt appears, use it like this, for example.

```text
(gdb) monitor reset halt
(gdb) load
(gdb) break loop
(gdb) continue
```

After debugging ends, the board keeps the image you last wrote with `load`.

## Using IDE 2

Select WCH-Link under Tools → Programmer and choose Sketch → Start Debugging. Keep only one probe connected for debugging.

## Notes

- **While debugging, other connections to the same probe are refused** (on a WCH-Link too). A second debug session, an
  upload or an information read stops at once with the following error (exit 13). End debugging before uploading.

  ```
  a gdb session (ch32rv pid N) is debugging the target on this probe; nothing else may attach while it runs
  ```

  When the GDB of an earlier session is left behind (for example after force-quitting the IDE or the command), the same
  error names its pid, so end that process.
- **Monitor:** with an OEP probe you can debug with the monitor open (they go through the same broker). With a WCH-Link,
  the Auto monitor still uses the Link directly, so if you open it while debugging it reads the UART only
  (`warning: reading the UART only; the debug paths did not open: a gdb session (ch32rv pid N) is debugging the target on
  this probe ...`). Output from SerialDMSeq or SerialDMDATA can be read after you end debugging and reopen the monitor.
- SysTick keeps counting while the target is stopped, so after `continue`, `millis()` has advanced by the time it was
  stopped. If it is stopped for 2^32 ticks or more (about 30 seconds at 144 MHz, about 89 seconds at 48 MHz), the wrapped
  part does not reach `millis()` (it counts in 32 bits).
- On cores without hardware breakpoints (such as V203), breakpoints are placed by rewriting the flash page. Each one takes
  about 2 seconds and uses up flash write cycles.
- To use another GDB server (such as WCH's OpenOCD), override `debug.server.openocd.*` in platform.local.txt.

## Common errors

| Symptom | What to check |
|---|---|
| `Debugging not supported for board` | Whether the right platform / FQBN is used |
| `Function "loop" not defined`, variables show `<optimized out>` | Whether the sketch was built optimized for debugging |
| Exit code 14 and a list of candidate probes | Two or more probes are connected. Keep one, or choose with `-p` |
| An error about the toolchain path | Whether ch32rv-toolchain's `bin/` (with `riscv32-unknown-elf-gdb`) is installed |
| Exit code 13 and `a gdb session ... is debugging the target` | A debug session is running on the same probe. End it before uploading |
| The WCH-Link cannot be opened, or you are kept waiting | Whether another process, such as a monitor, has the same Link open |
| It does not run correctly after a breakpoint | Whether you ran `load` after starting the session |
