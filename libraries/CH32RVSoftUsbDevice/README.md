# CH32RVSoftUsbDevice (experimental)

[日本語](README.ja.md)

A low-speed USB device done in software on CH32V003 and the CH32V00x family (V002 / V004 / V005 / V006 / V007, M007)
with the USB lines on GPIO. It carries a serial port (`SerialSoftUSB`) and HID classes (keyboard, mouse, gamepad, media keys, system control, your own report descriptor), all HIDs
that need no driver. The serial speaks [HID Serial](../../docs/hid-serial.md); the bundled ch32rv's
`monitor --source hid` reads it.

```cpp
#include <SerialSoftUSB.h>

void setup()
{
    SerialSoftUSB.begin();   // D+ PD3, D- PD4, D-'s pull-up from PD5 (other wiring: setPins() first)
}
void loop()  { while (SerialSoftUSB.available()) SerialSoftUSB.write(SerialSoftUSB.read()); }
```

**Experimental.** The convention (the frames) and the API may change as ch32rv's side is settled.

Its shape is CH32RVUsbDevice's. The USB device itself (the standard requests, the descriptors, the pins) is
`SoftUsbDevice` (type `CH32RVSoftUsbDevice`, `CH32RVSoftUsbDevice.h`), and the functions are declared on it: one
interface each, numbered in the order they are declared. `SerialSoftUSB` (type `CH32RVSoftUsbDeviceHidSerial`) is the
one the library provides, linked only when a sketch names it. `SerialSoftUSB.begin()` starts `SoftUsbDevice`; a
sketch without the serial calls `SoftUsbDevice.begin()`.

## Examples

- [SoftUsbEcho](examples/SoftUsbEcho/README.md): what you send comes back; the smallest example.
- [SoftUsbOledMonitor](examples/SoftUsbOledMonitor/README.md): lines you send on an SH1106 OLED, numbers on a bar graph
  (uses the TinyGFX library).
- [SoftUsbKeyboard](examples/SoftUsbKeyboard/README.md): a keyboard that types when a pin goes to GND; Caps Lock on
  the LED.
- [SoftUsbSerialKeyboard](examples/SoftUsbSerialKeyboard/README.md): two functions, the HID serial (an echo) and a keyboard that types a line on KEY (the WeAct CH32V006F8U6 CoreBoard's KEY and LED).
- [SoftUsbBootloader](examples/SoftUsbBootloader/README.md): swaps the board's HID bootloader (the UIAPduino's, rv003usb's) from the board alone, without a debug probe.

## Boards and conditions

- CH32V003, V002, V004, V005, V006, V007 and M007 at CPU Clock 48 MHz. Elsewhere `begin()` returns false.
- D+ and D- on two pins 0..7 of one port, D- pulled up to 3.3 V by 1.5 kohm (a fixed resistor, or from a pin driven
  high to attach). The pins come from `setPins(dp, dm, dpu)`, else the board (the variant's `PIN_USB_DP` /
  `PIN_USB_DM` / `PIN_USB_DPU`; the UIAPduino's PD3 / PD4), else the library's default: rv003usb's wiring (D+ PD3, D-
  PD4, D-'s pull-up from PD5), the one [rv003usb's bootloaders](../../bootloaders/rv003usb/README.md) take.
  `CH32RV_SOFTUSB_DEFAULT_DP` / `_DM` / `_DPU` in build_opt.h change it. On a package without PD3 and the like, call
  `setPins()` first.
- Boards it talks to a host on: the UIAPduino (V003, PD3 / PD4, D-'s pull-up fixed) and the WeAct CH32V006F8U6
  CoreBoard (V006, the default pins;
  [WeActCH32V006F8U6Basic](../CH32RV/examples/08.Boards/WeActCH32V006F8U6/WeActCH32V006F8U6Basic/README.md)). M007, V002, V004, V005 and
  V007 are built only (the V006's receiver and transmitter).
- SerialSoftUSB owns the EXTI 7..0 vector. `attachInterrupt()` on another pin of it still works: the USB interrupt hands
  those lines to the core's dispatch when it ends (late by the USB work).
- The USB ids default to pid.codes' test pair (`1209:0001`). A product names its own with `begin(vid, pid)`.
- Uploads go through the board's HID bootloader or a debug probe on SWIO. The device carries a DFU runtime interface by
  default ("Entering the bootloader" below), so the IDE uploads to a sketch running the software USB with no button.

## API

A `Stream` (`available()`, `read()`, `peek()`, `write()`, `print()`, ...), with arduino-esp32's `printf()` too.

| Function | What it does |
|---|---|
| `setPins(dp, dm, dpu = -1)` | D+ and D- (two pins 0..7 of one port) and, if D-'s pull-up hangs on a pin, that pin. Before `begin()`; false if not such pins |
| `begin(vid = 0x1209, pid = 0x0001)` | Attaches (`SoftUsbDevice.begin(vid, pid)`: holds D+ and D- low for 300 ms, then lets go). False off the series and clock above, or without pins |
| `end()` | Detaches (holds D+ and D- low) |
| `connected()` | A host polled within `CH32RV_SOFTUSB_PRESENT_MS` (100 ms by default) |
| `flush()` | While a host is there, waits until what was queued has been taken |
| `read(buffer, size)` | Up to size bytes of what has arrived, at once, without waiting (as arduino-esp32's HardwareSerial); the count |

`read(buffer, size)` and `write(buffer, size)` get through it faster than a byte at a time (on a V003 59 bytes go back
in about 112 us; a byte at a time takes about 3.6 us a byte). A host's SET comes about 190 us before its next GET:
what is read and written by then rides in the next frame.

With no host, `write()` drops what it is given at once and sets D (bytes dropped) on the next data frame. With a host,
a full queue waits until there is room (as SerialDMSeq does).

## The device's names and ids

`SoftUsbDevice.begin(config)` with a `CH32RVSoftUsbDeviceConfig` sets the USB ids and strings. Its fields and
defaults are CH32RVUsbDevice's `CH32RVUsbDeviceConfig`'s.

| Field | Default |
|---|---|
| `vid` / `pid` | `0x1209` / `0x0001` (pid.codes' test pair; a product names its own) |
| `deviceVersion` | `0x0100` |
| `manufacturer` | `"ch32-riscv-ug"` |
| `product` | the part number (`"CH32V003F4U6"` ...; the series when the Part Number is ANY) |
| `serialNumber` | none |
| `maxPowerMilliamps` | 100 |
| `dfuRuntime` | true (a DFU runtime interface added last; "Entering the bootloader" below) |

```cpp
CH32RVSoftUsbDeviceConfig config;
config.product = "My Keyboard";
config.serialNumber = "0001";
SoftUsbDevice.begin(config);   // with SerialSoftUSB on it too, begin here
```

The strings are ASCII and must last while the device runs (string constants and the like: `begin()` keeps the
pointers).

## Entering the bootloader

`begin()` adds a DFU runtime interface after the declared functions (no endpoint, named `CH32RV`, as CH32RVUsbDevice's
DFU runtime). A host's DFU_DETACH to it is answered, then D- is held low about 10 ms and the board restarts into the
BOOT area with 0xB007B007 left at 0x20000780 (bootloaders that stay on the application's request:
[the UIAPduino's softreboot](../../bootloaders/uiapduino/README.md), [rv003usb's](../../bootloaders/rv003usb/README.md)).
An upload to the IDE's `ch32rv-hid://` port has ch32rv send it, then write to the bootloader that shows up at the same
position (how the bootloaders differ: [USB bootloaders](../../bootloaders/README.md)). It works whatever the sketch's functions are (a keyboard alone too).

- Windows gets WinUSB on it from Microsoft OS 2.0 descriptors (the device is USB 2.01 and answers the BOS): no driver
  install. Its DeviceInterfaceGUIDs is the DFU runtime's GUID (`CH32RV_USB_DFU_RUNTIME_GUID`), by which ch32rv opens
  the interface.
- It costs 632 bytes of flash and 16 bytes of RAM on V003. `CH32RVSoftUsbDeviceConfig::dfuRuntime = false` leaves the
  interface out (the code stays).
- With a bootloader that does not stay on the application's request (the factory ones), the sketch just starts again.

## HID classes

`#include <CH32RVSoftUsbDeviceHid.h>`. The function names, the report types and the constants
(`CH32RV_USB_HID_KEY_A`, `CH32RV_USB_DEVICE_MOD_LEFT_SHIFT`, `CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP` ...) are
CH32RVUsbDevice's: with `CH32RVUsbDevice` in the type names changed to `CH32RVSoftUsbDevice`, a sketch runs on either.

```cpp
#include <CH32RVSoftUsbDeviceHid.h>

CH32RVSoftUsbDeviceHidKeyboard keyboard;   // declared: on SoftUsbDevice

void setup() { SoftUsbDevice.begin(); pinMode(PC0, INPUT_PULLUP); }
void loop()
{
    if (digitalRead(PC0) == LOW) {
        keyboard.write("hello\n");
        delay(500);
    }
}
```

| Class | Functions | Report |
|---|---|---|
| `CH32RVSoftUsbDeviceHidKeyboard` | `sendReport`, `pressUsage`, `releaseUsage`, `releaseAll`, `tapUsage`, `pressKey`, `tapKey`, `write(text)`, `setLayout`, `ledState()` | the boot keyboard (modifiers, reserved, 6 keys); a BIOS takes it |
| `CH32RVSoftUsbDeviceHidMouse` | `sendReport`, `move`, `wheel`, `press`, `release`, `releaseAll`, `click`, `buttons()` | the boot mouse and a wheel (5 buttons) |
| `CH32RVSoftUsbDeviceHidGamepad` | `sendReport`, `send(x, y, z, rz, rx, ry, hat, buttons)`, `releaseAll` | 6 axes, the hat, 12 buttons in 8 bytes |
| `CH32RVSoftUsbDeviceHidConsumerControl` | `press`, `release`, `click`, `sendUsage`, `usage()` | media keys (Consumer page usages 0 to 0x3FF, 2 bytes) |
| `CH32RVSoftUsbDeviceHidSystemControl` | `press`, `release`, `click`, `sendUsage`, `usage()` | power down, standby, wake (`CH32RV_USB_DEVICE_SYSTEM_CONTROL_*`, 1 byte) |
| `CH32RVSoftUsbDeviceHidCustom` | the report descriptor to its constructor, `sendReport(data, length, reportId = 0)` | your own descriptor; up to 8 bytes, the report ID included |

All of them: `protocol()` (1 report, 0 boot, which a BIOS chooses), `ready()` (the host has taken the last report),
`begin()` (nothing to do: the device begins).

- Each class has an interface and an interrupt IN endpoint of its own, its reports without a report ID (the shape of
  CH32RVUsbDevice's `enableOwnInterface()`). A low-speed device has two interrupt endpoints besides EP0, so a device
  carries two of these functions: `SerialSoftUSB` and one class, or two classes. With a third that has an interrupt
  endpoint, `begin()` returns false.
- A report is at most 8 bytes (one low-speed packet), so the gamepad has 12 buttons (CH32RVUsbDevice's has 32).
  CH32RVUsbDevice's NKRO (29 bytes) does not fit and is not here; its vendor data channel (`HidVendor`) is what
  `SerialSoftUSB` does.
- The host takes a report every 8 to 10 ms. A send waits for the one before to be taken, up to `timeoutMs` (100 ms by
  default); it returns false at the timeout or while the device is not configured (`SoftUsbDevice.configured()`).
- `write()`, `tapKey()` and `pressKey()` turn characters into keys with a keyboard layout (about 1 KB of flash each,
  linked when named); US by default.
- `ledState()` is the LEDs (Num, Caps, Scroll, Compose, Kana) the host last sent.

## Size

UIAPDUINO_V003_V14 (V003, Clang, -Oz LTO), the least sketch that reads one pin. RAM is the globals, the 584 B of USB
receive / send code in RAM included (the stack apart). A sketch with nothing on it is 992 B / 16 B.

| On the device | flash | RAM |
|---|---|---|
| `SerialSoftUSB` (echo) | 8268 B | 880 B |
| keyboard (`tapUsage`) | 6956 B | 852 B |
| keyboard (`write(text)`, the US layout included) | 8116 B | 852 B |
| mouse | 6856 B | 844 B |
| gamepad | 6884 B | 848 B |
| `SerialSoftUSB` and a keyboard (`write(text)`) | 10396 B | 932 B |
| keyboard and mouse | 7172 B | 896 B |
| media keys and a custom one | 7140 B | 924 B |
| system control | 6880 B | 844 B |

## RAM and speed (build_opt.h)

The defaults are the combination with the least RAM (the echo runs at about 1.7 KB/s, about a seventh of a 115200-baud
UART). When speed matters, change them in the sketch folder's `build_opt.h`, one a line; they reach the library's C++
and its assembly alike (the settings live in `src/internal/softusb_config.h`). The fastest, for example (about 150 B
more RAM and 48 B more RAM code):

```
-DCH32RV_SOFTUSB_OUT_SLOTS=2
-DCH32RV_SOFTUSB_IN_SLOTS=2
-DCH32RV_SOFTUSB_INWAIT_FLASH=0
-DCH32RV_SOFTUSB_RX_BUFFER_SIZE=64
-DCH32RV_SOFTUSB_TX_BUFFER_SIZE=64
```

| Setting | Default | RAM | Speed |
|---|---|---|---|
| `CH32RV_SOFTUSB_OUT_SLOTS` | 1 | 20 B each (1, 2 or 4) | about 5 % faster at 2 |
| `CH32RV_SOFTUSB_IN_SLOTS` | 1 | 20 B each (1 to 3) | about 5 % faster at 2 |
| `CH32RV_SOFTUSB_INWAIT_FLASH` | 1 | 48 B more RAM code at 0 | about 8 % faster at 0 (an IN's ACK is seen sooner) |
| `CH32RV_SOFTUSB_GET_BITS` | 0 | 26 B more at 1 | next to nothing with two IN slots |
| `CH32RV_SOFTUSB_RX_BUFFER_SIZE` / `_TX_BUFFER_SIZE` | 8 / 8 | powers of two (up to 128) | about twice the speed at each doubling (a frame carries more: up to one less than the queue) |

Measured on the UIAPduino (V003, 2026-12-02; 8 / 8 and 4 / 4 by the bench's softusb case on 2026-12-04; echo, the 512 B
stack apart):

| Combination | Globals | RAM code | Echo |
|---|---|---|---|
| The fastest example above (the defaults until 2026-12-03) | 376 B | 632 B | about 15 KB/s |
| OUT 1, IN 1 | 336 B | 632 B | about 14 KB/s |
| + the ACK wait in flash | 336 B | 584 B | about 13 KB/s |
| + queues 32 / 32 | 272 B | 584 B | about 7-8 KB/s |
| + queues 16 / 16 | 240 B | 584 B | about 3.5-4 KB/s |
| + queues 8 / 8 (the defaults) | 224 B | 584 B | about 1.7 KB/s |
| + queues 4 / 4 | 216 B | 584 B | about 0.7 KB/s |

4 / 4 works too, but it saves only 8 B more for less than half the speed, so the defaults stop at 8 / 8.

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

The host talks [HID Serial](../../docs/hid-serial.md) (frames in a 64-byte feature report, usage page 0xFF32, usage
0x52). It does not depend on how a device implements USB, so it has its own document.

## Checked (UIAPduino behind a USB 2.0 hub's transaction translator)

- The evening of 2026-12-02: the interrupt holds the CPU about 110 us an IN (the token, sending the DATA, waiting
  for the ACK), which leaves the task about 20 us (about 1000 cycles) an IN. Chunks are built lighter now (the CRC in
  32 bits, one CRC pass for the first chunk, a GET's SETUP recognised by its bits): a payload chunk 706 -> about 550
  cycles, a GET's first chunk ready 1504 -> 921 cycles after its SETUP, about 2.3 -> 1 NAK a GET; echo medians
  14.6 -> 15.9 KB/s each way (9 runs each, spread by the PC's load). Building the first chunk ahead of everything else
  took its NAK away but added more at chunks 1 and 2 (the first NAK's wait had let the task build chunks 0-2), so it
  is not in. The payload chunk's builder in RAM would need 176 B, more than a V003 has left (about 120 B).
- 2026-12-02: echoes (pyusb, 20000 bytes three times, 100000 once) at 13.7-15.7 KB/s each way, no transfer failing; a
  64-byte SET in 1.6 ms and a GET in 1.7 ms (medians). The bench's softusb case passes.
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
- The speeds above were measured with 64-byte queues (the defaults until 2026-12-03); the defaults now (8 bytes each)
  run at about 1.7 KB/s. The balance of RAM and speed is set in the sketch's `build_opt.h` ("RAM and speed" above).
