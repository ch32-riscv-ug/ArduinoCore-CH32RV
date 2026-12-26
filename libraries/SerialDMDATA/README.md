# SerialDMDATA

[日本語](README.ja.md)

Exchanges text with the PC over the probe's debug wires alone, with **no UART, no spare pin and no extra wiring**. It speaks the
convention of [ch32fun](https://github.com/cnlohr/ch32fun)'s minichlink, so minichlink can read it too. Without minichlink,
[SerialDMSeq](../SerialDMSeq/README.md), which can tell lost and doubled bytes, suits better. How to choose:
[Debug output](../../docs/guide/debug-output.md).

```cpp
#include <SerialDMDATA.h>

void setup() {
  SerialDMDATA.begin(115200);       // the baud rate is ignored: no wire
  SerialDMDATA.println("hello");
}
```

`SerialDMDATA` is the one object of type `arduino::CH32RVSerialDMDATA`, which the library provides (do not make another; the type is for passing a reference).
It is a `Stream` (a `HardwareSerial`), so `available()`, `peek()`, `read()`, `write()`, `print()` / `printf()`, `flush()` and `end()` work as on `Serial`. `availableForWrite()` is the room in the send queue (0 while no host); `if (SerialDMDATA)` says whether `begin()` claimed the mailbox (whether a host listens is `alive()`); `setDebugOutput(true)` makes this the log port, as on arduino-esp32.

## Reading it

The Arduino IDE's Serial Monitor reads it as it is. Choose `wchlink://...` (a WCH-Link) or `oep://...` (an OEP probe) as the port. As a command:

```
ch32rv monitor --source dmdata
```

To read it with minichlink, build it from ch32fun's repository and run `minichlink -T` (this core does not bundle it).

## It cannot share a sketch with SerialSDI

Both write the same two registers, and a host reading one framing sees the
other as noise. Pick by the tool you have:

| | host tool | direction | cost |
|---|---|---|---|
| `SerialSDI` | ch32rv monitor --source sdi, wlink, WCH-LinkUtility | send only | none |
| **`SerialDMDATA`** | **ch32rv monitor --source dmdata, minichlink** | **two-way** | **none** |


## How it works

It uses the same registers as [SerialSDI](../SerialSDI/README.md), the debug module's `data0` and `data1`. The low byte of `data0` is the
state: bit 7 says the sketch has put something there, bit 6 that it gave up waiting, and the low bits carry the length. A round trip carries
up to 7 bytes out and 3 bytes in. The sketch is not halted while it is read. It is written from the published convention and uses none of ch32fun's code.

## Receiving and the host's turn

The host only writes the register **after it has taken something out of it**.
The library keeps the mailbox busy for it - the next queued bytes, or the empty
invitation for three more - and looks at it once a millisecond from the SysTick
interrupt as well as in every call, so input comes in even while the sketch
calls nothing. What arrives is parked in a 16-byte buffer
(`CH32RV_DMDATA_RX_BUFFER_SIZE`), and the host is held off while there is no room for
another frame; `read()` makes room.

## Changing where printf() goes

```cpp
ch32rv_set_stdout(&SerialDMDATA);   // printf() to the probe
ch32rv_set_stdout(&Serial);         // back to the UART
ch32rv_set_stdout(nullptr);         // discard
```

Only **stdio** follows. The name `Serial` is fixed at compile time, so
`Serial.println()` still goes wherever it went before.

## Worth knowing

- **It never waits for a host that is not there.** `write()` queues into a
  64-byte buffer (`CH32RV_DMDATA_TX_BUFFER_SIZE`) and returns. A host counts as present
  while it keeps taking what is left (the last within `CH32RV_DMDATA_PRESENT_MS`,
  100 ms - measured, not waited for). With no host, writes and the queue are
  dropped at once; `alive()` says which it is.
- **Right after `begin()` and after the target itself was away** (a sleep, a
  halt), a host is not known either way until it answers or
  `CH32RV_DMDATA_GRACE_MS` (1 s) passes: writes are queued, never waited
  for, and dropped once it runs out. A probe answers some ms after a reset, and
  an OEP probe takes 150-200 ms after a stop-mode sleep; this keeps the first
  lines. `alive()` is false meanwhile.
- **While a host is present, a full queue waits** for room at the host's pace,
  as `Serial` waits for the wire. If the host goes away meanwhile, the wait ends
  when it is found gone and the rest is dropped. While a host is not known yet,
  a full queue does not wait: the rest is dropped.
- **Drops are not marked.** The framing has no sequence number, so the rest of
  a line cut by a drop is skipped instead, and the part of it still queued goes
  too: what the host reads starts at a line. SerialDMSeq marks drops.
- A debug module that is not active (a WCH-LinkE lets it go between sessions)
  keeps nothing and reads 0; the library reads its word back right after
  leaving it and takes a 0 there as "no host", not as the host's answer.
- `flush()` waits, while a host is present, until what is queued has gone and the host has taken the last data - at the host's pace, as `Serial.flush()` waits for the wire. With no host, or one not known yet, it returns at once. The look once a millisecond costs a few microseconds
  of interrupt time.
- **The address differs per family** (`0xE00000F4` on V2, `0xE0000340` on most
  V3, `0xE0000380` on V4 and V103). The board states it, from
  `ch32-device-data`'s `evidence/debug_data.csv`, so there is nothing to
  configure.
- Seven bytes per handshake is not fast. It is a tracing channel, not a
  replacement for a UART carrying real data.

## examples

- **HelloDMDATA** - prints once a second and echoes back what you type.

## Detailed example guides

- [HelloDMDATA](examples/HelloDMDATA/README.md): connections, operation, API use and adaptation notes.
