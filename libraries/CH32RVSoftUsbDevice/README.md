# CH32RVSoftUsbDevice (experimental)

[日本語](README.ja.md)

A low-speed USB device done in software on CH32V003 and the CH32V00x family (V002 / V004 / V005 / V006 / V007, M007)
with the USB lines on GPIO. It carries a serial port (`SerialSoftUSB`) and HID classes (keyboard, mouse, gamepad, media keys, system control, your own report descriptor), all HIDs
that need no driver. The serial speaks [HID Serial](../../docs/guide/hid-serial.md); the bundled ch32rv's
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
- Uploads go through the board's HID bootloader or a debug probe on SWIO. The IDE uploads with no button to a sketch
  running SerialSoftUSB, or one that declares the DFU runtime ("Entering the bootloader" below).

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

```cpp
CH32RVSoftUsbDeviceConfig config;
config.product = "My Keyboard";
config.serialNumber = "0001";
SoftUsbDevice.begin(config);   // with SerialSoftUSB on it too, begin here
```

The strings are ASCII and must last while the device runs (string constants and the like: `begin()` keeps the
pointers).

## Entering the bootloader

A running sketch restarts into the bootloader on a host's request: D- is held low about 10 ms, then the board restarts
into the BOOT area with 0xB007B007 left at 0x20000780 (bootloaders that stay on the application's request:
[the UIAPduino's softreboot](../../bootloaders/uiapduino/README.md), [rv003usb's](../../bootloaders/rv003usb/README.md)).
An upload to the IDE's `ch32rv-hid://` port has ch32rv ask, then write to the bootloader that shows up at the same
position (how the bootloaders differ: [USB bootloaders](../../bootloaders/README.md)). The request comes one of two
ways:

| The sketch | The request | Cost on V003 |
|---|---|---|
| Runs SerialSoftUSB | The frame CMD `B` ([HID Serial](../../docs/guide/hid-serial.md)), always there | 228 bytes of flash |
| Declares `CH32RVSoftUsbDeviceDfuRuntime` | DFU_DETACH to its DFU runtime interface | 936 bytes of flash, 20 bytes of RAM |

The board restarts once the request's status stage is acknowledged (or at the host's next request, if that
acknowledgement was lost). A sketch with neither, a keyboard alone for one, is uploaded through the bootloader entered
by hand (the board's BOOT / RESET) or a debug probe.

```cpp
#include <CH32RVSoftUsbDeviceHid.h>
#include <CH32RVSoftUsbDeviceDfuRuntime.h>

CH32RVSoftUsbDeviceHidKeyboard keyboard;
CH32RVSoftUsbDeviceDfuRuntime dfu;   // declared last: the other interfaces keep their numbers
```

- The DFU runtime is one interface with no endpoint, named `CH32RV` (as CH32RVUsbDevice's DFU runtime). Windows gets
  WinUSB on it from Microsoft OS 2.0 descriptors (the device is then USB 2.01 and answers the BOS): no driver install.
  Its `DeviceInterfaceGUIDs` is the DFU runtime's GUID (`CH32RV_USB_DFU_RUNTIME_GUID`), by which ch32rv opens the
  interface. Not declared, none of its code is linked.
- With both, ch32rv sends DFU_DETACH.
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

## Writing your own function

The HID classes and `SerialSoftUSB` are built on parts a sketch or library can use too (`<CH32RVSoftUsbDevice.h>`), as
CH32RVUsbDevice's own-class parts:

- `CH32RVSoftUsbDeviceFunction`: the base of every function (one interface). A derived class passes its type to the
  protected constructor; declaring the object adds it to `SoftUsbDevice` before `begin()`. `interfaceNumber()` is the
  order it was declared in, `endpoint()` its interrupt IN endpoint (`interfaceNumber() + 1`).
- `CH32RVSoftUsbFunctionType`: the class's table in flash: its descriptors (`descriptor`, `descriptorLength`,
  `endpointOffset`), a HID report descriptor or nullptr, and the hooks `setup`, `outData`, `packReply` and `reset`,
  called from the software interrupt. `setup` answers through `SoftUsbDevice.reply()`, `replyStream()` or `statusIn()`,
  or returns false to STALL.
- `CH32RVSoftUsbPacket`: one interrupt IN packet as the bus sends it, which `SoftUsbDevice.sendInterruptIn(ep, packet,
  data, len)` fills and the caller keeps until `interruptInBusy(ep)` is false.
- `CH32RVSoftUsbDeviceHidClass` (`<CH32RVSoftUsbDeviceHid.h>`): the base of the HID classes above, with `protocol()`,
  `ready()` and `begin()`.

## Size

UIAPDUINO_V003_V14 (V003, Clang, -Oz LTO), the least sketch that reads one pin. RAM is the globals, the 816 B of USB
receive / send code in RAM included (the stack apart). A sketch with nothing on it is 992 B / 16 B.

| On the device | flash | RAM |
|---|---|---|
| `SerialSoftUSB` (echo) | 8612 B | 1128 B |
| keyboard (`tapUsage`) | 7276 B | 1100 B |
| keyboard (`write(text)`, the US layout included) | 8436 B | 1100 B |
| mouse | 7176 B | 1092 B |
| gamepad | 7196 B | 1096 B |
| `SerialSoftUSB` and a keyboard (`write(text)`) | 10700 B | 1180 B |
| keyboard and mouse | 7492 B | 1144 B |
| media keys and a custom one | 7460 B | 1172 B |
| system control | 7196 B | 1092 B |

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

On the UIAPduino (V003; echo; the 512 B stack apart):

| Combination | Globals | RAM code | Echo |
|---|---|---|---|
| The fastest example above | 384 B | 864 B | about 15 KB/s |
| OUT 1, IN 1 | 344 B | 864 B | about 14 KB/s |
| + the ACK wait in flash | 344 B | 816 B | about 13 KB/s |
| + queues 32 / 32 | 280 B | 816 B | about 7-8 KB/s |
| + queues 16 / 16 | 248 B | 816 B | about 3.5-4 KB/s |
| + queues 8 / 8 (the defaults) | 232 B | 816 B | about 1.7 KB/s |
| + queues 4 / 4 | 224 B | 816 B | about 0.7 KB/s |

4 / 4 works too, but it saves only 8 B more for less than half the speed, so the defaults stop at 8 / 8.

The echo's stack goes about 310 B deep with the host sending.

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
  (as rv003usb does). A cell's work is 7 instructions for a 0 and a 1 alike; after a sixth 1 a 0 is put into
  the bits and goes out next as any 0. A reply starts 118 cycles after the host packet's EOP was seen, a cell every
  32 cycles by SysTick. Each cell is written on the same cycle every time: the wait's overshoot (0..7 cycles) takes
  that many nops off. A hub's transaction translator loses packets when the cells wobble by a few cycles. The EOP's SE0 and J are written the same way. After DATA it stays in the interrupt for
  the host's ACK.
- At the interrupt's exit this vector's pending bit is cleared: the edges that went by while it ran (the packet's
  own, the EOP's, those of our reply) would leave it pending, and an empty interrupt of about 460 cycles would follow every
  packet, eating the work's time. An edge after the clear makes it pending again.
- HSI: the keep-alive (an SE0 each millisecond) is timed; away from 48000 cycles, HSITRIM moves one step.
- Interrupt priorities: USB (EXTI 7..0) the most urgent, SysTick, USART1 and the software interrupt one level below
  (`ch32rv_priority.h`). Adding long work at the top level breaks USB.
- Bit stuffing is undone inside the receive loop too (the bit after six 1s is not stored): the bits arrive as bytes
  and the work needs no unstuffing pass.
- RAM: 864 bytes of time-critical code (receiving, the cells and the EOP of sending, the wait for an ACK) run from
  RAM; deciding, the interrupt's way out, the start and end of sending, the keep-alive and the bus reset from flash.
  With .data 24, .bss 432 and Stack Size's default 512 B that is 1832 of a V003's 2048 B.

## The convention (frames)

The host talks [HID Serial](../../docs/guide/hid-serial.md) (frames in a 64-byte feature report, usage page 0xFF32, usage
0x52). It does not depend on how a device implements USB, so it has its own document.
