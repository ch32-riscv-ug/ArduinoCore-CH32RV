# USB host examples

[日本語](README.ja.md)

The board is the USB host; the PC observes its UART. Start with [DeviceInfo](DeviceInfo/README.md) to confirm enumeration, then select a class example. Connect a USB device to the board host data port, not another host.

## Parts and connections

Check the exact part for host capability. A working USB device port does not establish host support. Consult the [library support information](../README.md#support) for controller, pins, clocks and hardware verification.

Wire D+/D− and GND, and provide 5-V VBUS to the device from the board power circuit/switch. `usb.begin()` does not create a supply or configure the Type-C power role. A device-only Type-C connector with sink Rd resistors does not by itself provide host/source wiring; check the board source/CC circuit.

Every example uses the hardware `Serial` at 115200 baud, 8N1. Wire board TX→adapter RX and GND; board RX←adapter TX is also required for console input in USBSerial and VendorBulk. Use the board I/O voltage.

## Build and run

Choose the exact Part Number in Arduino IDE, then File → Examples → CH32RVUsbHost. From the repository root with the core installed:

```sh
arduino-cli compile --fqbn ch32-riscv-ug:ch32rv:CH32X035:part=CH32X035C8T6 \
  libraries/CH32RVUsbHost/examples/DeviceInfo
```

1. Upload with the peripheral disconnected and open the UART monitor.
2. Confirm VBUS and data wiring, then connect the peripheral.
3. Inspect its interfaces with DeviceInfo and choose the matching class example.
4. Check I/O, unplug and replug behavior with a matching device.

Generated `sketch.yaml` profiles declare build conditions, not host-capable hardware. A series profile can compile on a part without host support. See the [build rules](../../../docs/dev/examples-build-rules.md).

## Task processing and selection

The host stack runs after `loop()` and during `delay()`. Call `usb.task()` in long processing loops. Callbacks run only from `deliverEvents()`, which each example calls at the top of `loop()`; they may use blocking APIs but should remain short. Several examples set a flag and open or transfer from `loop()`. See the [guide](../../../docs/guide/sketch-guide.md).

| API/state | Meaning |
|---|---|
| `usb.begin()` / `usb.ready()` | Host controller startup, not readiness of the intended peripheral |
| `onDeviceConnected()` | Enumeration notification; retain its `address` to identify the device |
| `serialReady()` / `midiReady()` / `mscReady()` and similar | Usable class function; card or medium readiness can require further checks |
| Open/transfer result | Check success; on `false`, inspect `lastErrorName()` immediately |

The default address selects the first matching device. For multiple peripherals, retain the callbacks' `address` and pass explicit address arguments, or CDC `setAddress()`/`setPort()`. Do not assume addresses survive reconnect. Copy callback reference/pointer data if it must be retained.

Waiting APIs delay the rest of the sketch. Do not call them in an ISR. A callback can set a flag and leave open/transfer work to `loop()`; that keeps connection notices apart from transfers. Decide how pending output and state are handled on disconnect.

For hubs, composite devices, class coverage and capacity limits, consult the [library README](../README.md). Device-side examples make useful peers with known protocol behavior.

## Troubleshooting

| Symptom | Check |
|---|---|
| `Unsupported` | Exact part and host support table |
| `Busy` | Active device stack on the same controller; `end()` before switching |
| No connection event | VBUS, GND, D+/D−, device-mode port and UART logging |
| Identity printed, no class I/O | Class/protocol support, `*Ready()` and open results |
| `Timeout` / `Stalled` | Missing response versus a peer refusing a request; inspect `lastErrorName()` and descriptors |
| Large composite cannot enumerate | Library configuration/descriptor capacity and RAM requirements |
| Storage reader never ready | Media presence and the library known limitations |
| Serial losses | Polling frequency, return values and compile-time ring/FIFO sizes |

See the [library API](../README.md) and [peer tests](../../../tests/peer/usb/README.md) for support and verification boundaries.

## Examples

| Example | Purpose |
|---|---|
| [CcidReader](CcidReader/README.md) | A USB CCID reader example printing card ATR and a SELECT MF status word. |
| [DeviceInfo](DeviceInfo/README.md) | UART device identity, strings, interfaces and endpoints: the first check for host wiring. |
| [Keyboard](Keyboard/README.md) | USB keyboard ASCII input printed on UART, with Caps/Num Lock LED updates. |
| [MIDI](MIDI/README.md) | UART logging of USB MIDI messages, with periodic transmission of Note 60. |
| [MSCBlockDump](MSCBlockDump/README.md) | USB storage INQUIRY/capacity and a hex dump of the first block, without a filesystem. |
| [Mouse](Mouse/README.md) | UART inspection of USB mouse relative movement, wheel and button bitmap. |
| [HostHidReports](HostHidReports/README.md) | Gamepad, media-key and system-key reports, each with the device it came from. |
| [HostComposite](HostComposite/README.md) | Keyboard, mouse, media and system keys at once, from one composite device or several behind a hub, each tagged with its device and interface. |
| [HostGamepad](HostGamepad/README.md) | A gamepad's sticks, hat and buttons, read by the usages of the fields decoded from its descriptor. |
| [HostHubDevices](HostHubDevices/README.md) | The tree of devices behind a hub, listed on each connection and disconnection. |
| [USBSerial](USBSerial/README.md) | A bidirectional UART-console bridge to a CDC-ACM device or supported USB-UART adapter. |
| [VendorBulk](VendorBulk/README.md) | A vendor bulk interface bridge: UART input to bulk OUT, and received bulk IN shown as hex. |
| [AudioStreams](AudioStreams/README.md) | A USB audio device's PCM streams listed, a 440 Hz tone on its output, its input's peak level. |
