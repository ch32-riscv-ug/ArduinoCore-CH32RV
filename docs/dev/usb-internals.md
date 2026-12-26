# How USB works inside

[日本語](usb-internals.ja.md)

The controller drivers of [CH32RVUsbDevice](../../libraries/CH32RVUsbDevice/README.md) and [CH32RVUsbHost](../../libraries/CH32RVUsbHost/README.md),
their clocks, the habits of each chip, and how a firmware update works. How to use them is in
[Using USB (device, host, PD)](../guide/usb.md). Both are this core's own stacks; TinyUSB is not used
([ADR-0012](../adr/0012-usb-stack.md)). How the API was aligned with EspUsbDevice is in
[Matching the API with EspUsbDevice v3](usb-espusbdevice-v3.md).

## Controllers and drivers (device side)

The series with a USB controller, the kind of IP each has, and the driver.
- The controllers per series follow device-data's features.csv.
- The IP kinds are sorted by the struct layouts in EVT.

| IP | Series | Driver |
|---|---|---|
| USBFS (X035 type) | X035 / X033 | `CH32RVUsbDcdUsbfsX03x.cpp` |
| USBFS (USBOTG_FS type) | H417 / H416 / H415 | `CH32RVUsbDcdUsbfsOtg.cpp` |
| 〃 | V203 / V208 (PB6 / PB7) | 〃 |
| 〃 | V303 / V305 / V307 / V317, V205, L103 / M103, M030 | 〃 |
| USB (old IP) | V103 | `CH32RVUsbDcdUsbV103.cpp` |
| USBD (fsdev type, shared with CAN) | V203 / V208 | `CH32RVUsbDcdUsbd.cpp` (specify `Usbd`) |
| USBHS 1st generation | V305 / V307 / V317 | `CH32RVUsbDcdUsbhs1.cpp` (`HighSpeed`, needs HSE) |
| USBHS 2nd generation | H417 / H416 / H415, V205, X305 / X315, V407 / V467 (two units; the second is `HighSpeed2`) | `CH32RVUsbDcdUsbhs2.cpp` (HS needs HSE) |
| USBSS | H417 / H416 | `CH32RVUsbDcdUsbss.cpp` |
| 〃 | X315 (device only) | 〃 (`SuperSpeed`) |

`Auto` chooses the series' default controller. It is not necessarily the fastest controller. Choose after checking the
pins, the clock and sharing with other functions. The selection rules are implemented in
[CH32RVUsbDevicePort.h](../../libraries/CH32RVUsbDevice/src/internal/CH32RVUsbDevicePort.h).

## How 48 MHz is made

How 48 MHz is made differs by series (the top of `CH32RVUsbDcdUsbfsOtg.cpp`).
- **V20x / V30x:** the system clock PLL (96 MHz) divided by 2 with USBPRE.
- **L103 / M103:** the same method as V20x / V30x. It can be made only when CPU Clock is 48 / 72 / 96 MHz (96 MHz is the
  default; at 8 MHz `begin()` fails).
- **V205:** uses the USBHS PLL, referenced to HSI if there is no HSE.
- **M030:** starts and uses a fixed-ratio PLL.
- **H41x:** the USBHS PLL divided by 10.

If the core redoes `SystemInit()` after a debugger rewrote the clock, the USB divider (USBPRE) is lost.

USB Full Speed asks for ±0.25 %, and HSI is ±1.6 to 2.5 %. X035 is a chip made to run USB from HSI.

## H41x and SuperSpeed

H417 / H416 use USBSS (`CH32RVUsbDcdUsbss.cpp`) and connect only to SuperSpeed hosts.
- **USBSS does not fall back to USB 2.0 by itself.** The USB 2.0 lines (USBHS, PB8 / PB9) are shared with SWCLK / SWDIO,
  so falling back would lock the probe out without the sketch having asked for it. USBHS is a separate driver, chosen with
  `HighSpeed`.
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
  - The USBHS driver stops SDI with SW_CFG = 100b in AFIO_PCFR1 and hands the pins to the PHY. SWD is unusable until the
    next reset.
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
  boundary (misaligned, it goes one packet at a time and the intervals do not line up).
- **An isochronous packet damaged on the wire is not sent again (USB's rule).** On SuperSpeed IN, one damaged packet makes
  the host fail that interval (-71 / EPROTO on Linux), and the packets left over arrive in the next one, which is short;
  the interval after that is whole again. A counter at the start of each interval lets the receiver see what is missing.
  Send data that must not have gaps over bulk (the controller sends a damaged packet again).
- **On SuperSpeed the drivers send from the shared SRAM only (CH32H417 / H416, device and host).** When the other end asks
  for a damaged packet again, the controller reads it from memory a second time by itself. Out of the V5F's DTCM or the
  flash it can then send data from the wrong place, with a good CRC and no error on either side (a hardware defect). So
  bulk, interrupt and control data that is anywhere else is copied through a buffer in the shared SRAM first. With
  CPU Core = V5F, static and local variables are in the DTCM: mark a buffer for fast transfers `CH32RV_DMA_MEM`, or take
  it from `malloc()`, and it goes out without the copy. The same holds for a sketch that drives the controller itself.
- **USBSS needs the system clock speed.** While running at HSI 25 MHz, the DMA could not keep up with the link, and 32-byte
  chunks were duplicated from the 96th byte of EP0 IN on. At the default 400 MHz (V3F and HCLK at 100 MHz), up to 512 bytes
  come back correctly.
- **Where the steps come from:** they follow EVT's USBSS demo and the cautions measured in TinyUSB PR #3779. They are
  summarized at the top of the file.

## Endpoints and descriptors

- The Full drivers (X03x, V103, the USBOTG_FS type, USBD) take up to 64 bytes on every endpoint. USBD shares its 512 bytes of packet memory with CAN1.
- Whether automatic toggling works on endpoints 4 to 7 of V103's USBFS is not known (the documentation can be read as EP1 to 3 only).
- There are no build-time limits. The number of classes, the number of HID classes, and the sizes of the configuration
  descriptor, the combined HID report descriptor, BOS and Microsoft OS 2.0 have no fixed limit, because none of them is built
  and kept in RAM; they are generated per EP0 packet when the host reads them (the number of endpoints is set by the
  controller). The default identifiers and names are not changed with defines either (change them at run time with
  `CH32RVUsbDeviceConfig`, `setName()`, `vendorID()` and so on). The only remaining define is `CH32RV_USB_NO_DEFAULT_DFU`,
  which removes the default DFU runtime from the build.

### What the cost is made of (X035)

The descriptors (configuration, combined HID report, BOS, MS OS 2.0) are not kept in RAM; they are generated when the host
reads them. Compared with keeping them in RAM, this takes about 1 KB more flash and about 0.9 KB less RAM (a choice suited
to X035's small RAM). What is paid only once whichever class you use is the core (EP0, standard requests, descriptor
building, about 3 KB), the X035 driver (about 2.7 KB), and the BOS / MS OS 2.0 the DFU runtime brings in (about 1.8 KB).
Code for speeds the series cannot reach (High / SuperSpeed on X035) is dropped at build time. Each keyboard layout is about
1 KB.

## Windows and MS OS 2.0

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

## The stack's load

`ch32rv_usb_task()` does the USB work, and only when the controller has an event. The load while idle, as `loop()` iterations per second on X035: 428,000
without USB and 207,000 with it. Processing on every pass would drop it to 78,000.

There is no mechanism that starts USB automatically at startup (so that sketches that do not use USB could still be written). Starting before `setup()`
does not change the time to be recognized (0.3 to 0.5 seconds), and it would cost even sketches that do not use USB (about 11 KB of flash and 2.5 KB of RAM).

The upload entries (the DFU runtime, the 1200 bps touch) and how the bootloader is entered are in [How the upload routes work](upload-internals.md).

## How a firmware update works

`CH32RVUsbDeviceDfu`, `CH32RVUsbDeviceMscFirmwareDisk` and the Update library all write with the same core parts (`internal/ch32rv_update.h`, the staging in `ch32rv_flash.h` and
`ch32rv_flash_install()`). Nothing is linked into sketches that do not use them.

Cost (X035, difference from a sketch with only `USBDevice.begin()`): `CH32RVUsbDeviceDfu` is flash +3.6 KB, RAM +1.0 KB (of
which the 600 B copy routine runs from RAM and counts in both), plus `transferBytes` (default 1 KB) from the heap on the
first download. `CH32RVUsbDeviceMscFirmwareDisk` is flash +5.1 KB and RAM +1.0 KB plus `storage`, compared with an MSC RAM
disk.

### Where the image goes and how it is swapped in

**It is placed in the flash after the sketch and copied to the start at restart.** Why:

- The series of this core boot at reset from address 0 of code flash (or the factory bootloader in system flash). There is
  no mechanism like ESP32's OTA that switches "the partition to boot next". Only a build with Remote Update On has a loader
  ([How Remote Update works](remote-update.md)); this section is about Off.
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
([boot hold](../guide/upload-routes.md#trying-images-that-may-lock-out-the-debugger-boot-hold); the usb-peer-firmware test adds it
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
- The DFU mode after DFU_DETACH on H41x ([H41x and SuperSpeed](#h41x-and-superspeed)) is a different route that writes directly to the start of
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

### UF2 family IDs

[microsoft/uf2's list](https://github.com/microsoft/uf2/blob/master/utils/uf2families.json) has only two WCH entries.
Series in the list use those IDs, and this core chose IDs for the others (values that overlap no ID in the list;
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

## Suspend and resume signals

The device side (`remoteWakeup()`):

| Controller | Resume signal |
|---|---|
| USBD (V20x) | CNTR.RESUME |
| USBFS (X035 / X033) | Moves the pull-up from D+ to D- for 8 ms (EVT's USBFS_Send_Resume) |
| USBFS (the OTG_FS layout of V20x / V30x / L103 / V205 / H41x), V103's USB | Inverts LOW_SPEED in UDEV_CTRL for 8 ms (K state; EVT's USBFS_Send_Resume. V103 has the same register and no EVT example) |
| 1st-generation USBHS (V30x) | DEV_REMOTE_WAKEUP in the SUSPEND register |
| 2nd-generation USBHS | WAKE_CTRL |
| USBSS | Exit from U3 (LINK_TX_UX_EXIT) |

The host side (CH32RVUsbHost's `suspend()` / `resume()` / `onRemoteWakeup()`) uses the following signals per controller.

| Controller | Suspend | Resume signal | Receiving the peer's wakeup |
|---|---|---|---|
| USBFS (three layouts) | Stops SOF | Sets SYS_CTRL in BASE_CTRL to 11 for K for 20 ms, then 01 for SE0 (EOP) | In the suspend interrupt, when D+ / D- are K |
| 1st-generation USBHS (V30x) | Stops SOF and sets TX_BUS_SUSPEND | TX_BUS_RESUME (hardware drives K for 30 ms) | In the suspend interrupt, when LINESTATE in SUSPEND is K |
| 2nd-generation USBHS | SET_PORT_SUSP in PORT_CTRL | CLR_PORT_SUSP | On SUSP in PORT_CHG, when SUSP in PORT_ST drops |
| USBSS | LGO_U3 (an H416 / H417 link never enters U3: `suspend()` fails with `Timeout`) | LINK_TX_UX_EXIT | U3 to U0 |

On USBFS, restarting SOF alone does not wake an RP2040, and K cannot be produced with the low-speed bit or GPIO (V205).

The tests are bus procedures themselves (suspend, resume, remote wakeup), so they use a peer rather than a PC (only
real-transfer tests use a PC). The host side is usb-peer-host-power (the DUT is the host; Pico / P4 / CH32RV are the
device). The device side is usb-peer-power (the DUT runs tests/sketch_support/usb_contracts, which declares remote
wakeup): the only peer that can suspend is CH32RVUsbHost, on a USB 2.0 port, since its SuperSpeed port does not.

## The host stack

- Each open endpoint has its own transfer, and NAKs are retried in the next frame. Enumeration advances the root port and
  hub ports with non-blocking state machines.
- Enumeration resets the port and tries up to 3 times. On the root port, a device that did not answer all three times is
  tried again every 2 seconds while it stays connected, because a device still starting up or one held by a debugger
  answers later. Also, if the device restarts quickly, it may not show up as a disconnect (on hardware: an RP2040 being
  written stayed in place after its restart). Behind a hub, it is retried on changes of the hub port.
- The drivers are `CH32RVUsbHcdUsbfs.cpp` for the USBFS kinds, `CH32RVUsbHcdUsbhs1.cpp` and `CH32RVUsbHcdUsbhs2.cpp` for USBHS, and
  `CH32RVUsbHcdUsbss.cpp` for USBSS. The table in `internal/CH32RVUsbHcd.h` is the boundary to the stack, and only the driver of
  the port the sketch chose is linked.
- The peer tests are in [the USB peer tests](../../tests/peer/usb/README.md).
