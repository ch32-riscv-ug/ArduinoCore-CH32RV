# SerialDMSeq

[日本語](README.ja.md)

A two-way terminal over the debug module's data registers, **with no UART, no
pin and no wiring** - and one where **no byte is lost or doubled** on the way.

Same two registers as [SerialDMDATA](../SerialDMDATA/README.md) and
[SerialSDI](../SerialSDI/README.md) - the debug module's `data0`/`data1`,
mapped into the hart's address space - in the **dmseq** framing: a sequence
number each way, a SYN bit for a restarted target, and a CRC-8 on every word.
Up to **six bytes out** and **two bytes in** per frame. **The core is never
halted.**

```cpp
#include <SerialDMSeq.h>

void setup() {
  SerialDMSeq.begin(115200);        // the baud rate is ignored: no wire
  SerialDMSeq.println("hello");
}
```

`SerialDMSeq` is the one object of type `arduino::CH32RVSerialDMSeq`, which the library provides (do not make another; the type is for passing a reference).
It is a `Stream` (a `HardwareSerial`), so `available()`, `peek()`, `read()`, `write()`, `print()` / `printf()`, `flush()` and `end()` work as on `Serial`. `availableForWrite()` is the room in the send queue (0 while no host); `if (SerialDMSeq)` says whether `begin()` claimed the mailbox (whether a host listens is `alive()`); `setDebugOutput(true)` makes this the log port, as on arduino-esp32.

## Why not SerialDMDATA

SerialDMDATA speaks minichlink's framing, which has no sequence numbers. When
the probe's answer to a frame silently fails to land - it happens over flying
wires - the probe reads the same frame again and the bytes arrive twice; and a
probe that rewrites its answer to cover for that cannot tell a re-read from the
sketch printing the same thing twice, so it drops characters instead. dmseq tells
the two apart, and the CRC throws away anything corrupted, including the words
an attach or a flash leaves in `data0`.

The framing is specified in oep-spec `docs/target-console-dmseq.ja.md`
(`target.console` framing 2).

## Reading it on the host

```
ch32rv monitor --source dmseq
```

or an OEP probe's `target.console` with framing 2. **Not minichlink**: it speaks
SerialDMDATA's framing.

## It cannot share a sketch with SerialSDI or SerialDMDATA

All three write the same two registers, and a host reading one framing sees the
others as noise.

| | host tool | direction | integrity |
|---|---|---|---|
| `SerialSDI` | ch32rv monitor --source sdi, wlink, WCH-LinkUtility | send only | none |
| `SerialDMDATA` | minichlink, `ch32rv --source dmdata` | two-way | none |
| **`SerialDMSeq`** | **`ch32rv --source dmseq`, OEP** | **two-way** | **sequence + CRC** |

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
  an OEP probe took 150-200 ms after a stop-mode sleep; without this the first
  lines were lost. `alive()` is false meanwhile.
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
