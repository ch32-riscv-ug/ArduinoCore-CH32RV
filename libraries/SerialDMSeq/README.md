# SerialDMSeq

[日本語](README.ja.md)

Exchanges text with the PC over the probe's debug wires alone, with **no UART, no spare pin and no extra wiring**, and **no byte is lost or
doubled** on the way. It suits a sketch that would use `Serial` but has no pins left for a UART. How to choose:
[Debug output](../../docs/guide/debug-output.md).

```cpp
#include <SerialDMSeq.h>

void setup() {
  SerialDMSeq.begin(115200);        // the baud rate is ignored: no wire
  SerialDMSeq.println("hello");
}
```

`SerialDMSeq` is the one object of type `arduino::CH32RVSerialDMSeq`, which the library provides (do not make another; the type is for passing a reference).
It is a `Stream` (a `HardwareSerial`), so `available()`, `peek()`, `read()`, `write()`, `print()` / `printf()`, `flush()` and `end()` work as on `Serial`. `availableForWrite()` is the room in the send queue (0 while no host); `if (SerialDMSeq)` says whether `begin()` claimed the mailbox (whether a host listens is `alive()`); `setDebugOutput(true)` makes this the log port, as on arduino-esp32.

## Reading it

The Arduino IDE's Serial Monitor reads and writes it as it is. Choose `wchlink://...` (a WCH-Link) or `oep://...` (an OEP probe) as the port.
As a command:

```
ch32rv monitor --source dmseq
```

ch32fun's minichlink cannot read it. To read with minichlink, use [SerialDMDATA](../SerialDMDATA/README.md).

## It cannot share a sketch with SerialSDI or SerialDMDATA

All three write the same two registers, and a host reading one framing sees the
others as noise.

| | host tool | direction | integrity |
|---|---|---|---|
| `SerialSDI` | ch32rv monitor --source sdi, wlink, WCH-LinkUtility | send only | none |
| `SerialDMDATA` | minichlink, `ch32rv --source dmdata` | two-way | none |
| **`SerialDMSeq`** | **`ch32rv --source dmseq`, OEP** | **two-way** | **sequence + CRC** |

## How it works

It uses the same registers as [SerialSDI](../SerialSDI/README.md) and [SerialDMDATA](../SerialDMDATA/README.md), the debug module's `data0`
and `data1`. Each direction has a sequence number, a mark tells of a restarted sketch, and every word carries a CRC-8. A frame carries up to 6 bytes
out and 2 bytes in. The sketch is not halted while it is read.

SerialDMDATA's convention has no sequence number: when the probe's answer fails to land, the probe reads the same frame again and the text arrives
twice. dmseq tells such a second read from a sketch that printed the same thing twice, and throws corrupted words away by their CRC. That also
stops what an upload or a connection leaves in the registers.

The framing is specified in oep-spec `docs/target-console-dmseq.ja.md` (`target.console` framing 2).

## Receiving and the host's turn

Input arrives only in the host's answers to frames the sketch posts. The
library keeps a frame posted all the time - a data frame while there is output,
an empty one otherwise - and looks at the mailbox once a millisecond from the
SysTick interrupt as well as in every call, so input comes in even while the
sketch calls nothing. `available()` / `read()` take it from a 16-byte buffer
(`CH32RV_DMSEQ_RX_BUFFER_SIZE`). With no room for the next frame it is not taken, and
the host sends it again - nothing is lost.

## Worth knowing

- **It never waits for a host that is not there.** `write()` queues into a
  64-byte buffer (`CH32RV_DMSEQ_TX_BUFFER_SIZE`) and returns. A host counts as present
  while its answers keep coming (the last within `CH32RV_DMSEQ_PRESENT_MS`,
  100 ms - measured, not waited for). With no host, writes and what is queued
  are dropped at once; `alive()` says which it is.
- **Right after `begin()` and after the target itself was away** (a sleep, a
  halt), a host is not known either way until it answers or
  `CH32RV_DMSEQ_GRACE_MS` (1 s) passes: writes are queued, never waited
  for, and dropped once it runs out. A probe answers some ms after a reset, and
  an OEP probe takes 150-200 ms after a stop-mode sleep; this keeps the first
  lines. `alive()` is false meanwhile.
- **While a host is present, a full queue waits** for room at the host's pace,
  as `Serial` waits for the wire - a host taking a frame every 2 ms drains 64
  bytes in about 20 ms. If the host goes away meanwhile, the wait ends when it
  is found gone and the rest is dropped. While a host is not known yet, a full
  queue does not wait: the rest is dropped (and marked).
- **A cut line is marked.** The first data frame after bytes were dropped
  carries D (bit 6), and frames end where the bytes went, so the host can break
  the line exactly there instead of gluing a fragment to the next one.
- `flush()` waits, while a host is present, until what is queued has gone and the host has taken the last data - at the host's pace, as `Serial.flush()` waits for the wire. With no host, or one not known yet, it returns at once.
- The look once a millisecond costs about 4 us of interrupt time; with
  interrupts masked it does not run, and the calls themselves move things on.
- **It keeps more state than SerialDMDATA.** The CRC uses a small table.
- **The address differs per family**; the board states it from
  `ch32-device-data`, so there is nothing to configure.

## examples

- **HelloDMSeq** - prints once a second and echoes back what you type, uppercased.

## Detailed example guides

- [HelloDMSeq](examples/HelloDMSeq/README.md): connections, operation, API use and adaptation notes.
