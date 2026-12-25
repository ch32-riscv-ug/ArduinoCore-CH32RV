# CH32RVUsbHost — the chip's own USB as a host

[日本語](README.ja.md)

Keyboards, mice and other HID, USB serial (CDC-ACM and FTDI / CP210x / CH34x /
PL2303), MIDI, mass storage, vendor bulk interfaces and smart card readers
(CCID), through a hub too.

The API is that of EspUsbHost, the same author's ESP32 library, with
`EspUsbHost` -> `CH32RVUsbHost` and `ESP_USB_HOST_` -> `CH32RV_USB_HOST_`.

```cpp
#include <CH32RVUsbHost.h>

CH32RVUsbHost usb;

void setup() {
  Serial.begin(115200);
  usb.onDeviceConnected([](const CH32RVUsbHostDeviceInfo &d) { usb.printDeviceInfo(d.address); });
  usb.onKeyboard([](const CH32RVUsbHostKeyboardEvent &e) { if (e.pressed && e.ascii) Serial.print((char)e.ascii); });
  if (!usb.begin()) {
    Serial.println(usb.lastErrorName());
  }
}
void loop() { deliverEvents(); }   // the callbacks run here; the stack runs after loop() and inside delay()
```

## Support

| Series | Port | Notes | Peer test |
|---|---|---|---|
| CH32X035 R8T6 / C8T6 / G8U6 / G8R6 | USBFS (PC16 / PC17) | | ● |
| CH32X035 F8U6 / F7P6 / D8U6, CH32X033 | - (no host in silicon) | `begin()` says `Unsupported` | |
| CH32V203 / V208 | USBFS (PB6 / PB7) | | |
| CH32V103 | USB (the older USBFS IP, PA11 / PA12) | CPU Clock 48 / 72 MHz (48 MHz from the PLL) | |
| CH32V303 / V305 / V307 / V317 | USBFS (PA11 / PA12). V305 / V307 / V317: the first-generation USBHS with `CH32RV_USB_HOST_PORT_HIGH_SPEED` (PB6 / PB7, needs HSE) | | |
| CH32V205, CH32M030, CH32H415 / H416 / H417 | USBFS (PA11 / PA12). V205 and H41x: USBHS with `CH32RV_USB_HOST_PORT_HIGH_SPEED` (H41x: PB8 / PB9, shared with SWD) | 48 MHz is made as for the device (V205 and H41x from the USBHS PLL, M030 from the 144 MHz PLL) | |
| CH32H416 / H417 (also) | USBSS with `CH32RV_USB_HOST_PORT_SUPER_SPEED`: USB 3 at 5 Gbit/s only | | |
| CH32V407 / V467 | USBHS1 (default, `HIGH_SPEED`), USBHS2 (`HIGH_SPEED_2`) | | ● (USBHS1, high speed) |
| CH32X305 / X315 | USBHS (default) | | |
| CH32L103 / M103 | USBFS (PA11 / PA12) | The 8 MHz CPU Clock cannot make 48 MHz and `begin()` fails: choose 48 / 72 / 96 MHz | |
| other series | - | `begin()` says `Unsupported` | |

● Peer test: the series runs the peer tests in [tests/peer/usb/host](../../tests/peer/usb/host/)
(usb-peer-host / usb-peer-host-classes: HID, CDC, MSC, MIDI, vendor, CCID) on the test bench, against
an ESP32-S3 (X035) or an ESP32-P4 (V407) running EspUsbDevice. Every series in the table is built in CI.

Which X035 parts have a host is the datasheet's part table, and `begin()`
checks it on the chip: whether BASE_CTRL's host-mode bit sets (it does not on
an F8U6).

**The board supplies VBUS.** The chip cannot switch it. Starting the host does
not set up a Type-C source's CC circuit or switch the board's external supply.

### Ports and speed

`begin()` starts on the series' default port; `CH32RVUsbHostConfig` picks
another (EspUsbHost's `EspUsbHostConfig.port`):

```cpp
CH32RVUsbHostConfig config;
config.port = CH32RV_USB_HOST_PORT_HIGH_SPEED;   // DEFAULT / HIGH_SPEED / FULL_SPEED / HIGH_SPEED_2 (V407 / V467's USBHS2)
                                                 // / SUPER_SPEED (H416 / H417's USBSS)
usb.begin(config);                               // a port the part lacks: Unsupported
```

On the second-generation USBHS (V407 / V467, X305 / X315, V205, H41x) a
high-speed device runs at high speed, and full- and low-speed devices at
theirs when attached directly; `CH32RVUsbHostDeviceInfo::speed` is
`CH32RV_USB_HOST_SPEED_HIGH` (2). On the series whose default port is high
speed (V407 / V467, X305 / X315) the receive buffers hold a 512-byte packet
(`CH32RV_USB_HOST_MAX_PACKET`; the default rings grow with it). Where the
default is full speed (V205, H41x, V30x) they stay full speed's 64 bytes, so
a sketch on that port grows by nothing; only when a sketch picks the high-speed
(or H416 / H417's SuperSpeed) port does that port's driver take heap buffers
for endpoints with larger packets (CDC, MIDI, vendor, CCID; 1024 bytes at
SuperSpeed; HID reports stay within 64 bytes).

- High speed needs the crystal (HSE); the driver starts it and keeps HSI only
  on a board without one (then only short packets get through).
- Full- and low-speed devices behind a high-speed hub go through the hub's
  transaction translator by split transactions (the controller sends the
  SPLIT token, the driver runs the start and complete splits), with a single
  or a multi TT alike. Not there: CLEAR_TT_BUFFER after a transfer cut off in
  the hub, and isochronous OUT of more than 188 bytes.
- Between two H417s on SuperSpeed (one the host, one the device) about one
  packet in 100 000 arrives damaged. Bulk, interrupt and control transfers send
  it again; an isochronous stream loses it. Both boards need the same version
  of this core. The link trains three times, so it comes up a little later
  than to other devices.
- The SuperSpeed host sends ITPs only while an isochronous endpoint is open.
- H41x's USBHS is PB8 / PB9, the SWD pins: after `begin()` a debugger cannot
  attach (until a reset).
- X305 / X315 without HSE can only trim HSI to a host's SOF, so a host there
  needs HSE.
- NYET after an OUT counts as accepted, and no PING is sent (the device NAKs
  until it has room).

The first-generation USBHS (V305 / V307 / V317's `HIGH_SPEED`, PB6 / PB7) is a
high-speed host too. Its PHY's PLL comes from the crystal only, so it needs
HSE (the Clock Source menu's crystal; 8 MHz when HSE is not chosen there).
Its SPLIT register is 12 bits
with no description of its fields, so full- and low-speed devices behind a
high-speed hub are not handled there (their endpoints do not open). V30x's
class buffers stay full speed's 64 bytes (a sketch on USBFS alone grows by
nothing); an endpoint with 512-byte high-speed packets gets heap buffers when
it opens (CDC, MIDI, vendor, CCID; HID reports stay within 64 bytes).

On every port only the driver of the port a sketch picks is linked (`begin()`
picks it in the sketch; with a constant port the others stay out).

On H416 / H417, `SUPER_SPEED` runs the USBSS controller as a SuperSpeed
(USB 3, 5 Gbit/s) host. It
takes SuperSpeed only: a USB 2.0 device, or the USB 2.0 half of a USB 3 hub,
on the same connector belongs to the USBHS controller (`HIGH_SPEED`), a host
of its own; the two do not run together yet. `speed` is
`CH32RV_USB_HOST_SPEED_SUPER` (3), and the USBSS driver takes heap buffers
for endpoints with 1024-byte packets (`CH32RV_USB_HOST_MAX_PACKET` stays full
speed's 64). The stack's SuperSpeed part (the BOS / SET_SEL enumeration, route
strings, SuperSpeed hubs, the 1024-byte descriptor windows a 512-byte EP0
needs) is linked only when a sketch picks `SUPER_SPEED` too: a sketch on the
full-speed port is as large as on any full-speed series (HID report
descriptors up to 256 bytes).

- Control, bulk, interrupt and isochronous (Mult included) endpoints, one
  packet per transaction for now; SuperSpeed hubs (route strings, hub depth);
  U1 / U2 accepted from the device after SET_SEL (build with
  `-DCH32RV_USB_HOST_SS_LINK_PM=0` to keep every link in U0).
- No streams: the controller has no Stream ID field, so a UAS interface does
  not work (a mass-storage device's BOT interface does).

`Serial` in the examples is the board's hardware UART (115200 baud), not the
hosted USB port.

The parts, D+/D−, VBUS, the UART wiring and building are in the
[shared example guide](examples/README.md). Check the first connection with
[DeviceInfo](examples/DeviceInfo/README.md).

## What it does

- **Devices**: connect / disconnect callbacks, descriptors, strings,
  interfaces, endpoints, control transfers (`vendorControlTransfer` /
  `vendorControlIn` / `vendorControlOut`), hubs (one level, port status and
  power).
- **HID**: keyboards (16 layouts, the Caps / Num / Scroll Lock LEDs), mice
  (fields placed from the report descriptor), consumer / system control,
  gamepads, vendor reports, raw input, report descriptors, output / feature
  reports, boot / report protocol.
- **CDC serial**: `CH32RVUsbHostCdcSerial` (a Stream) or `sendSerial` /
  `onSerialData`. Baud rate, data format, DTR / RTS.
- **MIDI**: a receive callback; sending notes, CC, program, pressure, pitch
  bend and SysEx.
- **Mass storage**: INQUIRY, capacity, REQUEST SENSE, TEST UNIT READY, block
  reads and writes, LUN selection. No file system (blocks only).
- **Vendor (bulk)**: open with `vendorOpen`, then `vendorWrite` / `vendorRead`
  / `onVendorData`.
- **CCID**: power, ATR, APDU (the response's SW comes apart in `statusWord`,
  as in EspUsbHost), escape, slot state, card insertion and removal.
- **USB audio**: UAC1 / UAC2 PCM streams (`getAudioStreams` /
  `audioInputStart` / `onAudioData` / `audioOutputStart` / `audioSend`).
- **USB video**: UVC cameras (uncompressed YUY2 / NV12 and MJPEG,
  isochronous and bulk) as frames (`getVideoStreams` / `videoStart` /
  `onVideoFrame` / `videoStats`).
- **USB network**: CDC-NCM and CDC-ECM devices (USB Ethernet adapters, an
  ESP32's or a CH32RV's NCM device) as raw Ethernet frames (`networkOpen` /
  `networkWriteFrame` / `onNetworkFrame` / `networkReadFrame`).

## Differences from EspUsbHost

- Callbacks are `CH32RVCallback`: a function or a lambda capturing up to two
  pointers (`[this]` and the like), no heap (not `std::function`). `on*()` is
  one per event; EspUsbHost 2.6's `add*Listener()` / `removeListener()` are
  here for the keyboard, mouse, consumer and system control, gamepad, MIDI and
  connections (not `addKeyboardStateListener()`: there is no keyboard-state
  event), at most 4 of an event, costing nothing until one is added.
- There are no task settings. The stack runs after `loop()` and inside
  `delay()`, and the waiting APIs run it while they wait. Callbacks are called
  from `deliverEvents()`, which the sketch calls (never inside `delay()` or an
  interrupt), and may call the waiting APIs. Until then reports, received data
  and packets wait in the stack's buffers (a full one holds the device off),
  and up to 4 connections and disconnections queue.
- Audio covers PCM streams in and out, the feedback endpoint, and Feature
  Unit mute and volume.
- Video takes one camera's frames (no camera controls - brightness and the
  like - and no still images yet).
- USB networking: one device at a time, and an NCM block carries one frame
  when it is sent. The IP stack on top (`networkAttachNetif()`) is for the
  Network library's series only (those with an Ethernet MAC).
- MSC's file system is `CH32RVUsbHostMscFS` (shaped as `EspUsbHostMscFS`, see MSC below). There is no ESP32 VFS, so no host `mscMount()`.
- One vendor bulk interface and one CCID interface can be open at a time.
- USB serial's receive ring is sized as EspUsbHost's, `setRxBufferSize(size)`
  (from the heap, before `begin()` or after `end()`, 66 .. 65535 bytes) and
  `rxBufferSize()`. Without the heap, `CH32RVUsbHostCdcSerial::setBuffer()`
  takes the sketch's own array ("Sizes and errors" below).
- Errors are `CH32RVUsbHostError`, not `esp_err_t`. ESP32's task / PHY /
  channel settings do not carry over.

Sharing the API's vocabulary does not mean every feature of the current
EspUsbHost is here. The [public header](src/CH32RVUsbHost.h) in this repository
is what defines the API.

## Lifecycle and callbacks

| API | Meaning |
|---|---|
| `begin()` / `end()` | Start / stop the controller and the host stack. Check the result and `lastErrorName()` |
| `ready()` | The host has started; not that a device has enumerated |
| `task()` | Moves the host along explicitly, inside long computations |
| `onDeviceConnected()` / `onDeviceDisconnected()` | A device connected / disconnected (`droppedDeviceEvents()`: those that did not fit before a `deliverEvents()`) |
| `deviceCount()` / `getDevices()` / `getDevice()` | The connected devices and their addresses |

Each `on*()` is one slot; registering again replaces it. A lambda may capture
up to two pointers (`[this]`); keep other state in static variables.

### More receivers of an event: `add*Listener()`

For a library that wants an event without taking the sketch's `on*()` slot
(an input bridge, a MIDI router), EspUsbHost 2.6's listeners:

```cpp
CH32RVUsbHostListenerId id = usb.addKeyboardListener([this](const CH32RVUsbHostKeyboardEvent &e) { take(e); });
// ...
usb.removeListener(id);
```

| Function | Event |
|---|---|
| `addKeyboardListener()` / `addMouseListener()` / `addConsumerControlListener()` / `addSystemControlListener()` / `addGamepadListener()` | The HID events of `onKeyboard()` and the rest |
| `addMidiMessageListener()` | `onMidiMessage()`'s |
| `addDeviceConnectedListener()` / `addDeviceDisconnectedListener()` | `onDeviceConnected()` / `onDeviceDisconnected()`'s |
| `removeListener(id)` | Takes one out (false for an id not in use) |

- Each listener gets every event after the `on*()` callback, in the order
  added; the event is valid only during the call (copy what you keep). At
  most `CH32RV_USB_HOST_MAX_LISTENERS_PER_EVENT` (4) of an event: 0 when full
  or the callback is empty. `on*()` keeps working, also set again afterwards.
- Cost: nothing in a sketch that never adds one (the delivery code is not
  touched). The first listener of an event adds its table: about 380 bytes of
  flash and 100 of RAM on X035 (another event's table, with `removeListener()`,
  about 400 and 90 more). Copy an event's `data` / `rawData` and
string pointers into your own buffer to use them later.

`CH32RV_USB_HOST_ANY_ADDRESS` and `CH32RV_USB_HOST_ANY_PORT` pick the first
matching device / port. A USB address can change across a reconnect. With
several devices, choose by the address the connect callback gives, and drop
the state on disconnect. A CDC port is a number from 0 within one device.

### Suspend and resume

| API | Meaning |
|---|---|
| `suspend()` | The root port suspends (no SOF; U3 on SuperSpeed), and with it the device there and everything behind a hub on it. Every device that offers remote wakeup in its configuration has it enabled first (`SET_FEATURE(DEVICE_REMOTE_WAKEUP)`) |
| `resume()` | The port drives the resume (K for 20 ms on USB 2.0) and transfers start again after the device's 10 ms recovery |
| `suspended()` | `suspend()` is in effect |
| `onRemoteWakeup()` | A device woke the bus: the port has already resumed |

Transfers asked for while suspended wait until the port resumes (a control
transfer meets its timeout). `suspend()` fails with `NotConnected` without a
device, `Unsupported` where the controller's driver cannot suspend, and
`Timeout` when the link does not go to sleep: the H416 / H417 SuperSpeed port
never enters U3, so a device there cannot be suspended.

## Descriptors and control transfers

| API | For |
|---|---|
| `printDeviceInfo(address)` / `printAllDeviceInfo()` | Identity, configuration, interfaces and endpoints to a `Print` (`Serial` by default) |
| `getInterfaces()` / `getEndpoints()` | Interfaces / endpoints from the descriptors |
| `getStringDescriptor(address, index, out, capacity)` | A string; non-ASCII becomes `?` |
| `vendorControlTransfer(requestType, request, value, index, ...)` | An EP0 transfer with its request type and recipient |
| `vendorControlIn()` / `vendorControlOut()` | The short forms for vendor device requests |
| `getHubInfo()` / `getHubPortStatus()` / `setHubPortPower()` | A hub's information, port status / change, port power |

For your own interface request, put the descriptor's interface number in
`wIndex` and give the right recipient and direction. The USB address, the
interface number, the endpoint address and the CDC port number are different
values; an endpoint address such as `0x81` includes the direction. Read the
actual descriptors rather than reusing fixed values from a PC application or
another implementation.

The hub power API is a hub's port power request, not a switch of the board's
own VBUS, and a hub may not implement per-port power.

## Class APIs

### HID

| API | For |
|---|---|
| `onKeyboard()` / `setKeyboardLayout()` / `setKeyboardLeds()` | Keys, the character layout, the Lock LEDs (`getKeyboardNumLock()` and the like read them back). `hidReady()` says a HID device is mounted. The keys' place in the report is learned from the report descriptor: a key array (the boot layout and most 6-key keyboards) or an NKRO bitmap; a report of ErrorRollOver keeps the last state |
| `onKeyboardState()` / `addKeyboardStateListener()` | The whole keyboard after each report that changed it, boot and NKRO alike as one 256-key map (`CH32RVUsbHostKeyboardState`: `bitmap`, `changedBitmap`, `isDown()` / `wasPressed()` / `wasReleased()`; the modifiers are keys E0 .. E7) |
| `keyboardUsesBitmapReport()` | Whether the keyboard reports an NKRO bitmap |
| `onMouse()` / `onGamepad()` | Input decoded from the descriptor. A gamepad's event carries the report's input fields with their values in `fields` / `fieldCount` (`CH32RVUsbHostHIDFieldValue`: `usagePage`, `usage`, `value`, `logicalMin` / `logicalMax`, `bitOffset` / `bitSize`, `flags`, as EspUsbHost's) |
| `onConsumerControl()` / `onSystemControl()` | Media and system usages |
| `onHIDInput()` / `onHIDVendorInput()` / `onHIDReportDescriptor()` | Raw input, vendor input, the report descriptor |
| `sendHIDReport()` / `getHIDReport()` | Report transfers naming the interface, type and report ID |
| `sendHIDVendorOutput()` / `sendHIDVendorFeature()` | Sending vendor reports |
| `sendSetProtocol()` | Switching between boot and report protocol |

A keyboard event's `ascii=0` also means a key that has no ASCII character;
the raw usage and pressed / released handle keys other than characters. A
gamepad is read by the usages in `fields` (Generic Desktop 0x30 .. 0x35 the
axes, 0x39 the hat, the Button page the buttons) whatever its report's layout
(example [HostGamepad](examples/HostGamepad/README.md)). The fields kept are
`CH32RV_USB_HOST_HID_FIELDS` (48, 24 bytes each) for all gamepads together; a
descriptor with more keeps its first ones. The table is linked only into a
sketch that calls `onGamepad()` or `addGamepadListener()`.

### USB serial

`CH32RVUsbHostCdcSerial port(usb)` is an Arduino `Stream`: `begin(baud)`,
`available()`, `read()`, `peek()`, `write()`, `flush()`, with `setBaudRate()` /
`setConfig()` / `setDtr()` / `setRts()` / `setControlLines(dtr, rts)` (both in one request) for the settings. A `begin()` before a
device is there keeps the settings and applies them when one appears. Choose
among several ports with `setAddress()` / `setPort()`.

The callback form is `onSerialData()` / `sendSerial()`; the state is
`serialReady()` / `serialPortCount()` / `getSerialPortInfo()`. The baud setting
is the peer UART's line coding, not the speed of the FS bus. For large
transfers, check what `write()` returns and move the resend position on.

When the receive ring is full, this implementation takes no more packets (the
device is held off with NAK). Do not apply EspUsbHost's "the old data is
dropped" description. Whether anything is lost in the end also depends on the
peer device, its UART and how often the sketch reads.

### MIDI

`onMidiMessage()` receives the cable, status and data1 / data2.
`midiSendNoteOn/Off()`, `midiSendControlChange()` and the program / pressure /
pitch bend / SysEx helpers send. Channels count from 0. The arguments are in
the [public header](src/CH32RVUsbHost.h) and the
[MIDI example](examples/MIDI/README.md).

### MSC

Go `mscWaitReady()` -> `mscInquiry()` / `mscCapacity()` -> `mscReadBlocks()` /
`mscWriteBlocks()`. The bytes needed are block count × block size; a medium
does not always have 512-byte sectors, so read the capacity.
`mscRequestSense()` gives the SCSI state and `mscSelectLun()` picks the LUN.
A reader with no medium in it is mounted without a capacity after a few
TEST UNIT READY tries; `mscWaitReady()` waits longer. `mscEject()` sends
START STOP UNIT with LoEj (a firmware-update drive takes it as the end of the
image). `mscSynchronizeCache()` sends SYNCHRONIZE CACHE(10). EspUsbHost's
64-bit forms `mscCapacity64()` / `mscReadBlocks64()` / `mscWriteBlocks64()`
take media of 2^32 blocks and more (READ CAPACITY(16), READ / WRITE(16) only
past block 2^32 - 1; below it the (10) commands every drive has), and
`mscLastSense()` returns the sense the last request took without asking
the drive again.

For files, use `CH32RVUsbHostMscFS` (`#include <CH32RVUsbHostMscFS.h>`, the
FS library's `FatFS`), shaped as EspUsbHost's `EspUsbHostMscFS`:

```cpp
#include <CH32RVUsbHost.h>
#include <CH32RVUsbHostMscFS.h>

CH32RVUsbHost usb;
CH32RVUsbHostMscFS stick;

void loop() {
  if (usb.mscReady() && !stick.mounted()) {
    stick.begin(usb);                       // "/usb", the first mass storage device, LUN 0
  }
  if (stick.mounted()) {
    File f = stick.open("/log.txt", FILE_APPEND);
    f.println(millis());
    f.close();
  }
  delay(1000);
}
```

- FAT12/16/32 on media with 512-byte blocks (exFAT where the FS library has
  it built in).
- `begin(host, basePath, address, lun, maxFiles, timeoutMs, skipSyncCache)`
  takes `basePath` and `maxFiles` and does not use them: paths are the
  volume's own (`"/log.txt"`), and the open files are the FS library's
  `FS_MAX_OPEN_FILES`.
- `sync()` and `end()` send SYNCHRONIZE CACHE (not with `skipSyncCache`); a
  drive without a cache refusing it is not a failure.
- A medium with no volume can get one with `stick.format(stick.device())`
  (where format is built in).
- `CH32RVUsbHostMscFS.h` is header only: a sketch that does not include it
  carries neither it nor the FS library.
- Once the stick is pulled, every call is false until `end()` and `begin()`
  again.

### Vendor bulk and CCID

`vendorOpen()` opens a class `0xff` interface; `vendorWrite()`, `vendorRead()`
/ `onVendorData()` talk through it (`vendorReady()` says it is open,
`vendorAvailable()` what is waiting, `vendorClose()` closes it). `getVendorInterface()` shows the actual
endpoints. The bulk byte stream has no application message boundaries.

A `vendorWrite()` that ends with `Timeout` may have sent the beginning of its data: the device keeps that part, and the
next `vendorWrite()` follows it. After `Stalled` the endpoint is halted: every write is refused until the halt is
cleared with `vendorControlTransfer(0x02, 1, 0, usb.vendorOutEndpoint())` (CLEAR_FEATURE, ENDPOINT_HALT). A device that
halts its IN endpoint sends nothing more until the same request with `usb.vendorInEndpoint()`.

CCID has `ccidOpen()`, `ccidPowerOn()`, `ccidApdu()`, `ccidEscape()` and card
state notifications. `ccidApdu()`'s response is the payload without SW1/SW2,
and the status word is a separate output, but the receive buffer's capacity
must hold those two status bytes too. A successful transfer and a successful
command (`SW=9000`) are different things. EspUsbHost's `ccidSlotCount()`,
`ccidMessage()` (any PC_to_RDR message the other calls do not wrap -
SetParameters, GetParameters, IccClock ... - with the RDR_to_PC header and
data back) and `ccidAbort()` (the class request ABORT, then PC_to_RDR_Abort
with the same bSeq) are there too; `ccidGetCardInfo()` /
`ccidIdentifyCard()` (the card's standard decoded from its ATR) are not provided.

### USB audio (UAC1 / UAC2)

```cpp
usb.onAudioData([](const CH32RVUsbHostAudioData &d) { /* d.data, d.length: received PCM */ });
usb.audioInputStart(1, 16, 48000);       // a microphone: 1 channel, 16 bits, 48 kHz
usb.audioOutputStart(2, 16, 48000);      // a speaker
usb.audioSend(pcm, sizeof pcm);          // queue PCM to play (whole frames)
```

`getAudioStreams()` returns the Audio Streaming alternate settings with a PCM
(Type I) format and an isochronous endpoint: UAC1's rates from the format
descriptor, UAC2's from GET RANGE of the Clock Source its terminal names.
`audioInputStart()` / `audioOutputStart()` select the alternate setting, set
the rate (UAC1 on the endpoint, UAC2 on the clock, SET_CUR; not asked of a
stream with one rate) and keep the isochronous endpoint busy, one packet per
service interval. Received PCM waits in a ring
(`CH32RV_USB_HOST_AUDIO_RING_SIZE`, 2048 bytes by default) for
`onAudioData()` (from `deliverEvents()`). The output sends what `audioSend()`
queued (the room left: `audioOutputAvailableForWrite()`), as much as the rate gives each interval (a fraction carried over),
and silence when it runs dry, counted by `audioOutputUnderruns()`. One input
and one output at a time. An output alternate with an explicit feedback
endpoint (an asynchronous device) has it read while the output runs, and the
output follows the rate the device asks for (`audioOutputFeedbackRate()`; a
value more than 1/8 off the nominal one is dropped), see `audioOutputRate()`.
Mute and volume go to a Feature Unit: `audioSetMute()` / `audioGetMute()` /
`audioSetVolume()` / `audioGetVolume()` / `audioGetVolumeRange()` (1/256 dB),
`unitId` 0 being the first unit with the control; `getAudioFeatureUnits()`
lists the units.

### USB video (UVC)

```cpp
usb.onVideoFrame([](const CH32RVUsbHostVideoFrame &f) { /* f.data, f.length, f.complete */ });
usb.videoStart(CH32RV_USB_HOST_VIDEO_FORMAT_YUY2, 160, 120, 15);   // format, width, height, fps (0: any)
```

`getVideoStreams()` returns the format / frame pairs of the VideoStreaming
interface (uncompressed by GUID - YUY2, NV12 - and MJPEG). `videoStart()`
follows UVC: SET_CUR / GET_CUR on Probe to learn what the camera will send,
SET_CUR on Commit, then the narrowest alternate setting that carries the
committed payload, and the endpoint kept busy (one isochronous packet, or a
bulk transfer of the committed payload). Frames are assembled from the
payload headers' frame ID, end-of-frame and error bits into two heap buffers
of the committed frame size: one fills while the other waits for
`onVideoFrame()` (from `deliverEvents()`); a frame that finds both busy is
dropped and counted in `videoStats()`' `framesDropped`.

### USB network (CDC-NCM / CDC-ECM)

```cpp
usb.onNetworkFrame([](const CH32RVUsbHostNetworkFrame &f) { /* f.data, f.length: an Ethernet frame */ });
if (usb.networkOpen()) {                  // the first network device
    uint8_t frame[60] = { /* destination MAC, source MAC, EtherType, payload */ };
    usb.networkWriteFrame(frame, sizeof frame);
}
```

`networkOpen()` finds the communication interface (class 0x02, subclass 0x0D
NCM or 0x06 ECM) and its data interface's alternate setting 1 in the
configuration. For NCM it reads the block sizes (`GET_NTB_PARAMETERS`) and asks
a device whose receive blocks exceed `CH32RV_USB_HOST_NETWORK_NTB_IN_MAX`
(3200 by default) for smaller ones (`SET_NTB_INPUT_SIZE`). It sets the packet
filter (directed, broadcast, all multicast) and `SET_INTERFACE` to alternate
1, which starts the data. The device's MAC is `getNetworkInterface()`'s
`macAddress` (from its string), the link `networkLinkUp()` (its
NETWORK_CONNECTION notification).

Received frames wait in a ring (`CH32RV_USB_HOST_NETWORK_RX_RING_SIZE`, 4096
bytes by default) for `onNetworkFrame()` (from `deliverEvents()`) or, with no
callback, `networkReadFrame()`. While the ring lacks room for a block,
receiving stops and the device waits. Sending is one frame at a time,
synchronous; a block that ends on a packet boundary gets one byte more (NCM)
or a zero-length packet after it (ECM). The buffers (the receive block, the
send block, the ring, one frame) come from the heap at `networkOpen()` (about
9 KB by default). `networkStats()` has the counts.

For the IP stack on top, call `networkAttachNetif()` as on EspUsbHost
(`#include <NetworkUsbHost.h>`, the Network library): a DHCP client by
default, and `NetworkClient` / `NetworkUDP` / DNS then go over the USB device.
The interface is `networkInterface()` (a `NetworkInterface`: `hasIP()`,
`localIP()`, `printTo()`), the address `networkLocalIP()`. Meanwhile the
frames are the interface's: no `onNetworkFrame()` / `networkReadFrame()`. The
example is the Network library's
[UsbHostNetwork](../Network/examples/UsbHostNetwork/README.md).

### Types in the functions

The types the functions take and return are public; most are EspUsbHost's with `CH32RVUsbHost` in the name.

| Type | Where |
|---|---|
| `CH32RVUsbHostInterfaceInfo`, `CH32RVUsbHostEndpointInfo` | `getInterfaces()`, `getEndpoints()`, `ch32rvUsbHostPrint()` |
| `CH32RVUsbHostHubInfo` | `getHubInfo()` |
| `CH32RVUsbHostHIDReportData` | The base of the HID events: the sender's VID / PID and the report as received |
| `CH32RVUsbHostMouseEvent`, `CH32RVUsbHostConsumerControlEvent`, `CH32RVUsbHostSystemControlEvent`, `CH32RVUsbHostGamepadEvent`, `CH32RVUsbHostHIDVendorInput` | `onMouse()`, `onConsumerControl()`, `onSystemControl()`, `onGamepad()`, `onHIDVendorInput()` |
| `CH32RVUsbHostHIDInput`, `CH32RVUsbHostHIDReportDescriptor` | `onHIDInput()` (every report, raw), `onHIDReportDescriptor()` |
| `CH32RVUsbHostKeyboardLayout` | `setKeyboardLayout()` |
| `CH32RVUsbHostSerialConfig`, `CH32RVUsbHostSerialData`, `CH32RVUsbHostSerialPortInfo` | `setSerialConfig()` / the port's `setConfig()`, `onSerialData()`, `getSerialPortInfo()` |
| `CH32RVUsbHostMidiMessage`, `CH32RVUsbHostMidiPortInfo` | `onMidiMessage()`, `getMidiPortInfo()` |
| `CH32RVUsbHostMscInquiry`, `CH32RVUsbHostMscSense`, `CH32RVUsbHostMscBlockDeviceInfo` | `mscInquiry()`, `mscRequestSense()` / `mscLastSense()`, `mscGetBlockDeviceInfo()` |
| `CH32RVUsbHostMscBlockDevice` | One LUN as an `fs::BlockDevice` (`<CH32RVUsbHostMscFS.h>`); `CH32RVUsbHostMscFS::device()` |
| `CH32RVUsbHostVendorInterface`, `CH32RVUsbHostVendorData` | `getVendorInterface()`, `onVendorData()` |
| `CH32RVUsbHostCcidInterface`, `CH32RVUsbHostCcidStatus`, `CH32RVUsbHostCcidSlotEvent`, `CH32RVUsbHostCcidResponse` | `ccidGetInterface()`, `ccidGetStatus()`, `onCcidCardInserted()` / `onCcidCardRemoved()`, `ccidMessage()` (its data stays valid until the next CCID call) |
| `CH32RVUsbHostAudioStreamInfo`, `CH32RVUsbHostAudioFeatureUnitInfo`, `CH32RVUsbHostAudioVolumeRange` | `getAudioStreams()` and `audioOutputStart()` / `audioInputStart()`, `getAudioFeatureUnits()`, `audioGetVolumeRange()` (1/256 dB) |
| `CH32RVUsbHostVideoStreamInfo`, `CH32RVUsbHostVideoProbeControl`, `CH32RVUsbHostVideoStats` | `getVideoStreams()` and `videoStart()`, `videoCommitted()`, `videoStats()` |
| `CH32RVUsbHostNetworkInterfaceInfo`, `CH32RVUsbHostNetworkConfig`, `CH32RVUsbHostNetworkStats` | `getNetworkInterfaces()` / `getNetworkInterface()`, `networkAttachNetif()`, `networkStats()` |

## Sizes and errors

The counts are fixed: 5 devices (a hub and what is behind it), 2 hubs, 4 HID
interfaces, 2 USB serial ports, 1 MSC, 1 MIDI. A configuration descriptor of
any length (up to the 65535 bytes USB allows) is read a window at a time - 256
bytes, 1024 on H416 / H417 where SuperSpeed's EP0 packet is 512 - fetched
again from the start with the bytes before the window dropped: no RAM grows
with the device. A class driver sees a window from its interface on, so one
function's descriptors (interface, class and endpoint descriptors together)
are read up to about 190 bytes (510 on H416 / H417); longer configurations
cost a few more control transfers at enumeration.

The receive buffers have default sizes and take the sketch's own arrays
instead (there are no build-time settings).

| Default | Buffer | Replace with |
|---|---|---|
| 128 | the USB serial (Stream) receive ring | `setRxBufferSize()` / `CH32RVUsbHostCdcSerial::setBuffer()` |
| 256 | the vendor receive ring | `setVendorBuffer()` (before `vendorOpen()`) |
| 272 | the CCID receive ring and response | `setCcidBuffers()` (before `ccidOpen()`) |

Each HID interface remembers 8 report IDs. The manufacturer, product and
serial strings are kept whole (up to the 126 characters a descriptor carries;
`CH32RV_USB_HOST_STRING_MAX` 127 with the terminator) in one pool shared by
the devices - 512 bytes, 1024 on the series with a high-speed host: one
device's three longest possible strings and the others' usual short ones.
Only a pool already full cuts a string.

| Error | Meaning |
|---|---|
| `Unsupported` | No host in this implementation, or none in the silicon |
| `Busy` | The device side has the controller |
| `NotStarted` / `NotConnected` | Not started / no such device |
| `NotSupported` | The function is not there, or the interface is not open |
| `Timeout` / `Stalled` / `TransferFailed` | Out of time / refused by the device / the transfer failed |
| `InvalidArgument` / `InvalidResponse` | A bad argument / a bad response |
| `NoMemory` | A buffer or table is full |

## Examples

The wiring, steps, output and limits are in each README, from the
[example index](examples/README.md).

| Example | What it checks |
|---|---|
| [DeviceInfo](examples/DeviceInfo/README.md) | Enumeration, interfaces / endpoints, plugging and unplugging |
| [Keyboard](examples/Keyboard/README.md) / [Mouse](examples/Mouse/README.md) | HID input and the LEDs |
| [USBSerial](examples/USBSerial/README.md) | Relaying between the UART and USB serial |
| [MIDI](examples/MIDI/README.md) | MIDI input and a periodic note |
| [MSCBlockDump](examples/MSCBlockDump/README.md) | The medium's capacity and reading LBA 0 |
| [VendorBulk](examples/VendorBulk/README.md) | Sending and receiving a known bulk protocol |
| [CcidReader](examples/CcidReader/README.md) | The ATR and an APDU's status word |

## Inside

- The host stack is this library's own (`CH32RVUsbHost.cpp`; no TinyUSB). The
  interrupt only records completed transfers and port changes; the control
  transfer stages, enumeration (the root port and hubs) and the class work run
  in normal context. The host controller driver (`CH32RVUsbHcdUsbfs.cpp`, the
  table in `internal/CH32RVUsbHcd.h`) holds a transfer per open endpoint and runs them in
  turn through the single transaction engine. NAKs are retried at the next
  frame (interrupt endpoints at their bInterval), STALL, no response and toggle
  errors are told apart, and a control transfer gives up after 5 s (the USB
  spec's limit).
- Only the files of the functions a sketch uses are linked (the hub always is).
- The device (CH32RVUsbDevice) uses the same controller, so only one of them
  runs at a time (the other is `Busy`).
