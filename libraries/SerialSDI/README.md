# SerialSDI

[日本語](README.ja.md)

Serial output through the debug module, with **no UART, no pin and no wiring**.

The two words `data0`/`data1` are the RISC-V debug module's abstract data
registers, mapped into the hart's address space - the address is what
`hartinfo.dataaddr` reports, so it is a fact the hardware states rather than a
magic number. A host (the bundled ch32rv, or the WCH-LinkE itself) reads them
over the debug wires. **The core is never halted.**

**The address differs per family**: `0xE00000F4` on the V2 families
(V003/V00x), `0xE0000340` on most V3 families (V205/V407/X315/M030) and
`0xE0000380` on the V4 families and V103. The board passes it as
`CH32RV_DM_DATA0_ADDR`, so **there is nothing for a sketch to configure**
(the source is `ch32-device-data`'s `evidence/debug_data.csv`).

```cpp
#include <SerialSDI.h>

void setup() {
  SerialSDI.begin(115200);          // the baud rate is ignored: no wire
  SerialSDI.println("hello");
}
```

`SerialSDI` is the one object of type `arduino::CH32RVSerialSDI`, which the library provides (do not make another; the type is for passing a reference).
It is a `Stream` (a `HardwareSerial`) that only sends (`available()`, `peek()`, `read()` give 0 / -1); `write()`, `print()` / `printf()`, `flush()` and `end()` are as on `Serial`. `availableForWrite()` is the room in the send queue (0 while no host); `if (SerialSDI)` says whether `begin()` claimed the mailbox (whether a host listens is `alive()`); `setDebugOutput(true)` makes this the log port, as on arduino-esp32.

## Reading it

**The Arduino IDE's serial monitor reads it as it is.** The monitor's default source, Auto, reads
SerialSDI's output together with `Serial` (the UART), from the bundled ch32rv 0.35.0 on. Pick the
`wchlink://...` port (a WCH-Link) or the `oep://...` port (an OEP probe). ch32rv reads the mailbox
directly over the debug wires, so **nothing on the probe is changed**.

```
ch32rv monitor --source sdi                    # SerialSDI only
ch32rv monitor --source auto                   # together with the UART and the other paths
```

Opening only the LinkE's COM port (the UART bridge) shows nothing from SerialSDI; pick the
`wchlink://...` port.

## Reading it through the LinkE's forwarding (not really recommended)

WCH's own way is to let the WCH-LinkE forward it: once forwarding is on, the probe sends what it collects
to **its own USB CDC port**. Reading it as above (ch32rv reads it directly) is normally enough, and
forwarding is awkward enough that we don't really recommend it:

- **It is easily switched off.** Every ch32rv command that opens the Link (the upload, the Auto monitor)
  turns it off: LinkE 2.23 stops forwarding on the probe-info query ch32rv sends first. It needs
  switching on again after every upload.
- **The UART stops.** While it forwards, **the UART's output no longer reaches that CDC** (the UART
  bridge stops).
- **Not in the IDE.** Arduino IDE 2 cannot pick the monitor's source, and its default, Auto, turns
  forwarding off when it opens (Auto reads the same output over the debug wires instead).
- **Narrow reach.** A WCH-LinkE only (neither the original WCH-Link (CH549) nor the WCH-LinkW has it),
  and only the series the probe forwards: V003, V00x, V103, V20x, V30x, V317, X035, L103 (ch32rv's
  direct read works on the others too).

Its one advantage is speed: on a WCH-Link it is about twice as fast as ch32rv's direct read (V307: about
20 KB/s against 10 KB/s; an OEP probe reads it directly at about 28 KB/s, faster than forwarding).

**To read through forwarding anyway:** switch it on after uploading, then open the `wchlink://...` port
(or the LinkE's COM port) with the monitor's `uart` source, which does not open the Link (arduino-cli's
`--config source=uart`, the Arduino CLI Wrapper for VS Code, ...). Switch it on again after each upload.

```
ch32rv monitor sdi on                          # switches forwarding on (after uploading)
ch32rv monitor sdi off                         # switches it off (the LinkE keeps it in RAM: power-off clears it too)
```

WCH's own tools switch it on too:

| | OS | |
|---|---|---|
| **WCH-LinkUtility** | **Windows only** | WCH's own. **Target** menu -> **Enable SDI Printf** |
| **OpenOCD bundled with MounRiver Studio** | Linux / macOS / Windows | Also WCH's. `openocd -f wch-riscv.cfg -c "sdi_printf enable" -c init -c exit` |
| **[wlink](https://github.com/ch32-rs/wlink)** | Linux / macOS / Windows | `wlink sdi-print enable` (`wlink flash --enable-sdi-print --watch-serial firmware.elf` flashes and watches in one go) |

With forwarding left on, the LinkE takes the characters first, so ch32rv's `sdi` and `auto` get nothing
(ch32rv warns `sdi-quiet` and points at `ch32rv monitor sdi off`).
**Details are in [docs/debug-output.ja.md](../../docs/debug-output.ja.md) (Japanese).**

## Retargeting printf()

```cpp
ch32rv_set_stdout(&SerialSDI);      // printf() now goes to the probe
ch32rv_set_stdout(&Serial);         // back to the UART
ch32rv_set_stdout(nullptr);         // discard
```

This moves **stdio only**. The name `Serial` is bound at compile time and does
not follow, so `Serial.println()` still goes where it always did.

## Things worth knowing

- **It never waits for a host that is not there.** The vendor's implementation
  waits forever for the probe to take a frame. This one queues into a 32-byte
  buffer (`CH32RV_SDI_TX_BUFFER_SIZE`) and returns; the next frame goes up when the
  probe has taken the last, looked at in every call and once a millisecond from
  the SysTick interrupt. The host never answers, so it counts as present while
  it takes what is left within `CH32RV_SDI_PRESENT_MS` (100 ms); with none,
  writes are dropped at once; a frame holding a newline stays up for a probe
  that attaches later (taking it is how the probe is noticed - it shows as one
  empty line), and the rest of a line cut by a drop is skipped, so what the
  host reads starts at a line. `alive()` says which it is.
- **Right after `begin()` and after the target itself was away** (a sleep, a
  halt), a host is not known either way until it answers or
  `CH32RV_SDI_GRACE_MS` (1 s) passes with a frame waiting: writes are queued, never waited
  for, and dropped once it runs out. A probe answers some ms after a reset, and
  an OEP probe took 150-200 ms after a stop-mode sleep; without this the first
  lines were lost. `alive()` is false meanwhile.
- **While a probe takes frames, a full queue waits** for room at its pace, as
  `Serial` waits for the wire; if it goes away meanwhile, the rest is dropped.
  While a host is not known yet, a full queue does not wait: the rest is
  dropped, and so is the part of that line still queued.
- `flush()` waits, while a host is present, until what is queued has gone and the host has taken the last data - at the host's pace, as `Serial.flush()` waits for the wire. With no host, or one not known yet, it returns at once.
- A debug module that is not active (a WCH-LinkE lets it go between sessions)
  keeps nothing and reads 0, which looks like a frame taken; the library reads
  its frame back right after leaving it and takes a 0 there as "no host".
- **Transmit only.** The protocol has a host-to-target direction, but nothing
  here has been verified for it, so `read()` always returns -1.
- Seven bytes go per frame - it is not fast, and it is not meant to replace a
  UART for bulk output. Drops are not marked.
- The instance costs nothing unless a sketch mentions it.

## Examples

- **HelloSDI** - the smallest thing that prints, with the host command in the
  header.
- **PrintfToSDI** - move `printf()` to the probe and back.

## Detailed example guides

- [HelloSDI](examples/HelloSDI/README.md): connections, operation, API use and adaptation notes.
- [PrintfToSDI](examples/PrintfToSDI/README.md): connections, operation, API use and adaptation notes.
