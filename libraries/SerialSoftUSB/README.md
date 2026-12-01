# SerialSoftUSB (experimental)

A serial port over a low-speed USB device done in software, on CH32V003 and the CH32V00x family (V002 / V004 / V005 /
V006 / V007, M007) with the USB lines on GPIO. It is a HID that needs no driver;
the bundled ch32rv's monitor is to read it (in progress).

```cpp
#include <SerialSoftUSB.h>

void setup()
{
    SerialSoftUSB.setPins(PC1, PC2);   // D+, D- (a board with its own USB pins, the UIAPduino and the like: not needed)
    SerialSoftUSB.begin();
}
void loop()  { while (SerialSoftUSB.available()) SerialSoftUSB.write(SerialSoftUSB.read()); }
```

**Experimental.** The convention (the frames) and the API may change as ch32rv's side is settled.

## Boards and conditions

- CH32V003, V002, V004, V005, V006, V007 and M007 at CPU Clock 48 MHz. Elsewhere `begin()` returns false.
- D+ and D- on two pins 0..7 of one port (`setPins(dp, dm)`), D- pulled up to 3.3 V by 1.5 kohm (a fixed resistor, or
  from a pin: `setPins(dp, dm, dpu)` drives dpu high to attach). A board with its own USB pins (the variant's
  `PIN_USB_DP` / `PIN_USB_DM`; the UIAPduino's PD3 / PD4) needs no `setPins()`.
- Talking to a host is checked on the UIAPduino (V003, PD3 / PD4). On a V006 (v006k8u6) and a plain V003 (v003f4p6),
  with no host, the sending side alone (2026-12-02): the send routine put out a NAK and a DATA1 with stuffed bits, an OEP
  probe captured them at 80 MHz, WireSkein's USB decoding read every one right, and the cells' edges moved 9-25 ns peak
  to peak on the V006 and 11-17 ns on the V003 (the capture's step: 12.5 ns). Receiving is not checked there. M007,
  V002, V004, V005 and V007 are built only.
- SerialSoftUSB owns the EXTI 7..0 vector. `attachInterrupt()` on another pin of it still works: the USB interrupt hands
  those lines to the core's dispatch when it ends (late by the USB work).
- The USB ids default to pid.codes' test pair (`1209:0001`). A product names its own with `begin(vid, pid)`.
- Uploads go as before (the board's HID bootloader, or a debug probe on SWIO). A host's CMD frame with the payload `B`
  restarts the board into the BOOT area with 0xB007B007 left at 0x20000780 (after D- is held low about 10 ms): a
  bootloader that stays on that request then takes the upload (the one being tried for the UIAPduino, a rv003usb
  bootloader with that check, came up 1209:b803 in 0.3-0.6 s, 11 uploads out of 11, 2026-12-02; bootloaders/uiapduino). The UIAPduino's
  factory bootloader stays only after a RESET-pin reset, so with it the sketch just starts again.

## API

A `Stream` (`available()`, `read()`, `peek()`, `write()`, `print()`, ...).

| Function | What it does |
|---|---|
| `setPins(dp, dm, dpu = -1)` | D+ and D- (two pins 0..7 of one port) and, if D-'s pull-up hangs on a pin, that pin. Before `begin()`; false if not such pins |
| `begin(vid = 0x1209, pid = 0x0001)` | Attaches (holds D+ and D- low for 300 ms, then lets go). False off the series and clock above, or without pins |
| `end()` | Detaches (holds D+ and D- low) |
| `connected()` | A host polled within `CH32RV_SOFTUSB_PRESENT_MS` (100 ms by default) |
| `flush()` | While a host is there, waits until what was queued has been taken |

With no host, `write()` drops what it is given at once and sets D (bytes dropped) on the next data frame. With a host,
a full queue waits until there is room (as SerialDMSeq does).

## How it works

- Receive: D-'s falling edge enters the EXTI interrupt; from the SYNC's changes it reads each bit's middle at absolute
  SysTick times (a loop counting instructions for 32 cycles drifted with the code's placement).
- Decide (in the interrupt, in packet order): it checks the token's address, follows the data toggle (DATA0 / DATA1)
  and numbers each SETUP. OUT DATA goes into a ring of four slots (a toggle seen before gets its ACK and is dropped);
  an IN takes the ready one of three slots, and the ACK moves to the next. NAK only when the slots are full or empty.
- Work (the software interrupt, a level lower): unstuffing, CRCs, requests and building the next 8-byte replies ahead,
  as soon as a slot frees. Byte tables take 8 bits at once where no six ones can run (the V003 has no divide
  instruction; dividing per bit cost 15000 cycles a packet).
- Send: a reply starts 118 cycles after the host packet's EOP was seen, a cell every 32 cycles by SysTick. Each cell
  is written on the same cycle every time: the wait's overshoot (0..7 cycles) takes that many nops off. With the wait
  loop's 0..4 cycles of wobble left in, a hub's transaction translator lost about 3 % of packets, and two cycles more
  of it stopped enumeration (2026-12-02). On a V006 the three instructions loading the next word (every 31 cells)
  ran past a cell's budget and that cell came about 8 cycles late; the wait now holds its time less 8 and the sled's
  address is loaded before the loop, fewer instructions a cell. The EOP's SE0 and J are written the same way: after a plain wait the last
  cell came out 1..5 cycles short and hosts behind a hub refused most packets. After DATA it stays in the interrupt
  for the host's ACK.
- HSI: the keep-alive (an SE0 each millisecond) is timed; away from 48000 cycles, HSITRIM moves one step.
- Interrupt priorities: USB (EXTI 7..0) the most urgent, SysTick, USART1 and the software interrupt one level below
  (`ch32rv_priority.h`). Adding long work at the top level breaks USB.
- Bit stuffing is undone inside the receive loop too (the bit after six 1s is not stored): the bits arrive as bytes
  and the work's unstuffing (about 1170 cycles) is gone. SET 1.8 ms (2.0-2.5 before), the bench's softusb 10917 B/s
  (2026-12-02, UIAPduino). Whether this loop fits a bit's budget on V00x and others is not checked (receiving is not).
- RAM: about 670 bytes of time-critical code (receive, send, the wait for an ACK) run from RAM; deciding, the
  keep-alive and the bus reset from flash. The echo's deepest stack was 336 bytes (Stack Size's default 512 B is
  enough; 320 B and less overflowed).

## The convention (frames)

One 64-byte HID feature report (no report ID), usage page 0xFF32, usage 0x52. The host polls with SET_REPORT (its
frame) then GET_REPORT (the device's). Both ways the same layout:

| Byte | What |
|---|---|
| 0 | bit 6 D (bytes were dropped before this payload), bit 5 S (this frame's sequence bit), bit 4 A (the sequence bit of the last frame taken from the other side), bit 3 SYN (the device started, until the host's first acknowledgement), bit 2 CMD (the payload is a command, not data) |
| 1 | payload length, 0..59 |
| 2 | the device's receive room (how much the host's next frame may carry); 0 from the host |
| 3-61 | payload |
| 62-63 | CRC-16 (USB's) over bytes 0-61 |

- The device's frame stays the same until a SET acknowledges it (its A equals the frame's S): a GET can be repeated.
- A SET is the only step: its A acknowledges, its payload is taken when its S is new (a SET sent again is a
  duplicate), and always whole (the host sends no more than the room). A SET with a bad CRC is dropped; the host
  sends it again when A does not move.
- With nothing to send, the device posts a frame of length 0.
- At the start the host does one GET and sets its S to the opposite of the device's A, and its A to the opposite of
  the device's S (the posted frame is taken as new).

## Checked (UIAPduino behind a USB 2.0 hub's transaction translator)

- 2026-12-02: the bench's softusb case (an 8000-byte echo through pyusb) runs at 3826 B/s with no transfer failing;
  experiments (4000-byte echoes, three runs) had no failed SET or GET, a 64-byte SET in 2.1-2.4 ms and a GET in
  2.8-3.1 ms. Against the earlier build (1105-1288 B/s, SET 6.2 ms, GET 9.1 ms, a few percent of control transfers
  failing with Pipe) the changes are the steady cells, building without division, how the toggle is followed and the
  number of slots. CMD `B` into the bootloader (0.37-0.59 s) passed three times out of three.
- rv003usb's demo_hidapi on the same port (255-byte reports, all handled in its interrupt): SET 5.0 ms, GET 4.5 ms, no
  failures. A transaction still takes about twice rv003usb's: the NAKs at a GET's start (until the SETUP is handled
  and the first 8 bytes are built) remain.
- The receive and send queues are 64 bytes each (`CH32RV_SOFTUSB_RX_BUFFER_SIZE` / `_TX_BUFFER_SIZE`, powers of
  two); a frame carries up to one less. 32 bytes gave 5.1-5.3 KB/s each way, 64 bytes 8.5-9.0 KB/s (2026-12-02, an
  8000-byte echo). On a V003 that and the 512 B stack come to about 1890 of the 2048 B of RAM.
