# SerialSoftUSB (experimental)

A serial port over a low-speed USB device done in software, for a CH32V003 board whose USB lines go to GPIO
(UIAPduino Pro Micro CH32V003 V1.4: D+ on PD3, D- on PD4, D- pulled up to 3.3 V). It is a HID that needs no driver;
the bundled ch32rv's monitor is to read it (in progress).

```cpp
#include <SerialSoftUSB.h>

void setup() { SerialSoftUSB.begin(); }
void loop()  { while (SerialSoftUSB.available()) SerialSoftUSB.write(SerialSoftUSB.read()); }
```

**Experimental.** The convention (the frames) and the API may change as ch32rv's side is settled.

## Boards and conditions

- CH32V003 at CPU Clock 48 MHz with D+ on PD3 and D- on PD4 (the UIAPduino's wiring). Elsewhere `begin()` returns false.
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
| `begin(vid = 0x1209, pid = 0x0001)` | Attaches (holds D- low for 300 ms, then lets go). False off a V003 at 48 MHz |
| `end()` | Detaches (holds D- low) |
| `connected()` | A host polled within `CH32RV_SOFTUSB_PRESENT_MS` (100 ms by default) |
| `flush()` | While a host is there, waits until what was queued has been taken |

With no host, `write()` drops what it is given at once and sets D (bytes dropped) on the next data frame. With a host,
a full queue waits until there is room (as SerialDMSeq does).

## How it works

- Receive: D-'s falling edge enters the EXTI interrupt, which takes the time of the SYNC's changes and reads the middle
  of each bit by SysTick's absolute time (a loop counting instructions to 32 cycles drifted with where the code lay).
  Unstuffing and the CRC run in the software interrupt one level below.
- Send: a reply (ACK, NAK, DATA) starts 118 cycles after the host packet's EOP was seen, each cell timed by SysTick
  32 cycles apart; after a DATA the interrupt stays to take the host's ACK.
- HSI: the keep-alive (an SE0 every millisecond) is timed against 48000 cycles, and HSITRIM moved a step toward it.
- Priorities: the USB (EXTI 7..0) at the top, SysTick, USART1 and the software interrupt one level below
  (`ch32rv_priority.h`). A long handler at the top level breaks the USB.
- RAM: about 1.1 KB of receive and reply code runs from RAM (of the V003's 2 KB); the keep-alive and bus reset from flash.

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

## Checked (2026-12-01, UIAPduino behind a USB 2.0 hub on a PC)

- It enumerates and binds hid-generic the first time (three resets out of three).
- The echo (examples/SoftUsbEcho) brings 20000 bytes back intact, about 940 B/s each way; a poll (SET and GET) takes
  about 14 ms.
- Through the hub's TT, the PC sends SETUP and OUT data again about 30% of the time and 5-7% of the control transfers
  fail (Pipe and the like; the device sends no STALL; not yet explained). The frames' resending above absorbs them all.
- The bench's softusb case (an 8000-byte echo through pyusb) passes six runs out of six at 1105-1288 B/s with the next
  frame fixed at the first GET (2026-12-02; 970-1020 B/s before, fixed at the acknowledgement), with 4-25
  control transfers failed and resent. The ch32rv monitor's receiver read about 1000 B/s; the payload it saw replaced
  at frame starts came from SET and GET sharing one buffer, now separate.
- The receive and send queues are 32 bytes each (`CH32RV_SOFTUSB_RX_BUFFER_SIZE` / `_TX_BUFFER_SIZE`, powers of
  two). RAM is short: larger ones take from the stack (Stack Size's 512 B).
