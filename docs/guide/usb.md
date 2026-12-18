# Using USB (device, host, PD)

[日本語](usb.ja.md)

USB on this core is made of the following three libraries. Both device and host use this core's own stack; TinyUSB is not
used ([ADR-0012](../adr/0012-usb-stack.md)).

| Library | Role | From a sketch |
|---|---|---|
| [CH32RVUsbDevice](../../libraries/CH32RVUsbDevice/README.md) | Use the chip's USB as a device (CDC, HID, MIDI, vendor, MSC, CCID, network, audio, video, DFU runtime, DFU download, UF2 drive) | `#include <CH32RVUsbDevice.h>` |
| [CH32RVUsbPd](../../libraries/CH32RVUsbPd/README.md) | Ask a USB-C PD charger for a voltage (sink), supply a voltage over PD (source) | `#include <CH32RVUsbPd.h>` |
| [CH32RVUsbHost](../../libraries/CH32RVUsbHost/README.md) | Use the chip's USB as a host (HID, CDC serial, MIDI, MSC, vendor, CCID) | `#include <CH32RVUsbHost.h>` |

The host is [CH32RVUsbHost](../../libraries/CH32RVUsbHost/README.md) (`#include <CH32RVUsbHost.h>`) (see [Host](#host-ch32rvusbhost)).
How the API was aligned with ESP32's EspUsbDevice v3 is in
[Aligning the API with EspUsbDevice v3](../dev/usb-espusbdevice-v3.md).

## Start from the examples

Each example folder has Japanese and English READMEs covering the equipment needed, wiring, operation, expected logs,
settings and constraints. Check the common wiring and build steps first, then move on to the individual examples.

| Goal | First example | All examples and connection steps |
|---|---|---|
| Make the board a USB device of a PC | [SerialUSBEcho](../../libraries/CH32RVUsbDevice/examples/SerialUSBEcho/README.md) | [Device common guide and example list](../../libraries/CH32RVUsbDevice/examples/README.md) |
| Connect USB peripherals to the board | [DeviceInfo](../../libraries/CH32RVUsbHost/examples/DeviceInfo/README.md) | [Host common guide and example list](../../libraries/CH32RVUsbHost/examples/README.md) |
| Work with PD chargers / supplies | [ListProfiles](../../libraries/CH32RVUsbPd/examples/ListProfiles/README.md) | [PD common guide and example list](../../libraries/CH32RVUsbPd/examples/README.md) |

`Serial` is the hardware UART, `SerialUSB` / the device's `UsbSerial` is USB CDC, and the host's `CH32RVUsbHostCdcSerial`
is the handle to a connected USB serial device. Keep the pins you watch logs on separate from the USB data pins you test.
The hardware reference is the WeAct X035F8U6 for the device and the X035C8T6 for the host; even within X035, whether a host
is present differs.

## Support

### Controllers and drivers (device side)

The series with a USB controller, the kind of IP each has, and the driver status.
- The controllers per series were checked in device-data's features.csv.
- The IP kinds were sorted by comparing the struct layouts in EVT.
- "Hardware" means connected and checked with this core's driver.

| IP | Series | Driver | Status |
|---|---|---|---|
| USBFS (X035 type) | X035 / X033 | `CH32RVUsbDcdUsbfsX03x.cpp` | Hardware (X035) |
| USBFS (USBOTG_FS type) | H417 / H416 / H415 | `CH32RVUsbDcdUsbfsOtg.cpp` | Hardware (H417) |
| 〃 | V203 / V208 (PB6 / PB7) | 〃 | Hardware (V203RBT6; with an RP2040 peer, the 9 usb-peer device-side and host-side tests pass) |
| 〃 | V303 / V305 / V307 / V317, V205, L103 / M103, M030 | 〃 | Build only |
| USB (old IP) | V103 | `CH32RVUsbDcdUsbV103.cpp` | Build only |
| USBD (fsdev type, shared with CAN) | V203 / V208 | `CH32RVUsbDcdUsbd.cpp` (specify `Usbd`) | Build only |
| USBHS 1st generation | V305 / V307 / V317 | `CH32RVUsbDcdUsbhs1.cpp` (`HighSpeed`, needs HSE) | Build only |
| USBHS 2nd generation | H417 / H416 / H415, V205, X305 / X315, V407 / V467 (two units; the second is `HighSpeed2`) | `CH32RVUsbDcdUsbhs2.cpp` | Hardware (V407's USBHS1, HS; with an ESP32-P4 peer, the 6 usb-peer device-side tests pass; HS needs HSE) |
| USBSS | H417 / H416 | `CH32RVUsbDcdUsbss.cpp` | Hardware (H417, enumerates at 5000M) |
| 〃 | X315 (device only) | 〃 (`SuperSpeed`) | Build only |

`Auto` chooses the series' default controller. It is not necessarily the fastest controller. Choose after checking the
pins, the clock and sharing with other functions. The selection rules are implemented in
[CH32RVUsbDevicePort.h](../../libraries/CH32RVUsbDevice/src/internal/CH32RVUsbDevicePort.h).

V003 / V002 / V004 / V005 / V006 / V007 / M007 have no USB controller.

How 48 MHz is made differs by series (the top of `CH32RVUsbDcdUsbfsOtg.cpp`).
- **V20x / V30x:** the system clock PLL (96 MHz) divided by 2 with USBPRE.
- **L103 / M103:** the same method as V20x / V30x. It can be made only when CPU Clock is 48 / 72 / 96 MHz (96 MHz is the
  default; at 8 MHz `begin()` fails; the PLL items are not checked on hardware).
- **V205:** uses the USBHS PLL, referenced to HSI if there is no HSE.
- **M030:** starts and uses a fixed-ratio PLL.
- **H41x:** the USBHS PLL divided by 10.

| Series | Device | PD | Checked |
|---|---|---|---|
| CH32X035 | Works (USBFS) | Sink and source | Checked on X035 hardware (the WeAct CH32X035F8U6 board) (PD source is build only) |
| CH32X033 | Works (USBFS) | None (no CC pins) | Same die as X035 |
| CH32H417 / H416 / H415 | USBFS (PA11 / PA12), USBHS, and USBSS (SuperSpeed) on H417 / H416 | Sink and source (PB3 / PB4) | FS: CDC send and receive checked on H417. SS: enumeration at 5000M, CDC, EP0 replies up to 512 bytes, and DFU over SS checked. USBHS and PD are build only |
| CH32L103 / M103, V205, X305 / X315 | As in the controller table above | Sink and source | Build only. On L103 / M103 the device's `begin()` fails with CPU Clock at 8 MHz |
| CH32M030 | USBFS | Sink and source (USBPD0, PA0 / PA1) | Build only |
| Other series | As in the controller table above | None | Build only |

Descriptors and classes can be built for any of Full / High / SuperSpeed.

H417 / H416 use USBSS (`CH32RVUsbDcdUsbss.cpp`) and connect only to SuperSpeed hosts.
- **There is no path that switches to USB 2.0.** The USB 2.0 lines (USBHS, PB8 / PB9) are shared with SWCLK / SWDIO, and
  the debug function cannot be stopped (measured in TinyUSB PR #3779). So USB 2.0 cannot be used with a WCH-Link
  connected.
- USBHS is a separate driver from USBSS. See the list above for its implementation and check status.
- **USBFS (PA11 / PA12) is `CH32RVUsbDcdUsbfsOtg.cpp`.** The same register layout as V20x / V30x USBFS. Choose it with
  `config.controller = CH32RVUsbController::FullSpeed`. 48 MHz is the USBHS PLL (from HSE) ÷10.
- **Writing can be done over DFU (no probe needed).** H41x runs programs from RAM, so a running sketch can rewrite its own
  flash. DFU_DETACH makes it come back as DFU mode (only the DFU interface), the DNLOAD of
  `dfu-util -d 1209:0001 -D <sketch>.bin` is written from the start of flash, and it resets at the end. This is the same on
  FS and SS.
- **The factory bootloader (ROM ISP) cannot be entered from software.**
  - It is entered when DP (PA12) is high and DM (PA11) is low at power-up (§5 of the evaluation board manual).
  - If bits 6 / 7 of the USER option byte (USBFSDLEN / USARTDLEN) are 0, the ISP does not open.
  - Setting BOOT_MODE and resetting passes through the BOOT area, but from there the sketch simply starts from 0x08000000
    (the startup code is made to work on this path too).
  - `enterBootloader()` is an ordinary reset.
- **The USB 2.0 lines (USBHS) and SWD are the same pins (PB8 / PB9).**
  - On the evaluation board, they are wired directly to the D+ / D− of the USB3.0-A connector and to the debug header (P3).
  - There is no setting that moves the debug pins to other pins.
  - SW_CFG = 100b in AFIO_PCFR1 stops SDI, but that only makes SWD unusable.
  - With the USB3.0-A plugged into a PC, the host looks at D+ / D− and disturbs SWD, so the probe cannot write. So write
    over DFU, and think of the probe as a recovery tool with USB unplugged (with NRST wired,
    `ch32rv --connect-under-reset` can be used).
- **The USBSS PLL is referenced to HSE.** It assumes a 25 MHz crystal, and `begin()` fails if HSE does not start.
- **SuperSpeed speed (CH32H417, directly on a Linux xHCI):** reissuing a 32 KB `transfer()` on every completion gave bulk IN
  246 MB/s and OUT 233 MB/s, with all data matching. The bulk endpoints are described with bMaxBurst 3 (4 packets). With 0
  it was IN 205 MB/s and OUT 138 MB/s. Measured the same way, FS gives IN 1.0 MB/s and OUT 0.7 MB/s. The vendor class's
  `write()` puts one byte at a time into the FIFO, so it does not reach these. `writeDirect()` (two 16 KB buffers
  alternated from the completion notification) gave IN 194–206 MB/s, and giving `onRxData()` a 32 KB receive buffer
  (`configure()`) gave OUT 52 MB/s (limited by the receiving side's `memcpy`).
- **A SuperSpeed transfer can be long.** `transfer()` takes up to `maxTransfer()` bytes: 65535 on the other USB blocks, and on
  USBSS a whole transfer whose 16-packet chains follow each other from the interrupt, so a borrowed `writeDirect()` goes
  out as one. With transfers of 192 KB or more, bulk IN reached 406–415 MB/s on a CH32H417 (16 KB: 156–176 MB/s, 64 KB:
  mostly 361–384 MB/s).
- **Isochronous endpoints can send several bursts per interval (companion Mult 1–2).** In a class's descriptor function,
  calling `w.superSpeedBurst(maxBurst, mult, bytesPerInterval)` before the endpoint descriptor makes that endpoint's
  companion declare bMaxBurst, Mult and wBytesPerInterval (it does nothing except on SS). One `transfer()` is one interval,
  up to (maxBurst + 1) × (mult + 1) = 48 packets (48 KB). USBSS has no Mult setting; the driver moves one interval as one
  chain and sets LPF on the last packet (EVT's SS camera also uses bMaxBurst 15, Mult 2). Put the buffer on a 4-byte
  boundary (misaligned, it goes one packet at a time and the intervals do not line up). The test is usb-ss-iso (build
  only).
- **SuperSpeed bulk IN rarely corrupts data when a packet is retransmitted because of a link error (a hardware defect,
  CH32H417).** No error or warning is raised. The controller rereads the packet the host asked to be resent from 384 bytes
  (sometimes 416 bytes) further on. With the default prefetch during bursts (DMA_MODE=0 in USB_CONTROL), the rest of the
  same chain (up to 16 packets) also arrives shifted. Measured frequency (sending 32 KB blocks continuously and checking
  every word): once in about 450,000 blocks (14 GB) with transmit de-emphasis 6 dB (the default), and 24 times in about
  470,000 blocks with 3.5 dB. Stopping the prefetch (DMA_MODE=1) limits the corruption to the one retransmitted packet,
  but IN drops from 407 MB/s to 350–380 MB/s and the corruption does not go away. Neither the RM nor the errata mention
  it, and the driver can neither detect nor fix it, so the default stays with prefetch. Apps that need correct data should
  check it with a CRC or similar. If the cable or hub path raises link errors, the frequency rises with them.
- **USBSS needs the system clock speed.** While running at HSI 25 MHz, the DMA could not keep up with the link, and 32-byte
  chunks were duplicated from the 96th byte of EP0 IN on. At the default 400 MHz (V3F and HCLK at 100 MHz), up to 512 bytes
  come back correctly.
- **Where the steps come from:** they follow EVT's USBSS demo and the cautions measured in TinyUSB PR #3779. They are
  summarized at the top of the file.

Why `begin()` fails (`lastError()`):

| Value | Meaning |
|---|---|
| `Unsupported` | USB device is not available on this series yet |
| `PortUnavailable` | `config.controller` names a controller this part does not have, or the HSE it needs cannot be used |
| `TooManyInstances` | More of the same class than the per-class limit (4 for CDC and MIDI, 2 for vendor and video, 1 for others) |
| `NotStarted` / `NotReady` | Tried to send an HID report before `begin()`, or while the host has not configured the device |
| `OutOfEndpoints` | Not enough endpoints (7 on X035) |
| `DescriptorTooLarge` | A class's descriptor cannot be built (for example, an HID report descriptor cannot be parsed) |
| `InvalidArgument` | A setting has an invalid value (the format of `deviceInterfaceGuid`) |
| `ReportIdConflict` | Two HID classes on one interface under the same report ID (a `CH32RVUsbDeviceHidCustom` descriptor declaring another class's ID) |

### 4. Two or more of the same class

You can have the same class up to the per-class limit just by declaring it (4 for CDC and MIDI, 2 for vendor and video, 1
for others). No build-time setting is needed. Classes you do not declare are not linked, and only what you declare uses
RAM.

Buffer sizes are set from the packet size (set by the controller and speed). CDC and vendor
(`CH32RVUsbBulkStreamConfig`) and CCID (`CH32RVUsbCcidConfig`) can swap in the sketch's arrays with `configure()`. The
packet limit for audio and video is the value the controller driver reports (`device.maxPacketSize()`). Whether video is
sent as bulk or isochronous is chosen with `configure()` (`CH32RVUsbVideoConfig::transport`).

There are no build-time limits. The number of classes, the number of HID classes, and the sizes of the configuration
descriptor, the combined HID report descriptor, BOS and Microsoft OS 2.0 have no fixed limit, because none of them is built
and kept in RAM; they are generated per EP0 packet when the host reads them (the number of endpoints is set by the
controller). The default identifiers and names are not changed with defines either (change them at run time with
`CH32RVUsbDeviceConfig`, `setName()`, `vendorID()` and so on). The only remaining define is `CH32RV_USB_NO_DEFAULT_DFU`,
which removes the default DFU runtime from the build.

Example: [SerialMulti](../../libraries/CH32RVUsbDevice/examples/SerialMulti/README.md) (two CDCs)

### Controller and speed

`config.controller` chooses the physical controller to use. See the list above for controllers and the series that have
them.

| Value | Meaning |
|---|---|
| `Auto` | The series' default controller. Not automatic detection of the connected cable or connector |
| `FullSpeed` | The USBFS / old USB port |
| `HighSpeed` / `HighSpeed2` | The USBHS port. Whether a second unit exists, and the HSE requirement, depend on the part |
| `SuperSpeed` | The USBSS port. Needs matching wiring and host |
| `Usbd` | V20x's USBD. Its physical pins and shared resources differ from USBFS |

Connect to the connector of the chosen controller. Specifying `HighSpeed` or `SuperSpeed` does not switch another
controller's pins to that speed. The USB clock is set by the series driver, so also check the oscillator and board settings
it needs.

How much can be sent is set by the controller.

| Controller | Series | Packet | Rough guide |
|---|---|---|---|
| USBFS | X035 / X033, V103 | 64 B (isochronous also 64 B per 1 ms) | Audio up to 16-bit 32 kHz mono / 16 kHz stereo. Video as small images over bulk |
| USBFS (1023 B on EP3 IN only) | V20x, V30x | Isochronous IN up to 1023 B per 1 ms on EP3. Other endpoints and OUT are 64 B (endpoints are assigned in declaration order) | — |
| USBD (fsdev) | V20x | 64 B. The 512 B of packet memory is shared with CAN1 | — |
| USBHS | V305 / V307 / V317 | Bulk 512 B, isochronous 1024 B (every 125 µs) | 48 kHz stereo audio, larger video |

## WebUSB and Windows (MS OS 2.0)

When there is a vendor (bulk) interface or a DFU runtime, the device has a BOS descriptor (bcdUSB 2.10) carrying the
following two. The layout, vendor codes and default GUID are the same as EspUsbDevice, so host programs written for either
find the device as they are.

- **Microsoft OS 2.0 descriptor:** Windows binds WinUSB to the vendor and DFU interfaces without a driver install. The
  vendor interface also gets `DeviceInterfaceGUIDs` (the GUID host apps look for). The DFU runtime gets its own GUID
  (`CH32RV_USB_DFU_RUNTIME_GUID`), and ch32rv opens the interface with it and sends DFU_DETACH.
  - `config.deviceInterfaceGuid`: give each product its own GUID (in the form `{8-4-4-4-12}`; otherwise `begin()` gives
    `InvalidArgument`). The default is the same GUID as EspUsbDevice.
  - `config.msOs20Layout`: `AUTO` (the subset form with two or more interfaces, the flat form with one), `FLAT`,
    `SUBSETS`.
  - `config.msOs20CcgpDevice`: treat even a single function as a composite device. `config.msOs20VendorRevision`: with 0 it
    is set automatically from the contents, and Windows rereads when the contents change.
- **WebUSB:** with `config.webusbEnabled = true` and `config.webusbUrl`, Chrome and others can open the device and point to
  that page when it is connected.

How Windows 11 behaves:
- Even when the configuration changes with the same VID:PID and serial (switching between single-function and composite,
  adding a function at the end, swapping the function of an `MI_nn`), Windows keeps the same instance and rebinds drivers
  as the descriptors say. The only instances it does not rebind are those where an install failed once and was burned into
  `ConfigFlags`.
- `DeviceInterfaceGUIDs` is "written if absent, updated if the vendor revision changes, never deleted". A leftover value is
  not enumerated and does no harm. Harm comes only when you change the GUID without changing the revision (leaving
  `msOs20VendorRevision` at 0 makes it change automatically from the contents).

## How the stack runs

USB processing happens after `loop()`, inside `delay()`, and inside each function such as those of `SerialUSB`, only when
the controller has an event (`ch32rv_usb_task()`).

- If you hold `loop()` for a long time (waiting without `delay()`), replies to the host stop for that time. The host sees a
  "stalled device", not a disconnect.
- Class notification callbacks (`onOutputReport`, `onLineState` and so on) are not called inside this processing. They
  arrive when the sketch calls `deliverEvents()` in `loop()` ([How to structure a sketch](sketch-guide.md), example:
  [SerialEvents](../../libraries/CH32RVUsbDevice/examples/SerialEvents/README.md)). Only providers the host waits on for an
  answer (MSC's `onRead()` / `onWrite()`, CCID's `onApdu()` and so on) are called from inside this processing.
- Load while idle (X035, `loop()` iterations per second): 428,000 without USB, 207,000 with USB. Processing on every pass
  would drop it to 78,000, so processing happens only when there is an event.

## Writing

The entries from USB into an update are the CDC 1200 bps touch and DFU_DETACH. Keep the entry and the actual writing
method apart. For X035/X033's factory ISP, H41x's self-rewriting DFU mode and the handling of other series, see below and
the support table above.

| Entry | Sketch side | Host side | Cost |
|---|---|---|---|
| 1200 bps touch | Has a CDC port (`SerialUSB` and so on). Disabled with `setBootTouchEnabled(false)` | Open the port at 1200 baud and close it | Included in CDC |
| DFU_DETACH | Included by default (removed with `config.dfuRuntime = false`) | Send DFU_DETACH | About 0.5 KB of flash (+532 B on top of a CDC configuration), +20 B of RAM |

```sh
# given the app's device, ch32rv picks DFU_DETACH or the touch, enters the bootloader and writes
ch32rv --non-interactive isp flash sketch.ino.elf --entry auto --device /dev/ttyACM0
```

**The DFU runtime is included by default.** Whether it can move into an update, and the actual update method, depend on
the series' implementation. To remove it, use `config.dfuRuntime = false` (the interface goes away). It is a run-time
setting, so the code stays. To remove it from the build too, write `-DCH32RV_USB_NO_DEFAULT_DFU` in the sketch's
`build_opt.h`.

**ch32rv's discovery:** a device whose DFU runtime interface is named "CH32RV" (`CH32RV_USB_DFU_RUNTIME_NAME`) is presented
by ch32rv's discovery as a port to write to (`ch32rv-app://<USB serial>`, shown as "<product name> <USB serial> (<serial
port>)"; the monitor is the same device's CDC). VID:PID cannot tell that it is this core's sketch, so the name is used as
the mark. If you change the name, DFU_DETACH itself still works, but the device no longer appears as this port. While in
the factory bootloader, `ch32rv-isp://<USB location>` appears. In the Arduino IDE you just select this port and press
Upload, and it writes over USB alone (`isp flash --entry auto`). The monitor opens the same device's CDC (if there is no
CDC, it says it cannot open).

**The factory ISP and DFU mode are different.** X035/X033 move from DFU_DETACH to the factory ISP, and the actual writing
uses WCH's ISP protocol. `dfu-util -D` is not used on this route. In configurations that support H41x self-rewriting, the
device re-enumerates in DFU mode after DFU_DETACH, and `dfu-util -D` writes the binary from the start of flash. Also check
the H41x description above for the image, target and route to use.

- Measured (X035): from DETACH or the touch until the bootloader appears takes 0.2–1 second. Both DETACH → `isp flash` →
  new sketch starts, and touch → `isp flash` → starts, went through without debug lines.
- **After writing a sketch that does not use USB, it cannot be entered from USB.** On the WeAct X035 board, plug in USB
  while holding the DOWNLOAD key (PC17 = D+ High), or enter with a debug probe ([Upload routes](upload-routes.md)).
- Windows: the DFU interface gets the WinUSB compatible ID through the MS OS 2.0 descriptor, so dfu-util should be able to
  open it without a driver install (not checked on Windows).
- Linux: the program that sends DETACH needs permission to open the device (VID:PID) (udev rules).
- ch32rv's `--entry` is `auto` (DETACH if there is a DFU runtime, the touch for CDC, and if neither, it prints guidance and
  waits), `dfu-detach`, `touch1200` or `probe`. The Arduino IDE's upload uses `auto`.
- The reply to DETACH often comes back as a STALL (Pipe error) on the host side. ch32rv only warns and waits for the
  bootloader to appear.

There is currently no mechanism that starts USB automatically at startup (so that sketches that do not use USB could still
be written). Starting before `setup()` does not change the time to be recognized (0.3–0.5 seconds), and it would cost even
sketches that do not use USB (about 11 KB of flash, about 2.5 KB of RAM). It is designed so it can be added as a board menu
if needed.

## Firmware update (DFU download, UF2 drive)

A running sketch receives a new image over USB and replaces itself (build only). Unlike the factory ISP ("Writing" above),
the sketch keeps its USB identity while receiving, and with a broken image it changes nothing and keeps running.

| Class | Host side | Endpoints | Example |
|---|---|---|---|
| `CH32RVUsbDeviceDfu` (DFU 1.1, DFU mode) | `dfu-util -a Firmware -D <sketch>.ino.bin`, `ch32rv boot dfu flash` | None (EP0 only) | [FirmwareDFU](../../libraries/CH32RVUsbDevice/examples/FirmwareDFU/README.md) |
| `CH32RVUsbDeviceMscFirmwareDisk` (MSC) | Copy a `.uf2` (or `.bin`) to the drive with a file manager | One bulk pair | [FirmwareMSC](../../libraries/CH32RVUsbDevice/examples/FirmwareMSC/README.md) |
| The [Update](../../libraries/Update/README.md) library (arduino-esp32's `Update`) | Anything (UART, CDC, vendor and so on; the sketch carries it) | — | [SerialUpdate](../../libraries/Update/examples/SerialUpdate/README.md) |

All of them write with the same core parts (`internal/ch32rv_update.h`, the staging in `ch32rv_flash.h` and
`ch32rv_flash_install()`). Nothing is linked into sketches that do not use them.

Cost (X035, difference from a sketch with only `USBDevice.begin()`): `CH32RVUsbDeviceDfu` is flash +3.6 KB, RAM +1.0 KB (of
which the 600 B copy routine runs from RAM and counts in both), plus `transferBytes` (default 1 KB) from the heap on the
first download. `CH32RVUsbDeviceMscFirmwareDisk` is flash +5.1 KB and RAM +1.0 KB plus `storage`, compared with an MSC RAM
disk.

### Where the image goes and how it is swapped in

**It is placed in the flash after the sketch and copied to the start at restart.** Why:

- The series of this core boot at reset from address 0 of code flash (or the factory bootloader in system flash). There is
  no mechanism like ESP32's OTA that switches "the partition to boot next", and this core has no second-stage loader. A
  loader would add a few KB to the start of every sketch and shift the positions for the write routes (ISP, probe, DFU).
- The factory bootloader is in system flash and is not touched by this swap (it cannot break). But its entry is the BOOT0
  pin or BOOT_MODE, and it accepts WCH's ISP protocol, so it cannot be used to have a running sketch "write the image it
  received".
- While receiving, the current sketch is not changed at all. The image is written to the back of flash (staging), checked
  in full, and only then copied as the last step. A broken image, a transfer cut off part way, or a cancellation ends with
  the current sketch as it was.

Staging runs from "the end of the sketch rounded up to the erase unit" to "just before the `CH32RV_FLASH_STORE` area"
(`ch32rv_flash_staging_offset()` / `ch32rv_flash_staging_size()`, `Update.capacity()`). The storage area is not erased by
an update. The image size that can be received is roughly "flash − the current sketch". Keep sketches that receive updates
at half of flash or less (for example, V203's ANY is 32 KB, so a USB sketch hardly fits; choose the part to get 64 KB). The
copy proceeds from the start, and the part of staging it overwrites has already been copied, so images up to the size of
staging fit.

**What is checked** (`internal/ch32rv_update.h`):

1. Written pages read back matching (if they cannot be written, `UPDATE_ERROR_WRITE`).
2. The start of the image is this core's reset entry (a `j` at entry 0 of the vector table, a 16-bit `c.j`, or `csrci` for
   an H41x V5F image), and its target is inside the image (`UPDATE_ERROR_MAGIC_BYTE`). Text, ELF, `.hex` and raw UF2 sent as
   the image are refused here. This is checked once on the first page and again at the end with the actual length.
3. For sequential writing (DFU, `Update.write()`, a `.bin` on the drive): the length is complete, and the CRC-32 of staging
   matches the CRC-32 of the bytes received (`UPDATE_ERROR_VERIFY`).
4. UF2: the blocks' family ID is this series', and every block number is present. A block that comes twice is counted once,
   and one that would overwrite an already written page with different contents is refused.

Not checked: whether the image is for **this part** (the UF2 family ID is per series, and DFU has nothing), or who made it
(signatures). Anyone who can reach the update route can put an image in.

**The copy** (`ch32rv_flash_install()`) runs from RAM (`.highcode`, about 0.5 KB, only in sketches that use it) with
interrupts stopped. It erases, writes and reads back each unit, retries up to 3 times on a mismatch, feeds the independent
watchdog as it goes, and resets at the end. The time depends on the series' erase and write speed: about 1 second for
64 KB. **If power is cut during this, the sketch is left half written.** The factory bootloader (BOOT0 / BOOT_MODE) and the
debug lines are outside code flash, so it can be rewritten from there. A sketch running the window watchdog (WWDG) is not
fed during the copy and resets. Any other restart (power, watchdog, NRST) forgets the received image and boots the current
sketch.

**Add the boot hold when trying it.** A half-written image may stop in a state where the probe cannot connect (pins
reassigned, sleeping), so images run on the bench get `CH32RV_BOOT_HOLD_MS`
([boot hold](upload-routes.md#trying-images-that-may-lock-out-the-debugger-boot-hold); the usb-peer-firmware test adds it
itself).

### DFU download (`CH32RVUsbDeviceDfu`)

The equivalent of EspUsbDeviceDfu's Download mode. It presents a DFU-mode (protocol 2) interface from the start, so it can
download without DETACH. CAN_DNLOAD and WILL_DETACH, not manifestation tolerant. Blocks are written in the data stage, and
the following GETSTATUS returns the result. The GETSTATUS after an empty DNLOAD runs the checks; once dfuMANIFEST has been
returned (about 20 ms later), it leaves the bus, copies, and boots the new image.

- The default DFU runtime (the mark of ch32rv's write port) stays alongside. With two DFU interfaces dfu-util cannot decide
  which to use, so choose by name: `dfu-util -d 1209:0001 -a Firmware -D sketch.ino.bin`. With `config.dfuRuntime = false`,
  `-a` is not needed. `ch32rv boot dfu flash` picks the DFU-mode one itself.
- Failures are returned as DFU states, not STALLs (the same numbers as EspUsbDevice). A first block that is not an image, or
  a page that cannot be written, is errWRITE (3); anything beyond staging is errADDRESS (8); failing the final check is
  errVERIFY (7). All of them leave the current sketch and go to dfuERROR, and CLRSTATUS returns to dfuIDLE. An ABORT or a
  bus reset part way cancels.
- `configure()`: `transferBytes` (wTransferSize, default 1024, 64–4096), `transferBuffer` (if absent, taken from the heap on
  the first download), `downloadPollMs`, `manifestPollMs`. `onProgress()`, `onError()`, `onComplete()` (false refuses),
  `restartWhenComplete(false)` (leaves the restart to the sketch; `Update.restart()` or `CH32RV.restart()` swaps it in).
- The DFU mode after DFU_DETACH on H41x (the H41x section above) is a different route that writes directly to the start of
  flash (no staging and no checks).

### UF2 drive (`CH32RVUsbDeviceMscFirmwareDisk`)

The same form as EspUsbDeviceMscFirmwareDisk. It shows a small FAT12 volume whose data area's second half is the staging
flash itself. `storage` (RAM) holds only the boot sector, the FAT, the root directory, and room for files the host puts
there (`System Volume Information`, `.fseventsd` and so on). 8 KB is the guideline and 4 KB the minimum. The drive is twice
the size of staging (a UF2 file is twice the image), but the FAT is also in `storage`, so on series with large staging and
a small `storage` it shrinks to what the FAT can describe (H417's 920 KB of staging gives 679 KB with 4 KB: UF2 up to a
339 KB image, `.bin` up to 679 KB; with 8 KB it doubles to 1840 KB).

- `.uf2`: accepted in any order. Block addresses start at `0x08000000` (or at 0), and only images from the start of flash
  are accepted. Blocks with a different family ID are refused at the first one. When all blocks are present it checks and
  restarts about 0.5 seconds later (after answering the host's last command).
- `.bin`: accepted if it starts with the reset entry, and it must be written in order (writing backwards or skipping fails
  the whole update). It ends when the directory entry's length is reached or when the drive is ejected.
- Anything else (files copied by mistake, host metadata) is ignored.
- Failures are reported to `onError()` with `CH32RV_UPDATE_*` (a UF2 family mismatch is `CH32RV_UPDATE_UF2_FAMILY` = 30,
  blocks whose placement does not form an image from the start are 31, and a `.bin` out of order is 32), and are also kept
  in `lastError()`.

```sh
# make a UF2 (microsoft/uf2's uf2conv.py); the family is from the table below or the sketch's uf2FamilyId()
python3 uf2conv.py -c -b 0x08000000 -f 0x699B62EC sketch.ino.bin -o sketch.uf2
```

### UF2 family IDs

[microsoft/uf2's list](https://github.com/microsoft/uf2/blob/master/utils/uf2families.json) has only two WCH entries.
Series in the list use those IDs, and this core chose IDs for the others (checked not to overlap any ID in the list;
`CH32RV_UF2_FAMILY_ID` in `ch32rv_flash.h`).

| Series | Family ID | Source |
|---|---|---|
| V203 / V208 / V205 / V303 / V305 / V307 / V317 | `0x699B62EC` | The list ("WCH CH32V2xx and CH32V3xx") |
| V407 / V467 | `0x7B8C32A7` | The list ("WCH CH32V407 and CH32V467") |
| V103 | `0x5C1A4E6B` | This core |
| L103 / M103 | `0x2E97D0C3` | This core |
| X035 / X033 | `0x8F3B26A1` | This core |
| X305 / X315 | `0x46D8E15F` | This core |
| M030 | `0xB2709C34` | This core |
| H415 / H416 / H417 | `0xD5E3A87A` | This core |
| V002–V007 / M007 (no USB; through `Update` from UART and the like) | `0x1F64C9E2` | This core |

The list's `0x699B62EC` covers V203 through V317, so the family ID cannot stop a V203 image going onto a V307 drive (the
reset-entry check passes; checking the part is the sketch's responsibility).

## Suspend, resume and remote wakeup

When the host stops the bus (suspend), `onBusEvent()` gets `Suspended`, and when it resumes, `Resumed`
(`USBDevice.suspended()`). To wake the host from the device, declare it in the configuration descriptor with
`config.remoteWakeupSupported = true`, and when the host has allowed it with SET_FEATURE(DEVICE_REMOTE_WAKEUP)
(`remoteWakeupEnabled()`), call `remoteWakeup()` during suspend.

| Controller | Resume signal |
|---|---|
| USBD (V20x) | CNTR.RESUME |
| USBFS (X035 / X033) | Moves the pull-up from D+ to D- for 8 ms (EVT's USBFS_Send_Resume) |
| USBFS (the OTG_FS layout of V20x / V30x / L103 / V205 / H41x), V103's USB | Inverts LOW_SPEED in UDEV_CTRL for 8 ms (K state; EVT's USBFS_Send_Resume. V103 has the same register and no EVT example; build only) |
| 1st-generation USBHS (V30x) | DEV_REMOTE_WAKEUP in the SUSPEND register |
| 2nd-generation USBHS | WAKE_CTRL |
| USBSS | Exit from U3 (LINK_TX_UX_EXIT) |

The host side (CH32RVUsbHost's `suspend()` / `resume()` / `onRemoteWakeup()`) uses the following signals per controller.

| Controller | Suspend | Resume signal | Receiving the peer's wakeup |
|---|---|---|---|
| USBFS (three layouts) | Stops SOF | Sets SYS_CTRL in BASE_CTRL to 11 for K for 20 ms, then 01 for SE0 (EOP) | In the suspend interrupt, when D+ / D- are K |
| 1st-generation USBHS (V30x) | Stops SOF and sets TX_BUS_SUSPEND | TX_BUS_RESUME (hardware drives K for 30 ms) | In the suspend interrupt, when LINESTATE in SUSPEND is K (build only) |
| 2nd-generation USBHS | SET_PORT_SUSP in PORT_CTRL | CLR_PORT_SUSP | On SUSP in PORT_CHG, when SUSP in PORT_ST drops |
| USBSS | LGO_U3 (an H416 / H417 link never enters U3: `suspend()` fails with `Timeout`) | LINK_TX_UX_EXIT | U3 to U0 (build only) |

On USBFS, restarting SOF alone does not wake an RP2040, and K cannot be produced with the low-speed bit or GPIO (V205).

The tests are bus procedures themselves (suspend, resume, remote wakeup), so they use a peer rather than a PC (only
real-transfer tests use a PC). The host side is usb-peer-host-power (the DUT is the host; Pico / P4 / CH32RV are the
device). The device side is usb-peer-power (the DUT runs tests/sketch_support/usb_contracts, which declares remote
wakeup): the only peer that can suspend is CH32RVUsbHost, on a USB 2.0 port, since its SuperSpeed port does not.

## PD (CH32RVUsbPd)

Receives fixed voltages or PPS voltages from a USB-C PD charger (sink, `USBPD`). The board can also be a PD supply (source,
`USBPDSource`; example: [PowerSource](../../libraries/CH32RVUsbPd/examples/PowerSource/README.md)). Power switching is done in
the sketch's callback, and whether that voltage is actually output is outside the library's scope. Sink and source do not
run at the same time.

```cpp
#include <CH32RVUsbPd.h>

void setup() {
  if (!USBPD.begin()) {
    return;
  }
  const uint32_t start = millis();
  while (!USBPD.ready()) {
    if (millis() - start >= 5000) {
      return;                       // may be unconnected or without PD
    }
  }
  USBPD.request(9000);               // 9 V; check the return value in a real app
}
void loop() { }                     // begin() keeps the PPS contract
```

This request raises VBUS itself to 9 V. Check the ratings of the power input circuit and the load, and for the first
connection follow [Preparing for the PD examples](../../libraries/CH32RVUsbPd/examples/README.md).

- Examples: [ListProfiles](../../libraries/CH32RVUsbPd/examples/ListProfiles/README.md) (the voltages a charger offers),
  [CycleVoltages](../../libraries/CH32RVUsbPd/examples/CycleVoltages/README.md) (switching fixed voltages with a button)
- Details are in the [CH32RVUsbPd README](../../libraries/CH32RVUsbPd/README.md).
- PD and device can be used at the same time on the same USB-C (CC on PC14 / PC15, data on PC16 / PC17). But unless the PD
  supply can also carry data (such as a PC port with PD), there is no situation where both help at once.
- Checked: the sink has been checked on X035 hardware against fixed-voltage and PPS chargers. The source is build and unit
  tests only; the X035-to-X035 test is not done yet (on the source board remove the CC Rd, R4 / R5 on WeAct).

## Cost (X035, difference from an empty sketch at flash 744 B / RAM 4 B)

| Sketch | Flash | RAM |
|---|---|---|
| Only `#include <CH32RVUsbDevice.h>` | 0 | 0 |
| DFU runtime only (`USBDevice.begin()`) | +10.8 KB | +1.8 KB |
| `SerialUSB` echo (with the default DFU runtime) | +13.1 KB | +2.4 KB |
| One keyboard (US layout, with DFU) | +16.0 KB | +2.1 KB |
| Vendor (bulk) round trip (with DFU, BOS / MS OS 2.0 included) | +12.5 KB | +2.4 KB |
| MSC + 8 KB RAM disk (with DFU; RAM includes the 8 KB disk) | +14.4 KB | +10.5 KB |
| CCID (with DFU) | +13.4 KB | +2.6 KB |
| Network (NCM, with DFU) | +13.4 KB | +5.9 KB |
| Audio (16 kHz mono microphone, with DFU) | +18.4 KB | +2.8 KB |
| Video (UVC, generated picture, with DFU) | +14.4 KB | +2.1 KB |

The descriptors (configuration, combined HID report, BOS, MS OS 2.0) are not kept in RAM; they are generated when the host
reads them. Compared with keeping them in RAM, this takes about 1 KB more flash and about 0.9 KB less RAM (a choice suited
to X035's small RAM). What is paid only once whichever class you use is the core (EP0, standard requests, descriptor
building, about 3 KB), the X035 driver (about 2.7 KB), and the BOS / MS OS 2.0 the DFU runtime brings in (about 1.8 KB).
Code for speeds the series cannot reach (High / SuperSpeed on X035) is dropped at build time. Each keyboard layout is about
1 KB.

## Host (CH32RVUsbHost)

Makes the chip's USB port a host and connects keyboards, mice, USB serial, MIDI, USB memory, vendor bulk devices and smart
card readers. The API is EspUsbHost's (the same author's, for ESP32) with `CH32RVUsbHost` in place of the name.

```cpp
#include <CH32RVUsbHost.h>

CH32RVUsbHost usb;
CH32RVUsbHostCdcSerial port(usb);       // USB serial as a Stream

void setup() {
  Serial.begin(115200);
  usb.onKeyboard([](const CH32RVUsbHostKeyboardEvent &e) { if (e.pressed && e.ascii) Serial.print((char)e.ascii); });
  port.begin(115200);
  if (!usb.begin()) {
    Serial.println(usb.lastErrorName());
  }
}
void loop() {
  deliverEvents();                      // onKeyboard() runs here
  while (port.available()) Serial.write(port.read());
}
```

| Series | Port | Checked |
|---|---|---|
| CH32X035 R8T6 / C8T6 / G8U6 / G8R6 | USBFS (PC16 / PC17) | HID, CDC, MSC, MIDI, vendor and CCID checked on C8T6 hardware against an ESP32-S3 (EspUsbDevice) |
| CH32X035 F8U6 / F7P6 / D8U6, X033 | The silicon has no host (the datasheet's part table). `begin()` gives `Unsupported` | Checked on F8U6 hardware |
| CH32V203 / V208 | USBFS (PB6 / PB7) | Checked on V203RBT6 hardware against an RP2040 (Pico) (HID, classes, input, storage) |
| CH32V103 | USB (old IP, PA11 / PA12) | Build only |
| CH32V303 / V305 / V307 / V317 | USBFS (PA11 / PA12). V305 / V307 / V317 also have the 1st-generation USBHS (`CH32RV_USB_HOST_PORT_HIGH_SPEED`, PB6 / PB7, needs HSE) | Build only |
| CH32V407 / V467 | USBHS1 (default), USBHS2 (`CH32RV_USB_HOST_PORT_HIGH_SPEED_2`) | Checked on V407's USBHS1 against an ESP32-P4 (HS) |
| CH32X305 / X315 | USBHS (default) | Build only |
| CH32V205, H41x | USBFS (default), USBHS (`CH32RV_USB_HOST_PORT_HIGH_SPEED`) | Build only |
| CH32H416 / H417 | In addition to the above, USBSS (`CH32RV_USB_HOST_PORT_SUPER_SPEED`, SuperSpeed only, `CH32RVUsbHcdUsbss.cpp`) | Implemented, not checked on hardware |

- The port is chosen with `CH32RVUsbHostConfig.port` (the same form as EspUsbHost's `EspUsbHostConfig.port`). The
  2nd-generation USBHS host (`CH32RVUsbHcdUsbhs2.cpp`) handles HS devices at HS, and FS / LS devices behind an HS hub with
  split transactions (build only; [the library README](../../libraries/CH32RVUsbHost/README.md#ports-and-speed)). The
  1st-generation USBHS host (`CH32RVUsbHcdUsbhs1.cpp`) has no split. Only the driver of the port the sketch chose is linked.
- VBUS is supplied by the board (the chip has no switch for it).
- Host and device use the same controller, so only one of them at a time (if the other is running, `Busy`).
- The host stack and controller drivers (`CH32RVUsbHcdUsbfs.cpp`, `CH32RVUsbHcdUsbhs2.cpp`, the table in
  `internal/CH32RVUsbHcd.h`) are this core's own. Each open endpoint has its own transfer, and NAKs are retried in the next
  frame. Enumeration advances the root port and hub ports with non-blocking state machines.
- Enumeration resets the port and tries up to 3 times. On the root port, a device that did not answer all three times is
  tried again every 2 seconds while it stays connected, because a device still starting up or one held by a debugger
  answers later. Also, if the device restarts quickly, it may not show up as a disconnect (on hardware: an RP2040 being
  written stayed in place after its restart). Behind a hub, it is retried on changes of the hub port.
- Details are in the [CH32RVUsbHost README](../../libraries/CH32RVUsbHost/README.md). The peer tests are in
  [tests/peer/usb](../../tests/peer/usb/README.md) (an ESP32-S3 or RP2040 is the peer; both X035's host and
  device are checked there).

## Unchecked configurations and what is missing

- **Device drivers:** checked on hardware are X035 / X033 and H417 (FS, SS). The drivers of other series are build only (the
  controller table above).
- **Clock:** L103 / M103 USB works only when CPU Clock is 48 / 72 / 96 MHz (96 MHz is the default; L103 / M103 USB is not checked
  on hardware). V208 has no clock that allows USB and Ethernet at the same time (the menu table in the README).
- **PD:** M030's second block (USBPD1, PA2 / PA3) cannot be used. Only X035 is checked on hardware.
- **H417:** USBHS is not checked on hardware (it shares pins with SWD; after the host's `begin()` the debugger cannot
  connect). V5F is not used.
- **IP layer of USB networking:** it sits on lwIP (`NetworkUsbNcm`, docs/dev/network-stack.ja.md). NCM is not checked on
  hardware.
- **Entry to the factory ISP:** `enterBootloader()` (DFU_DETACH, 1200 bps touch) is checked on hardware on X035 / X033.
  X305 / X315 have the same FLASH_STATR.BOOT_MODE, so the same steps are in place, but they are not checked on hardware
  (nor which port the bootloader waits on). H41x has BOOT_MODE, but trying it failed to boot (above). V20x / V30x / V103 /
  L103 / V205 / M030 / V4x7 have no BOOT_MODE, and the bootloader can be entered only with the BOOT0 pin, so it is an
  ordinary reset.
- **Host:** checked on hardware are X035 (C8T6, against an ESP32-S3 and an RP2040) and V407 (USBHS1, against an ESP32-P4 at
  HS). V20x / V30x / V205 / L103 / M030 / H41x (the USBOTG_FS layout, `ch32rv_usbfs_otg.h`), V103's old IP, V407's USBHS2,
  the USBHS of X305 / X315 and V205 / H41x, V30x's 1st-generation USBHS, and split behind an HS hub are build only.
- **Missing:** host isochronous and USB networking (audio, video, NCM). Device firmware update (DFU download, UF2 drive) and
  remote wakeup are build only and not checked on hardware.

## Known issues

- For what has been checked on hardware, see the support tables above. On unchecked configurations, also check the
  following.
  - USB's 48 MHz is made from HSI (±1.6–2.5 %). USB Full Speed requires ±0.25 %. X035 works on HSI, but if communication
    is unstable on other series, choose HSE in the Clock Source menu.
  - Whether automatic toggling works on endpoints 4–7 of V103's USBFS (the documentation can be read as EP1–3 only).
  - If the core redoes `SystemInit()` after a debugger rewrote the clock, the USB divider (USBPRE) is lost.
- The reply to DFU_DETACH often comes back as a STALL (libusb's Pipe error) on the host side. The device enters the
  bootloader every time, so the host side should ignore the error in the reply and wait for the bootloader to appear.
- Calling a long `delay()` inside a provider callback (such as MSC's `onRead()`) stops USB processing for that time (it does
  not nest). Notification callbacks are called from `deliverEvents()`, so USB keeps going even during a `delay()` inside
  them.
- **A read-protected X035 cannot be written over USB** (measured on the ch32rv side, BTVER 2.60). DFU_DETACH or the touch
  sets BOOT_MODE, but the bootloader cannot read flash, stops, and the ISP does not appear. Also, if a debugger connects
  even once after power-up, the app stops too. The only way out is `ch32rv recover --method unprotect` over the debug lines
  (erasing all of flash).
