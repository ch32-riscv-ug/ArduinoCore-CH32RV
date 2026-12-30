# GDB debugger

[日本語](debugger.ja.md)

`arduino-cli debug` and the Arduino IDE 2 debugger give you breakpoints, stepping, backtraces, and reading and writing variables.
Both WCH-Link and OEP probes work. **There is nothing else to install.**

## Build for debugging

The normal build is optimized hard for size: you cannot put a breakpoint on `loop()`, and variables cannot be seen. Build again like this to debug.

- **IDE 2:** tick Sketch → Optimize for Debugging, then upload
- **arduino-cli:** `compile --optimize-for-debug`

The sketch becomes 1.4 to 2.5 times as large. This takes precedence over the Optimize menu. If it no longer fits the flash, use fewer libraries and try only the part with the problem.

## In IDE 2

1. Connect only the probe you debug with.
2. Choose WCH-Link in Tools → Programmer, also for an OEP probe.
3. Upload with Optimize for Debugging ticked.
4. Sketch → Start Debugging (the play button with a bug). Click to the left of a line number to set a breakpoint.

The **Peripherals** pane shows the registers of GPIO, USART, TIM, RCC and so on by name, and lets you change them. There is one list per chip family, so it also shows some that your part does not have.

## With arduino-cli

```sh
arduino-cli compile --optimize-for-debug --fqbn ch32-riscv-ug:ch32rv:CH32V203:part=CH32V203C8T6 ./MySketch
arduino-cli debug --fqbn ch32-riscv-ug:ch32rv:CH32V203:part=CH32V203C8T6 \
  -P wch-link -p wchlink://<serial> ./MySketch
```

At the GDB prompt, for example:

```text
(gdb) monitor reset halt
(gdb) load
(gdb) break loop
(gdb) continue
```

Connecting alone does not change the flash. A sketch written with `load` stays after debugging.

## Good to know

- **You cannot upload through the same probe while debugging.** End the session first.
- **The Serial Monitor** can be opened before or during debugging. On `wchlink://` it reads the UART only while you debug, and the output of `SerialDMSeq` and the like appears when the session ends. To read it during the session, choose `dmseq` or another in [Monitor Source](debug-output.md#choosing-one-source).
- **`millis()` goes on while the chip is stopped.** After a long stop (about 30 seconds at 144 MHz, 89 at 48 MHz), part of the time is not counted.
- **Chips without hardware breakpoints, such as V003, V006, V103 and V203C8,** have breakpoints written into their flash. That happens right before the program runs, and only when the breakpoints have changed since it last ran. It still uses up flash cycles (10,000 on most series), so set and clear them less often in a long debugging session.
- **Stopping when a variable changes (GDB's `watch`) works on CH32V407 / V467 and CH32H415 / H416 / H417.** Type `watch turns` at the GDB prompt and run: the program stops after the write, and GDB shows the old and the new value. `rwatch` stops at a read, `awatch` at both.
  - There are four in all, breakpoints included. A write by DMA does not stop the program.
  - The four bytes that hold the variable are watched together. If a variable right beside it is written often, the sketch runs slower even though it does not stop.
  - On the V5F of the H41x only an access that starts at the variable's first byte stops the program.
  - On the other chips GDB says `Could not insert hardware watchpoint` and does not run the program. Take it out with `delete`, and put a conditional breakpoint on the line that writes the variable, for example `break debug.ino:9 if turns == 5`.
- **On CH32H415 / H416 / H417, you debug only the core chosen in Tools > CPU Core.** With the default V5F, a breakpoint in `setup1()` or `loop1()`, which run on the V3F, does not stop. The V3F keeps running while the V5F is stopped, but `millis()` stands still, so a `delay()` on the V3F does not end until the V5F goes on.
- Going into deep sleep (`deepSleep()` and the like) ends the connection.

## Common errors

| Symptom | What to check |
|---|---|
| `Debugging not supported for board` | Whether a CH32 board is chosen |
| `Function "loop" not defined`, variables `<optimized out>` | Whether it was built with Optimize for Debugging |
| Exit code 14 and a list of probes | Two or more probes are connected. Leave one, or choose with `-p` in arduino-cli |
| Exit code 13 and `a gdb session (ch32rv pid N) is debugging the target` | An earlier session is running on the probe. End it, or the process with that pid if it was left behind |
| WCH-Link cannot be opened | Whether another tool, such as WCH-LinkUtility, has it open |
| It stops at a breakpoint, but on the wrong line | Whether the present sketch was uploaded (`load`) |

## From other tools

The GDB server is the bundled ch32rv. Started with OpenOCD's arguments it answers GDB as OpenOCD does, so tools made for OpenOCD can use it as they are.

| Started by | How GDB connects |
|---|---|
| `arduino-cli debug`, VS Code's cppdbg and the like | standard input and output (`-c "gdb_port pipe"`) |
| IDE 2 (cortex-debug) | TCP (`-c "gdb_port N"`) |

- With `-c init -c "reset halt"` at the end of the arguments, the chip is reset and stopped before GDB connects, so you can follow it from before `setup()`.
- The `monitor` commands are `reset halt`, `halt`, `reset`, `resume`, `gdb_sync` and `shutdown`.
- To use another GDB server (WCH's OpenOCD, for example), override `debug.server.openocd.*` in platform.local.txt.
- On H41x the two cores share the debug registers. While one is read or written, the other is stopped.
