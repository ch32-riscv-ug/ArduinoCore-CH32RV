# Debug output

[日本語](debug-output.ja.md)

CH32RV offers several `Print` / `Stream` objects that use the UART or the debug interface.

| API | Host side | Direction | Main constraints |
|---|---|---|---|
| `Serial` | Arduino Serial Monitor | Both ways | Needs a UART pin and a baud rate |
| `SerialSDI` | `ch32rv monitor --source sdi` | target → host | Uses the mailbox (the DM's DATA0). Cannot be used together with `SerialDMDATA` / `SerialDMSeq` |
| `SerialDMDATA` | `ch32rv monitor --source dmdata` | Both ways | Uses the same register as `SerialSDI`, so the two cannot be used together |
| `SerialDMSeq` | `ch32rv monitor --source dmseq` | Both ways | Needs a DMI transport. Uses sequence numbers and CRC-8 |

Each library's README is the reference for buffer sizes, `printf()` and which APIs can be used together.

**The mailbox routes do not wait for the host.** `SerialSDI`, `SerialDMDATA` and `SerialDMSeq` put what you write into a
send buffer and return at once; the mailbox is checked on every call and every 1 ms from the SysTick interrupt. While no
host (ch32rv with a monitor open, or an OEP probe) is there, what you write is dropped at once (the host counts as present
if it answered within the last 100 ms). Right after `begin()`, and after the target itself was stopped (for example by
sleep), the state is "unknown" until the host answers or 1 second passes, and what you write is buffered (without waiting).
Only when the buffer fills while a host is present does the sketch wait for the host to take it, just as `Serial` waits at
the line rate. Closing the monitor does not stop the sketch. `SerialDMSeq` puts a mark (D) on the first frame after a drop,
so you can tell which line was cut.

**Which one to use:**

1. **`Serial` if a UART is available.** It does not attach to the debug interface, so nothing happens to the target.
2. **`SerialDMSeq` if no UART is available.** It works both ways over the debug lines only, and its sequence numbers and
   CRC-8 show lost or duplicated data.
3. **`SerialSDI` if you only print logs (one way) and want the smallest size.** In the example sketch (X035), `SerialSDI`
   took 1264 B and `SerialDMSeq` 2392 B. It cannot send from the PC to the sketch.

Choose `SerialDMDATA` (written the same way as ch32fun's minichlink; it has no numbers, so it cannot tell duplicates or
gaps) when you have a reason to need it.

There is no RTT (SEGGER's ring in RAM). The CH32 debug module cannot read a running hart's memory without stopping it (it
has no system bus access), so every host read would stop the hart for 7–15 ms.

## Arduino IDE / CLI

A WCH-Link is discovered as a `wchlink://…` port and an OEP probe as an `oep://…` port. The WCH-LinkE's UART bridge shows up
as a separate serial port (`COMx` on Windows, `/dev/ttyACM…` on Linux).

What the monitor reads is set by ch32rv's monitor setting **Monitor Source** (id `source`). The default is **Auto**, which
reads every route the sketch uses at once, so you normally do not need to choose.

**Auto (the default):**

- **What it reads:** the UART (the LinkE's CDC, the OEP probe's fixture-uart) and one of the mailbox routes (whichever of
  `SerialDMSeq`, `SerialSDI` and `SerialDMDATA` the sketch uses), merged into one stream. Lines are not tagged with the
  route they came from. Lines are output per route as whole lines, so lines from two routes never mix within one line.
- **What it sends:** characters typed in the window go to the route the sketch's output last came from. If nothing has
  come yet, they go to the UART. `SerialSDI` cannot receive, so when the last output came over SDI they also go to the UART.
- **Sign that Auto opened:** right after opening, a single line such as
  `[ch32rv monitor] auto: uart; looking for dmseq / sdi / dmdata, rtt` appears at the top of the window. It does not say
  which routes were found (output from a route appearing in the window is the sign that it is being read).
- **`wchlink://`:** every time the monitor opens, the sketch is run again from the start (to clear the side effects of
  attaching: the clock may be reconfigured, and on V103 / V205 a register may be corrupted). Characters typed in the window
  before it opens are dropped. When the sketch restarts by itself, the mailbox route is chosen again.
- **`oep://`:** the sketch is neither stopped nor restarted. The mailbox routes are tried in the order DMSeq → SDI → DMDATA
  for 3 seconds each, and the one that delivers data is chosen (this takes a few seconds). If the chosen route stays silent
  for 5 seconds, they are tried again. The UART is read only when the probe's pins have rx / tx labels.
- **Serial port (such as the LinkE's COM port):** reads the UART only.

| Monitor Source | Serial port (such as the LinkE's COM port) | `wchlink://` | `oep://` |
|---|---|---|---|
| `auto` (default) | UART only | The CDC UART and the mailbox routes | fixture-uart and the mailbox routes |
| `uart` | Pass-through of the UART bridge | The Link's CDC | — (`fixture-uart`: the probe's UART lines) |
| `dmseq` / `dmdata` / `sdi` | That route (attaches over debug) | Same | Same |

With `SDI`, ch32rv reads the mailbox directly over DMI even on a WCH-Link, so it can be read together with the UART and the
Link's settings are not changed. The LinkE's own SDI forwarding (WCH's own method) is not really recommended. It is cut
every time ch32rv opens the Link (for uploads and for the Auto monitor), and while it forwards, the UART output does not
reach the CDC, so the IDE cannot read it (LinkE 2.23 stops forwarding on the probe-information query that ch32rv sends
first). Its only advantage is that it is about twice as fast as reading directly through a WCH-Link (about 20 KB/s against
about 10 KB/s on V307; OEP reads directly at about 28 KB/s). If you still want it, enable it after uploading with
`ch32rv monitor sdi on` (or WCH-LinkUtility / wlink) and read with `uart`, which does not open the Link. Turn it off with
`ch32rv monitor sdi off` ([SerialSDI README](../../libraries/SerialSDI/README.md)).

**How to choose:** use this when you want something other than Auto.

- **Arduino IDE 2:** cannot choose. The IDE 2 Serial Monitor window only shows the baud rate and line ending among the
  monitor settings. Also, once a monitor has been opened on a port, IDE 2 saves all monitor settings to
  `pluggable-monitor-settings.json` and keeps using them from then on
  ([arduino/arduino-ide#2988](https://github.com/arduino/arduino-ide/issues/2988)). If a port that has been opened once does
  not go back to Auto, close the IDE and delete that port's entry (`ch32-riscv-ug:ch32rv:<board>-<port>-<protocol>`) from
  `pluggable-monitor-settings.json` in the IDE's settings folder (`C:\Users\<user name>\.arduinoIDE` on Windows).
- **arduino-cli:** choose each time you open it, as in `arduino-cli monitor -p <port> --config source=dmseq`. In a
  sketch.yaml profile, write it as `source:` under `port_config:`.
- **VS Code:** [Arduino CLI Wrapper](https://marketplace.visualstudio.com/items?itemName=tanakamasayuki.vscode-arduino-cli-wrapper)
  shows the monitor settings (Monitor Source, Baud Rate (UART) and so on) by label, so you can choose per port.

There is no Monitor Source in the Tools menu (in IDE 2 a change there would have no effect, because of the saving
described above).

Any source other than `uart` attaches over debug, so the running firmware's clock may be reconfigured, and on V103 / V205
one register may be corrupted ([series caveats](../reference/chip-caveats.md)). If
`[ch32rv monitor] attaching may have changed the target clock` appears at the top of the monitor window, it attached (Auto
on `wchlink://` restarts the sketch, so this line does not appear).

From the CLI it looks like this.

```sh
ch32rv probe list
ch32rv monitor --source auto --probe serial:<probe-serial>
```

For an ordinary UART, open the OS serial port with the Arduino monitor.

```sh
arduino-cli monitor -p /dev/ttyACM0 -b ch32-riscv-ug:ch32rv:CH32V103
```

When several probes are connected, select one by its USB serial number or by the port URI that discovery returned. Numbers
such as `/dev/ttyACM0` or `COM7` change when devices are unplugged and plugged in, so do not fix them in settings.

## Linux permissions

To open a WCH-Link or an OEP probe as a user other than root, you need the udev rules (see the
[README](../../README.md#installation) for how to install them). When installed with the Boards Manager, `post_install.sh`
prints the steps, but it runs as an ordinary user and cannot write the rules itself. When installed through a sketch.yaml
profile, `post_install.sh` does not run. Without permission, this is what happens.

- **Port list:** the OEP probe's port names cannot be read, so a single `oep://<unit>` appears with the label
  "no permission: udev rules missing".
- **Monitor (Auto):** even if the debug routes cannot be opened, it opens and reads the UART only, and prints the cause and
  the steps in a `[ch32rv monitor] warning: reading the UART only; …` line.
- **Uploads, and monitors with a debug route selected:** the error contains the commands to type (with the absolute path of
  `ch32rv` in that environment).

Run `ch32rv doctor` to diagnose (it is not on PATH, so use
`~/.arduino15/packages/ch32-riscv-ug/tools/ch32rv/<version>/ch32rv doctor`).

The rules also let the logged-in user open the serial ports (ttys) of the WCH-Link and the OEP probe (`uaccess`). Other
serial ports, such as other USB-UARTs, need membership in the distribution's serial-port group (`dialout` or similar).

## Choosing a route

- `Serial` for ordinary user I/O and the best compatibility
- `SerialSDI` for a one-way log without using UART pins or RAM
- `SerialDMDATA` to save RAM where the DMI is stable
- `SerialDMSeq` for a console that detects lost and duplicated data

You can upload and debug through a probe while its monitor is open; the monitor goes on with the output of the sketch just
written. An upload is not possible while debugging. While a tool other than ch32rv, such as WCH-LinkUtility, has the probe
open, ch32rv cannot use it, so close that tool first.
