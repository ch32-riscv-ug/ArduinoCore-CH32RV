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

`SerialSoftUSB` is the one object of type `CH32RVSerialSoftUSB`, which the library provides (do not make another; the type is for passing a reference).

## Boards and conditions

- CH32V003, V002, V004, V005, V006, V007 and M007 at CPU Clock 48 MHz. Elsewhere `begin()` returns false.
- D+ and D- on two pins 0..7 of one port (`setPins(dp, dm)`), D- pulled up to 3.3 V by 1.5 kohm (a fixed resistor, or
  from a pin: `setPins(dp, dm, dpu)` drives dpu high to attach). A board with its own USB pins (the variant's
  `PIN_USB_DP` / `PIN_USB_DM`; the UIAPduino's PD3 / PD4) needs no `setPins()`.
- Talking to a host is checked on the UIAPduino (V003, PD3 / PD4). On a V006 (v006k8u6) and a plain V003 (v003f4p6),
  with no host, the sending side alone (2026-12-02): the send routine put out 8-byte DATA of all 0s, all 0xFF and mixed
  bytes, an OEP probe captured them at 80 MHz, WireSkein's USB decoding read every one right, and the cells' edges moved
  17-26 ns peak to peak on the V006 and 13-20 ns on the V003 (the capture's step: 12.5 ns; a cycle is 20.8 ns).
  Receiving is not checked there. M007,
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

A `Stream` (`available()`, `read()`, `peek()`, `write()`, `print()`, ...), with arduino-esp32's `printf()` too.

| Function | What it does |
|---|---|
| `setPins(dp, dm, dpu = -1)` | D+ and D- (two pins 0..7 of one port) and, if D-'s pull-up hangs on a pin, that pin. Before `begin()`; false if not such pins |
| `begin(vid = 0x1209, pid = 0x0001)` | Attaches (holds D+ and D- low for 300 ms, then lets go). False off the series and clock above, or without pins |
| `end()` | Detaches (holds D+ and D- low) |
| `connected()` | A host polled within `CH32RV_SOFTUSB_PRESENT_MS` (100 ms by default) |
| `flush()` | While a host is there, waits until what was queued has been taken |
| `read(buffer, size)` | Up to size bytes of what has arrived, at once, without waiting (as arduino-esp32's HardwareSerial); the count |

`read(buffer, size)` and `write(buffer, size)` get through it faster than a byte at a time (on a V003 59 bytes go back
in about 112 us; a byte at a time takes about 3.6 us a byte). A host's SET comes about 190 us before its next GET:
what is read and written by then rides in the next frame.

With no host, `write()` drops what it is given at once and sets D (bytes dropped) on the next data frame. With a host,
a full queue waits until there is room (as SerialDMSeq does).

## RAM and speed (build_opt.h)

Put them in the sketch folder's `build_opt.h`, one a line; they reach the library's C++ and its assembly alike (the
settings live in `src/internal/softusb_config.h`). The least RAM, for example:

```
-DCH32RV_SOFTUSB_OUT_SLOTS=1
-DCH32RV_SOFTUSB_IN_SLOTS=1
-DCH32RV_SOFTUSB_INWAIT_FLASH=1
-DCH32RV_SOFTUSB_RX_BUFFER_SIZE=32
-DCH32RV_SOFTUSB_TX_BUFFER_SIZE=32
```

| Setting | Default | RAM | Speed |
|---|---|---|---|
| `CH32RV_SOFTUSB_OUT_SLOTS` | 2 | 20 B each (1, 2 or 4) | about 5 % slower at 1 |
| `CH32RV_SOFTUSB_IN_SLOTS` | 2 | 20 B each (1 to 3) | about 5 % slower at 1 |
| `CH32RV_SOFTUSB_INWAIT_FLASH` | 0 | 48 B less RAM code at 1 | about 8 % slower (an IN's ACK is seen later) |
| `CH32RV_SOFTUSB_GET_BITS` | 0 | 26 B more at 1 | next to nothing with two IN slots |
| `CH32RV_SOFTUSB_RX_BUFFER_SIZE` / `_TX_BUFFER_SIZE` | 64 / 64 | powers of two | about half the speed at each halving (a frame carries less) |

Measured on the UIAPduino (V003, 2026-12-02, echo, the 512 B stack apart):

| Combination | Globals | RAM code | Echo |
|---|---|---|---|
| Defaults | 376 B | 632 B | about 15 KB/s |
| OUT 1, IN 1 | 336 B | 632 B | about 14 KB/s |
| + the ACK wait in flash | 336 B | 584 B | about 13 KB/s |
| + queues 32 / 32 (the example above) | 272 B | 584 B | about 7-8 KB/s |
| + queues 16 / 16 | 240 B | 584 B | about 3.5 KB/s |

The library's stack goes about 276 B deep (measured with a byte-at-a-time echo).

## How it works

- Receive: D-'s falling edge enters the EXTI interrupt; from the SYNC's changes it reads each bit's middle at absolute
  SysTick times (a loop counting instructions for 32 cycles drifted with the code's placement).
- Decide (in the interrupt, in packet order): it checks the token's address, follows the data toggle (DATA0 / DATA1)
  and numbers each SETUP. OUT DATA goes into a ring of four slots (a toggle seen before gets its ACK and is dropped);
  an IN takes the ready one of three slots, and the ACK moves to the next. NAK only when the slots are full or empty.
- Work (the software interrupt, a level lower): CRCs, requests and putting the next 8-byte replies in the slots ahead,
  as soon as a slot frees. The CRC goes by a byte table (512 B of flash); a frame's 8 bytes take one pass that makes
  the frame's CRC and the USB one and packs 4 words (about 900 cycles a chunk). RV32EC has no multiply either, and
  the compiler turned a slot's address (x20, x5) back into calls to `__mulsi3`: a shift behind an optimisation
  barrier now.
- Send: a slot holds the 12 bytes from the SYNC to the CRC; the NRZI and the bit stuffing are made as the cells go out
  (as rv003usb does; the work used to build 8 bytes into cells, about 2000 cycles a chunk, too late for the host's
  next IN, and NAKs went on). A cell's work is 7 instructions for a 0 and a 1 alike; after a sixth 1 a 0 is put into
  the bits and goes out next as any 0. A reply starts 118 cycles after the host packet's EOP was seen, a cell every
  32 cycles by SysTick. Each cell is written on the same cycle every time: the wait's overshoot (0..7 cycles) takes
  that many nops off. With the wait loop's 0..4 cycles of wobble left in, a hub's transaction translator lost about
  3 % of packets, and two cycles more of it stopped enumeration (2026-12-02). A trial with 10 instructions a cell made
  cells 1.9 % long through a run of 0s. The EOP's SE0 and J are written the same way: after a plain wait the last cell
  came out 1..5 cycles short and hosts behind a hub refused most packets. After DATA it stays in the interrupt for
  the host's ACK.
- At the interrupt's exit this vector's pending bit is cleared: the edges that went by while it ran (the packet's
  own, the EOP's, those of our reply) left it pending, and an empty interrupt of about 460 cycles followed every
  packet, eating the work's time. An edge after the clear makes it pending again.
- HSI: the keep-alive (an SE0 each millisecond) is timed; away from 48000 cycles, HSITRIM moves one step.
- Interrupt priorities: USB (EXTI 7..0) the most urgent, SysTick, USART1 and the software interrupt one level below
  (`ch32rv_priority.h`). Adding long work at the top level breaks USB.
- Bit stuffing is undone inside the receive loop too (the bit after six 1s is not stored): the bits arrive as bytes
  and the work's unstuffing (about 1170 cycles) is gone. SET 1.8 ms (2.0-2.5 before), the bench's softusb 10917 B/s
  (2026-12-02, UIAPduino). Whether this loop fits a bit's budget on V00x and others is not checked (receiving is not).
- RAM: 632 bytes of time-critical code (receiving, the cells and the EOP of sending, the wait for an ACK) run from
  RAM; deciding, the interrupt's way out, the start and end of sending, the keep-alive and the bus reset from flash.
  With .data 24, .bss 424 and Stack Size's default 512 B that is 1592 of a V003's 2048 B (the evening of 2026-12-02;
  1988 B that morning). The echo's stack went 316 B deep at most.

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

- The evening of 2026-12-02: the interrupt holds the CPU about 110 us an IN (the token, sending the DATA, waiting
  for the ACK), which leaves the task about 20 us (about 1000 cycles) an IN. Chunks are built lighter now (the CRC in
  32 bits, one CRC pass for the first chunk, a GET's SETUP recognised by its bits): a payload chunk 706 -> about 550
  cycles, a GET's first chunk ready 1504 -> 921 cycles after its SETUP, about 2.3 -> 1 NAK a GET; echo medians
  14.6 -> 15.9 KB/s each way (9 runs each, spread by the PC's load). Building the first chunk ahead of everything else
  took its NAK away but added more at chunks 1 and 2 (the first NAK's wait had let the task build chunks 0-2), so it
  is not in. The payload chunk's builder in RAM would need 176 B, more than a V003 has left (about 120 B).
- 2026-12-02: echoes (pyusb, 20000 bytes three times, 100000 once) at 13.7-15.7 KB/s each way, no transfer failing; a
  64-byte SET in 1.6 ms and a GET in 1.7 ms (medians). The bench's softusb case passes. CMD `B` into the bootloader
  (0.48-0.59 s) passed three times out of three.
- rv003usb's demo_hidapi on the same port (all handled in its interrupt), made to SET and GET the same 64-byte
  reports: SET 1.5-1.6 ms, GET 1.3-1.4 ms, 18.7-20.7 KB/s each way (63 bytes of payload); with 255-byte reports
  25.3 KB/s. A SET (10 transactions) is as fast, about 155 us a transaction (rv003usb about 147 us). The difference
  is a GET's start: the host's first IN comes about 20 us after its SETUP, before the first 8 bytes - the room among
  them - can be ready, and gets one NAK (about 65 us to the next IN). Making them ahead told an old room (tried: the
  host could send 4-6 bytes a frame, 9.3-9.7 KB/s). A convention with the length and the room at the frame's end, its
  first chunk made while idle, was tried too (with [ch32rv], 2026-12-02): that NAK went, the GET stayed at 1.7 ms,
  12.5-13.4 KB/s; with two chunks made ahead the NAKs moved on, 8.9-9.7 KB/s. That NAK is not what sets the speed;
  the convention stays.
- Timed inside the interrupt (2026-12-02): a transaction is mostly the low-speed wire's time (8 bytes of DATA alone
  about 67 us; an OUT about 135 us, an IN about 130 us), and a NAKed IN costs about 216 us to the next. A GET's SETUP
  comes about 190 us after the SET's status stage; what the sketch gets done in that time a byte at a time (reading
  the 59 bytes it took, writing the next ones), with 64-byte queues, sets what a round trip carries: one way alone,
  host to device 16.4 KB/s, device to host 13.7-13.9 KB/s (about 50 bytes a frame). A 128-byte send queue
  (`-DCH32RV_SOFTUSB_TX_BUFFER_SIZE=128`; on a V003 it fits with Stack Size down to 448 B) took device to host to
  about 54-58 bytes a frame, 14.5-16.8 KB/s. rv003usb's demo echoes inside its interrupt, with no such wait.
- Before the NRZI and stuffing were made as the cells go out (the morning of 2026-12-02): 8.5-11 KB/s each way, about
  nine NAKs a GET. Against the build before that (1105-1288 B/s, a few percent of control transfers failing with
  Pipe) the changes are the steady cells, how the toggle is followed and the number of slots.
- The receive and send queues are 64 bytes each (`CH32RV_SOFTUSB_RX_BUFFER_SIZE` / `_TX_BUFFER_SIZE`, powers of
  two); a frame carries up to one less. At 32 they take 64 B less RAM and the echo runs at about 8 KB/s.
- The balance of RAM and speed is set in the sketch's `build_opt.h` ("RAM and speed" below).
