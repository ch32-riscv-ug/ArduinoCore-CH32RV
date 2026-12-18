# ADR-0012: The USB stack is the core's own

[日本語](0012-usb-stack.ja.md)

- Status: Accepted

## Decision

USB device (`CH32RVUsbDevice`) and USB host (`CH32RVUsbHost`) both run on this core's own stack. Neither WCH EVT's USB API nor TinyUSB is used. PD is `CH32RVUsbPd` ([Using USB (device, host, PD)](../guide/usb.md)). The API follows EspUsbDevice / EspUsbHost, with matching library and class names ([Aligning the API with EspUsbDevice v3](../dev/usb-espusbdevice-v3.ja.md) (Japanese)).

- **Contexts**: an interrupt only takes in SETUP and records finished transfers. Requests, descriptors and class handling run in the normal context (a system service, [ADR-0016](0016-execution-model.md)), after `loop()` and inside `delay()`. The sketch's callbacks are called from `deliverEvents()`.
- **Controllers**: abstracted by a driver table, one added per series (`CH32RVUsbDcd.h` for device, `CH32RVUsbHcd.h` for host).
- **Descriptors**: on the device side, class objects are attached by declaration and assembled by `begin(config)`. Full, High and SuperSpeed sets are built according to the speed argument. Classes not declared are not linked.
- **Sizes**: build-time defines are not used for class counts or buffers. They come from per-class limits, `setBuffers()` and the packet limit the driver reports (`maxPacketSize()`). The remaining defines are only the default identification strings and the limit of the composite buffer.
- **Host enumeration**: the root port and hub ports advance through a non-blocking state machine. MSC's TEST UNIT READY gives up after a number of tries (so other interfaces' mounts are not held up).
- **Start**: USB does not start by itself at boot. Starting it before `setup()` does not shorten enumeration (0.3-0.5 s), and it would cost sketches that do not use USB (about 11 KB of flash and 2.5 KB of RAM on X035).
- **Writing over USB**: there are two entries, the 1200 bps touch (CDC) and DFU_DETACH (DFU runtime). ch32rv's `isp flash --entry auto` (X03x) and `boot dfu flash` (H41x) handle them ([Upload routes](../guide/upload-routes.md)).

## Reasons

- With classes attached by declaration and descriptors built in `begin()`, hardly any of TinyUSB's class drivers were used, while many patches and build-time defines (counts, buffers) remained. On X035 the same CDC + HID + MIDI + DFU came out about 13 KB of flash and 2.6 KB of RAM smaller on our own stack.
- CherryUSB has no X035 port and calls callbacks inside interrupts, which does not fit the split of contexts.
- Using each series' EVT USB API directly would split the Arduino-side API and the maintenance per series.

## Origin

The host procedures for USB serial chips (CH34x, CP210x, FTDI and others) are a rewrite of TinyUSB's `cdc_host.c` (MIT). The origin is noted in the file.
