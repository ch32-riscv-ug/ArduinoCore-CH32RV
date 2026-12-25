# CH32RVUsbDevice — the chip's own USB as a device

[日本語](README.ja.md)

CDC serial, HID (keyboard, mouse, gamepad, media keys, system control, vendor,
custom), MIDI, vendor bulk (with WebUSB and the Microsoft OS 2.0 descriptors),
mass storage (RAM disks, an SD card), a smart card reader (CCID), a network
adapter (CDC-NCM), audio (UAC1/UAC2), a camera (UVC) and a DFU runtime
interface (an upload entry), combined by declaring them. The API follows
[EspUsbDevice](https://github.com/tanakamasayuki/EspUsbDevice); migration also
requires checking API differences, pins, RAM, endpoints and bandwidth below. Built on its own device stack, not
TinyUSB ([ADR-0012](../../docs/adr/0012-usb-stack.md)). The full guide is
[the USB guide](../../docs/guide/usb.md).

```cpp
#include <CH32RVUsbDevice.h>

CH32RVUsbDevice device;
CH32RVUsbDeviceHidKeyboard keyboard(device);

void setup() {
  keyboard.setLayout(CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP);
  CH32RVUsbDeviceConfig config;
  config.product = "My keyboard";
  if (!device.begin(config)) {
    // device.lastErrorName() says why
  }
}
void loop() {
  keyboard.write("Hello @\n");
  delay(3000);
}
```

`USBDevice` and `SerialUSB` are predefined like `Serial`, so `SerialUSB.begin()`
alone works too.

Without a product name (`config.product`), the device calls itself by the part number chosen in the
board menu (the series when Part Number is ANY: `CH32X035F8U6`, `CH32H417`), which is what the IDE's
port list (`CH32X035F8U6 <USB serial> (COM6)`) and Linux's `/dev/serial/by-id/` show.

Start with [SerialUSBEcho](examples/SerialUSBEcho/README.md). The
[example guide](examples/README.md) covers wiring, building, UART versus USB
CDC, and troubleshooting. Every example has English and Japanese instructions.

## Coming from EspUsbDevice

| EspUsbDevice | CH32RVUsbDevice |
|---|---|
| `#include "EspUsbDevice.h"` | `#include <CH32RVUsbDevice.h>` |
| `EspUsbDevice`, `EspUsbDeviceHidKeyboard`, ... | `CH32RVUsbDevice`, `CH32RVUsbDeviceHidKeyboard`, ... |
| `ESP_USB_HID_KEY_A`, `ESP_USB_DEVICE_MOD_LEFT_SHIFT`, ... | `CH32RV_USB_HID_KEY_A`, `CH32RV_USB_DEVICE_MOD_LEFT_SHIFT`, ... |
| `ESP_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP` (an enum) | `CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP` (a table object; same call) |
| `EspUsbDeviceConfig::controller` | `CH32RVUsbDeviceConfig::controller` (`CH32RVUsbController`) |
| `lastError()` returns `esp_err_t` | `lastError()` returns `CH32RVUsbDeviceError`; `lastErrorName()` as before |

### Differences

- **Callbacks are `CH32RVCallback`** (EspUsbDevice takes `std::function`): a
  function pointer, or a lambda capturing at most two pointers' worth
  (`[this]`, a pointer and a small value). No heap; a bigger capture is a
  compile error.
- **Only the keyboard layouts a sketch names are linked**; all 19 together
  would be about 17 KB.
- **CDC is a `Stream`** (`print()` and the rest work as they are), and blocks until everything is written while a host
  has the port open - up to `setTxTimeoutMs()` (250 ms) without progress,
  then the rest is dropped (EspUsbDevice does the same, but sends without a
  host that has the port open too). How this library
  follows EspUsbDevice v3 is in [the EspUsbDevice v3 alignment](../../docs/dev/usb-espusbdevice-v3.md). It also takes the
  1200 bps touch.
- **The stack runs from `loop()` and `delay()`**, not an RTOS task;
  `device.task()` runs it explicitly.
- **Notification callbacks run from `deliverEvents()`** (`onRx()`,
  `onLineState()`, `onBusEvent()`, `onFrame()` ...), which the sketch calls
  in `loop()`; never inside `delay()`. Until then the data waits in the
  class's buffer or the host. Providers the host waits on (`onRead()` /
  `onWrite()` of MSC, `onApdu()`, `onControlRequest()`, `onFillPayload()`)
  are called inside the stack.
- **Each class has a count limit** (CDC and MIDI 4, vendor and video 2, MSC
  8 logical units, HID 4 interfaces, others 1); within it, declaring is enough. CDC and vendor buffers are set
  with `configure(CH32RVUsbBulkStreamConfig)` (EspUsbDevice v3's field names):
  the class's own by default, the sketch's array when given; nothing is
  allocated. The receive ring holds at least one packet of the speed the host
  picked (64 / 512 / 1024 bytes): the class's own store is rounded up to it; a
  sketch's array smaller than a packet never receives at that speed. CCID (`CH32RVUsbCcidConfig`) and video (`CH32RVUsbVideoConfig`)
  are set with `configure()` too. Neither the number of classes nor the size
  of the descriptors has a build-time limit.
- **Disks are objects the MSC class reads from** (`setStorage()`; `attach()`
  does it), not lambdas bound to `onRead()`.
- **The network's IP layer** (`ipConfig()`, `dhcpServer()`, `dhcpClient()`,
  `dhcpAdvertiseGateway()`, `dhcpDns()`, `defaultRoute()`, `beginNetwork()`,
  `networkUp()`, `localIP()`) comes from the Network library: a sketch using it
  has `#include <Network.h>` too. That library is for the series with an Ethernet
  MAC (V208, V307/V317, V407/V467, H41x), not the X035. Without
  `beginNetwork()` the function exchanges raw Ethernet frames. Each controller's
  support is in the [USB support table](../../docs/guide/usb.md#support).
- **Firmware update**: `CH32RVUsbDeviceDfu` (DFU download) and `CH32RVUsbDeviceMscFirmwareDisk` (a drive for a UF2 or
  `.bin`). The image is staged in the flash after the sketch, checked, and copied over the sketch at the restart
  ([the USB guide](../../docs/guide/usb.md#firmware-update-dfu-download-uf2-drive)).
- **The CDC and vendor classes' direct path (`writeDirect()`, from their shared base `CH32RVUsbDeviceBulkStream`) works on every series**:
  one transfer straight from the caller's buffer, which stays untouched until
  `onDirectTxComplete()` hands it back (once, whether sent, reset or `end()`).
  No build flag and no alignment rule. On USBSS the DMA reads a 4-byte-aligned
  buffer in the main SRAM itself; any other goes through a small copy at about
  half the speed. On CH32H41x mark a static buffer `CH32RV_DMA_MEM` to keep it
  out of the V5F's DTCM. Receiving can borrow too (`rxMode` Borrowed, `readDirect()`),
  and either loan can be cancelled (`cancelDirectTx()` / `cancelDirectRx()`).
  `onRxData()` is a run-time choice; its transfers land in the receive buffer
  `configure()` gives. Only here:
  `setInterfaceProtocol()` (subclass / protocol) and the HID vendor class's
  `setUsage()`.
- **A DFU runtime interface comes by default**; `config.dfuRuntime = false`
  leaves it out. The transition and programming method depend on the series:
  factory ISP, self-programming DFU mode, or a normal reset. See
  [USB uploading](../../docs/guide/usb.md#writing).
- **The descriptor getters have the same names** (`deviceDescriptor()`,
  `configurationDescriptor()`, `stringDescriptor()`, `bosDescriptor()`,
  `microsoftOs20Descriptor()`, `hidReportDescriptor()` and the rest). Nothing
  is kept resident: configuration, BOS, MS OS 2.0 and HID report getters use
  shared heap storage. Consume or copy the result before the next descriptor-building
  call, including a different getter. String pointers last until the next
  `stringDescriptor()` call. `onAnyControlRequest()`
  behaves the same (vendor requests at SETUP, every control transfer at ACK).
- **Only here**: `CH32RVUsbDeviceDfuRuntime` (the ISP entry), predefined
  `SerialUSB` / `USBDevice`, `enterBootloader()`, `onBusEvent()` (reset,
  configured, unconfigured, suspended, resumed),
  `configurationDescriptorFor(CH32RVUsbSpeed)`.

## Classes

| Class | What it is |
|---|---|
| `CH32RVUsbDevice` | The device. `begin(config)`, `end()`, `started()` / `ready()`, `remoteWakeupEnabled()` / `remoteWakeup()` (declared with `config.remoteWakeupSupported`), `task()`, `sendHidReport()`, `lastErrorName()`, `enterBootloader()`, `requestBootloader()` (from inside a USB callback: it goes once the answer is out), `maxCdcPorts()`, `functionCount()` / `function(i)`, `droppedBusEvents()` / `droppedControlRequests()` (notifications that did not fit before a `deliverEvents()`) |
| `CH32RVUsbDeviceCdcSerial` | A virtual COM port (`Stream`). `connected()`, `lineCoding()`, `lineState()`, `onLineCoding()`, `onLineState()`, `onRx()`, the 1200 bps touch (`setBootTouchEnabled(false)` turns it off; `bootTouchEnabled()`), `setDebugOutput(true)` (the log port, as on arduino-esp32). `configure()`, `onRxData()`, `onTxComplete()`, `writeDirect()` / `readDirect()` and the rest are shared with Vendor (`CH32RVUsbDeviceBulkStream`) |
| `CH32RVUsbDeviceHidKeyboard` | A keyboard. `write()`, `tapKey()`, `tapUsage()`, `pressUsage()`, `releaseAll()`, `setLayout()`, `ledState()`, `enableNkro()` |
| `CH32RVUsbDeviceHidMouse` | A mouse. `move()`, `wheel()`, `click()`, `press()` / `release()` |
| `CH32RVUsbDeviceHidGamepad` | A gamepad (6 axes, a hat, 32 buttons). `send()`, `sendReport()` |
| `CH32RVUsbDeviceHidConsumerControl` | Media keys. `click(CH32RV_USB_DEVICE_CONSUMER_CONTROL_VOLUME_UP)` and so on |
| `CH32RVUsbDeviceHidSystemControl` | Power off, standby, waking the host |
| `CH32RVUsbDeviceHidVendor` | A vendor-defined HID (data without a driver). `sendInput()`, `onOutputReport()`, `onFeatureReport()`, `setFeatureReport()`, `setUsage()`, `droppedReports()` (reports dropped because the next came before the callback took one). Reports up to 63 bytes on the full-speed-only series, 511 / 1023 bytes on the HS / SS series |
| `CH32RVUsbDeviceHidCustom` | A HID with your own report descriptor |
| `CH32RVUsbDeviceMidi` | USB MIDI (up to 16 cables). `noteOn(channel, note, velocity, cable)`, `readPacket()`, `configure(CH32RVUsbMidiConfig)` (queue sizes, how events are taken and sent), `onPacket()` |
| `CH32RVUsbDeviceVendor` | Vendor-defined bulk transfers (`Print`). `read()`, `peek()` (this core's own), `write()`, `flush()`, `configure()`, `waitWritable()`, `onRx()`, `onControlRequest()`, `sendControlResponse()`, `writeDirect()`, `onDirectTxComplete()`, `readDirect()`, `onDirectRxComplete()`, `cancelDirectTx()`, `cancelDirectRx()`, `onTxComplete()`, `onRxData()`, `setInterfaceProtocol()` / `interfaceSubclass()` / `interfaceProtocol()`. WebUSB and Windows' WinUSB are on while this class is there |
| `CH32RVUsbDeviceMsc` | A USB drive. `begin(blocks, size)`, `onRead()` / `onWrite()`, `mediaPresent(bool)` (a medium put in while running is reported to the host as changed; without an argument it reads the state), `isWritable()`, `vendorID()` and so on. Each object is one logical unit (as arduino-esp32's USBMSC): declare two for LUN 0 and 1 on one interface (`lun()`; 8 at most). `setSense(key, asc, ascq)` inside a failing `onRead()` / `onWrite()` sets the sense the host reads for it (default 03/11/00, 03/0C/00) |
| `CH32RVUsbDeviceMscRamDisk` / `CH32RVUsbDeviceMscFatRamDisk` | Blocks in RAM / a FAT12 volume in RAM. `attach(msc)`, `addTextFile()`, `readFile()`, `onEject()` |
| `CH32RVUsbDeviceMscStorage` | The disk type MSC reads. A disk of your own derives from it with `read()` / `write()` (and `startStop()`, and `deliver()` for notifications from `deliverEvents()`), handed over with `msc.setStorage(&disk)` |
| `CH32RVUsbDeviceMscBlockStorage` | Shows an FS library `fs::BlockDevice` (RAM, SD, eMMC) as the MSC medium (`#include <CH32RVUsbDeviceMscBlock.h>`). `attach(msc)`, `onEject()`. Only one of the PC and the sketch has the volume at a time |
| `CH32RVUsbDeviceCcid` | A smart card reader. `insertCard(atr)`, `removeCard()`, `onApdu()`, `onEscape()`, `onPower()`. `messageBytes` 0, the default, is 271 bytes or the chosen controller's bulk OUT packet (512 on USBHS, 1024 on USBSS), whichever is larger |
| `CH32RVUsbDeviceMscFirmwareDisk` | A drive to copy a firmware onto (EspUsbDeviceMscFirmwareDisk): `.uf2` in any order, `.bin` in order. `begin()`, `attach(msc)`, `uf2FamilyId()`, `addTextFile()`, `onProgress()` / `onComplete()` / `onError()` / `onEject()`, `restartWhenComplete()` |
| `CH32RVUsbDeviceMscSdCard` | An SPI SD card as the MSC's medium. `begin(cs, SPI)`, `attach(msc)` (`#include <CH32RVUsbDeviceMscSdCard.h>`) |
| `CH32RVUsbDeviceNet` | A USB network adapter (CDC-NCM). `onFrame()`, `sendFrame()`, `macAddress()`, `linkUp()`, `configure()` (NTB sizes and buffer counts), `stats()`, `receiveGate()` / `resumeReceive()` for receive flow control. The IP layer: above; `networkInterface()` is its Network `NetworkUsbNcm` (nullptr before `beginNetwork()` or the like) |
| `CH32RVUsbAudioFunction` | Audio (UAC1 / UAC2). `addPlaybackStream()` / `addCaptureStream()`, `addFormat()` (up to 8 rates of one shape), `read()` / `write()`, mute and volume, `pollEvent()`. A full playback ring drops the oldest frames unless `playbackOverflowPolicy` says otherwise. The capture side's `availableForWrite()` is this library's addition |
| `CH32RVUsbDeviceVideo` | A camera (UVC). `setFormat()`, `setFrameSize()`, `sendFrame()`, `onCommit()`. `onFillPayload()` / `sendGeneratedFrame()` (making the frame without holding it) are this library's additions |
| `CH32RVUsbDeviceDfu` | DFU download (EspUsbDeviceDfu in Download mode): takes `dfu-util -a Firmware -D` while running, checks the image and restarts into it. No endpoint. `configure()`, `onProgress()` / `onComplete()` / `onError()`, `restartWhenComplete()`, `downloading()`, `state()` / `status()` (the bState / bStatus the host reads) |
| `CH32RVUsbDeviceDfuRuntime` | An update entry through DFU_DETACH; the next mode depends on the series. **Included by default** (`config.dfuRuntime = false` leaves it out); declare it to decide the transition in `onDetach()`. Its interface name, "CH32RV", marks a ch32rv upload port in discovery. `inDfuMode()` is true in the DFU mode after DFU_DETACH |

Every default string and ID (VID/PID, manufacturer, product, interface names,
MSC inquiry, FAT volume label of `format()`) is changed at run time - `CH32RVUsbDeviceConfig`,
`setName()`, `vendorID()` and the like - not from `build_opt.h`. Nothing is limited
at build time either: descriptors are produced as the host reads them.

All HID classes of a device share one HID interface, as in EspUsbDevice: one
class alone stays as it is (a keyboard or mouse alone is a boot device), two or
more are told apart by report ID. A `CH32RVUsbDeviceHidCustom` there keeps the
report IDs its descriptor declares (the same ID as another class's makes
`begin()` fail with `ReportIdConflict`), and one without IDs is given an unused one, which
`sendReport()` uses when its `reportId` is 0. A class given `enableOwnInterface()` before
`begin()` (EspUsbDevice's name) has a HID interface of its own instead: its own
report descriptor without a report ID and its own endpoints (a keyboard or
mouse there is a boot device beside the merged ones). Up to 4 HID interfaces;
an own interface comes after the functions declared before it, and
`sendHidReport(instance, ...)` / `hidReportDescriptor(instance)` take the HID
interfaces in the device's order.
HID's interrupt endpoints poll every 1 ms at every speed (EspUsbDevice's
default: bInterval 1 at full speed, 4 at high speed and SuperSpeed). At high
speed and SuperSpeed a class can ask otherwise with `setHighSpeedInterval(b)`
before `begin()` (EspUsbDevice's name): 2^(b-1) x 125 us for b 1-16, 0 for the
default; a shared interface takes the smallest of its classes' values (the
default for a class that set none). Several HID devices on one high-speed root
port can run a host out of periodic bandwidth; a longer interval reserves less.

### Headers and the types in the functions

`<CH32RVUsbDevice.h>` includes every class's header (`CH32RVUsbDeviceCdcSerial.h`, `CH32RVUsbDeviceHid.h`,
`CH32RVUsbDeviceMidi.h`, `CH32RVUsbDeviceVendor.h`, `CH32RVUsbDeviceBulkStream.h`, `CH32RVUsbDeviceMsc.h`,
`CH32RVUsbDeviceCcid.h`, `CH32RVUsbDeviceNet.h`, `CH32RVUsbDeviceVideo.h`, `CH32RVUsbDeviceAudio.h`,
`CH32RVUsbDeviceDfu.h`, `CH32RVUsbDeviceDfuRuntime.h`); include it, not those. The types the functions take and
return are public too:

| Type | Where |
|---|---|
| `CH32RVUsbBusEvent` | `onBusEvent()`: `Reset`, `Configured`, `Unconfigured`, `Suspended`, `Resumed` |
| `CH32RVUsbDeviceControlRequestInfo` | `onAnyControlRequest()` (EspUsbDeviceControlRequestInfo) |
| `CH32RVUsbDeviceHidClass` | The base of the HID classes (`enableOwnInterface()`, `setHighSpeedInterval()`) |
| `CH32RVUsbDeviceVendorControlRequest` | Vendor's `onControlRequest()` and `sendControlResponse()`: the data to send for an IN request, the buffer to receive into (`wLength` or more) for an OUT one, whose data is there at stages DATA and ACK |
| `CH32RVUsbNetConfig`, `CH32RVUsbNetStats` | Net's `configure()` / `configuration()`, `stats()` |
| `CH32RVUsbDfuConfig`, `CH32RVUsbDfuStatus` | Dfu's `configure()` / `configuration()`, `status()` and `onError()` (the DFU bStatus codes) |
| `CH32RVUsbDeviceVideoFormat`, `CH32RVUsbVideoTransport`, `CH32RVUsbDeviceVideoCommit` | Video's `setFormat()` / `format()` (`Mjpeg`, `Yuy2`), the configuration's `transport` (`Isochronous`, `Bulk`), `onCommit()` / `commit()` |
| `CH32RVUsbAudioConfig`, `CH32RVUsbAudioOverflowPolicy` | Audio's `configure()` / `configuration()`; `playbackOverflowPolicy` (`DropOldest`, `DropNewest`) |
| `CH32RVUsbAudioPlaybackStream`, `CH32RVUsbAudioCaptureStream` | What `addPlaybackStream()` / `addCaptureStream()` return |
| `CH32RVUsbAudioFormat`, `CH32RVUsbAudioProtocol`, `CH32RVUsbAudioDirection` | `addFormat()` / `currentFormat()`, `protocol()` (`Uac1`, `Uac2`), the entity ids by direction |
| `CH32RVUsbAudioEvent`, `CH32RVUsbAudioEventType`, `CH32RVUsbAudioEventTarget` | `pollEvent()`: sample rate, mute, volume and stream state changes, and which stream |
| `CH32RVUsbAudioStreamStats`, `CH32RVUsbAudioVolumeRange` | A stream's `stats()`, `getVolumeRange()` (1/256 dB) |

### More receivers of an event: `add*Listener()`

For a library that wants an event without taking the sketch's `on*()` slot,
listeners as CH32RVUsbHost has them (this library's addition: EspUsbDevice has
none):

```cpp
CH32RVUsbDeviceListenerId id = SerialUSB.addLineStateListener([this](const CH32RVUsbDeviceCdcLineState &s) { take(s); });
// ...
USBDevice.removeListener(id);
```

| Function | Event |
|---|---|
| `CH32RVUsbDevice::addBusEventListener()` / `addControlRequestListener()` | `onBusEvent()` / `onAnyControlRequest()`'s |
| `CH32RVUsbDeviceCdcSerial::addLineStateListener()` / `addLineCodingListener()` | `onLineState()` / `onLineCoding()`'s, that port's |
| `CH32RVUsbDeviceHidKeyboard::addOutputReportListener()` / `addProtocolListener()` | `onOutputReport()` / `onProtocol()`'s |
| `CH32RVUsbDeviceHidVendor::addOutputReportListener()` / `addFeatureReportListener()` | `onOutputReport()` / `onFeatureReport()`'s |
| `CH32RVUsbDeviceMidi::addPacketListener()` | `onPacket()`'s |
| `CH32RVUsbDevice::removeListener(id)` | Takes one out, of any object (false for an id not in use) |

- Each listener gets every event after the `on*()` callback, in the order
  added, from `deliverEvents()` as `on*()` does; the event is valid only during
  the call. At most `CH32RV_USB_DEVICE_MAX_LISTENERS_PER_EVENT` (4) of an event
  kind, counted over all objects of the class: 0 when full or the callback is
  empty. `on*()` keeps working, also set again afterwards.
- A MIDI packet listener counts as `onPacket()` for `CH32RVUsbMidiRxMode::Callback`,
  and a vendor HID listener makes the class hold reports for `deliverEvents()`
  as its `on*()` does.
- Cost: 4 bytes or none in a sketch that never adds one (the
  delivery code is not touched). The first listener of an event adds its table:
  about 460 bytes of flash and 170 of RAM on X035 (another event's table, with
  `removeListener()`, about 480 and 160 more).

## Writing a class of your own

An interface the provided classes do not cover can be added by deriving from `CH32RVUsbDeviceFunction`
(EspUsbDevice v3 takes the descriptors only and keeps transfers internal; here a class does transfers and control
requests too). The provided classes are written the same way.

```cpp
#include <CH32RVUsbDevice.h>
#include <string.h>

static bool beacon_descriptor(const CH32RVUsbDeviceFunction &self, CH32RVUsbDescriptorWriter &w, uint8_t itf,
                              uint8_t *ep, uint8_t str, CH32RVUsbSpeed speed);
// descriptor, interfaces, how many of the class a device takes, config field naming it, WinUSB
static const CH32RVUsbFunctionType beacon_type = {beacon_descriptor, 1, 1, nullptr, 0};

class Beacon : public CH32RVUsbDeviceFunction {
public:
    Beacon() : CH32RVUsbDeviceFunction(USBDevice, beacon_type, "Beacon") {}
    uint8_t ep = 0;                       // set by the descriptor writer

    bool send(const char *text)
    {
        const uint8_t in = (uint8_t)(0x80 | ep);
        if (!_open || device().transferBusy(in)) {
            return false;
        }
        const size_t n = strlen(text) < sizeof _buf ? strlen(text) : sizeof _buf;
        memcpy(_buf, text, n);
        return device().transfer(in, _buf, (uint16_t)n);   // _buf stays ours until usbTransferred()
    }

protected:
    void usbReset() override { _open = false; }
    void usbConfigured(CH32RVUsbSpeed) override { _open = true; }

private:
    bool _open = false;
    char _buf[64];
};

static bool beacon_descriptor(const CH32RVUsbDeviceFunction &self, CH32RVUsbDescriptorWriter &w, uint8_t itf,
                              uint8_t *ep, uint8_t str, CH32RVUsbSpeed speed)
{
    Beacon &b = const_cast<Beacon &>(static_cast<const Beacon &>(self));
    b.ep = (*ep)++;
    const uint16_t mps = speed == CH32RVUsbSpeed::Super ? 1024 : speed == CH32RVUsbSpeed::High ? 512 : 64;
    const uint8_t interface[] = {9, 4, itf, 0, 1, 0xFF, 0, 0, str};   // vendor class, one endpoint
    const uint8_t endpoint[] = {7, 5, (uint8_t)(0x80 | b.ep), 0x02, (uint8_t)mps, (uint8_t)(mps >> 8), 0};   // bulk IN
    w.bytes(interface, sizeof interface);
    w.bytes(endpoint, sizeof endpoint);
    return true;
}
```

- **`CH32RVUsbFunctionType`** (one constant): the descriptor writer, the number of interfaces, how many of the class
  one device takes, the `CH32RVUsbDeviceConfig` field that overrides its name (nullptr for none), and WinUSB (1 the
  compatible ID alone, 2 with the device's DeviceInterfaceGUIDs too, 3 with the DFU runtime's,
  `CH32RV_USB_DFU_RUNTIME_GUID`).
- **The descriptor writer** writes the same bytes every time it is asked. Interface numbers start at `itf`, endpoint
  numbers are taken from `*ep` (advancing it), and `speed` gives the form (bulk 64 / 512 / 1024). Write with the
  `CH32RVUsbDescriptorWriter`'s `bytes()` / `put()` and `u8()` / `u16()` / `u24()` / `u32()`; for a periodic
  SuperSpeed endpoint call `superSpeedBurst()` before it. Settings that cannot be laid out return
  `self.refuseSettings()` (`begin()` fails with `InvalidArgument`).
- **Hooks** (protected virtuals, run by the stack from `loop()` / `delay()`, never from the interrupt):
  `usbReset()` (a reset, `end()` or unconfiguring: buffers in flight are free again), `usbConfigured(speed)`,
  `usbControl(stage, setup)` (class and vendor requests: in the Setup stage answer with `device().controlIn()` /
  `controlOut()` / `controlStatus()` and return true, or false to stall; `controlInGenerated()` makes a long answer as
  it goes out; `controlActualBytes()` counts the data stage), `usbSetInterface()`, `usbTransferred(address, length)`,
  `usbHaltCleared()`, `usbPoll()`. The sketch's callbacks run from the function given to `deliverWith()`, inside
  `deliverEvents()`.
- **Transfers**: `device().transfer(address, buffer, length)` (bit 7 for IN; the buffer stays untouched until
  `usbTransferred()`; on a halted endpoint it waits until the host clears the halt), `transferBusy()`, `abort()`, `stall()` / `stalled()`, `speed()`.
- `interfaceNumber()`, `interfaceName()` (the name the host sees), `winusb()` and `instance()` say where it is.

## Examples

| Example | What it is |
|---|---|
| Serial, SerialMulti | CDC. SerialMulti has two |
| Keyboard, KeyboardNKRO, Mouse, KeyboardMouse, MediaKeys, Gamepad | HID. **They send input by themselves once started** (as EspUsbDevice's do) |
| VendorHID, CustomHID | A vendor HID / your own report descriptor |
| MIDI, MIDIController, MIDIInterface | MIDI. MIDIInterface converts between UART MIDI and USB MIDI |
| USBVendor | Vendor bulk with WebUSB and vendor requests |
| MSC, MSCFatRamDisk | A RAM disk / a FAT RAM disk (cut to 8-10 KB for the X035's RAM) |
| CompositeHidCdcMsc | Keyboard + CDC + MSC in one device |
| SmartCardReader | A CCID card reader |
| MSCSdCard | An SD card as a USB drive |
| AudioSpeaker, AudioMicrophone, AudioHeadset | Audio (16-32 kHz, for the X035's 64 B/ms) |
| VideoCamera | A camera sending 80x60 colour bars |
| UsbNetworkPing | Answers ARP and ping over the USB network (this library's own) |
| SerialUSBEcho, CustomDevice, DfuRuntime | This library's own: `SerialUSB` alone, the settings and their failures, the upload entry alone |

The [complete example index](examples/README.md) gives the hardware, operation,
expected output, the constants to change and the limits of each sketch. The
examples taken from EspUsbDevice differ too: disks sized for CH32's RAM, audio
sample rates, video without a frame buffer.

## Composite configuration and runtime

Pass the same `device` to each function's constructor, and call `device.begin(config)` once after configuring
them. Declaration order affects interface/endpoint allocation. Multiple HID
functions share one HID interface with report IDs, except those given
`enableOwnInterface()`. Several MSC objects are the logical units of one MSC
interface. Default DFU uses no endpoint.

| Configuration | Endpoint-number usage |
|---|---|
| Keyboard | One for HID |
| CDC | Two: notification and duplex data |
| Two CDC ports | Four |
| Keyboard + CDC + MSC | One + two + one = four |

Controllers differ in IN/OUT resources, packet memory and ISO limits. Do not
apply ESP32-specific endpoint counts to CH32. `OutOfEndpoints` and
`TooManyInstances` indicate different resource limits; see the
[controller table](../../docs/guide/usb.md#controller-and-speed).

`begin()` returning true means the stack started; `ready()` means the host
configured the device; a CDC port's `connected()` means DTR is set. In a long
loop of your own, call `device.task()` to keep the stack running.

## Checking each class from the host

| Class | Host-side check |
|---|---|
| CDC | Serial terminal with DTR; baud is not bus speed |
| HID | Input window or raw report viewer; distinguish ID from payload |
| MIDI | MIDI monitor/synthesizer; API channels are zero-based |
| MSC | [MSC](examples/MSC/README.md) for raw blocks, [MSCFatRamDisk](examples/MSCFatRamDisk/README.md) for files, [MSCFileSystem](examples/MSCFileSystem/README.md) for a volume the sketch also mounts (FS library) |
| Vendor | libusb/WinUSB/WebUSB application, not a serial terminal |
| CCID | PC/SC ATR and APDU; device responses include SW1/SW2 |
| Audio | Playback/recording with the advertised PCM format |
| Video | UVC viewer supporting the resolution, YUY2 and transport |
| NCM | A NIC and static IP; IP handled by the sketch (raw frames) or the Network library (`beginNetwork()`) |

A callback's receive buffer is not yours to keep: copy what is needed later,
and do not rely on long waits or re-entry inside device callbacks. `loop()` and
`delay()` move USB along, and notification callbacks arrive in
`deliverEvents()`. Ignoring the length `write()` returns for audio or video can
lose data.

### Example-specific limits

- The HID examples that type and click by themselves send characters, clicks and volume changes once connected; have a test target ready.
- [MIDIController](examples/MIDIController/README.md) maps 12-bit readings while the core defaults to 10 bits; its README explains how to use the full CC range.
- AudioSpeaker only counts what it receives, AudioMicrophone generates a tone, and AudioHeadset loops USB back. None drives a real codec.
- VideoCamera generates an 80×60 test pattern per payload. With ISO on X035, lower the frame rate too.
- UsbNetworkPing is for experiments with small, ordinary ARP/ICMP packets: no DHCP, web serving or general IP parser.

## Support

See the [USB support table](../../docs/guide/usb.md#support) for implemented controllers, exact-part exceptions, pins and clocks.

## Uploading

CDC 1200-bps touch and DFU_DETACH provide update entry points. The destination and programming method depend on the series; follow the [USB upload guide](../../docs/guide/usb.md#writing).
`onDetach()` makes an immediate transition decision and does not wait for notification delivery through `deliverEvents()`. Returning false stalls the DFU_DETACH request, so the host sees it fail. Once accepted, the device leaves whatever follows - `end()`, a bus reset, SET_CONFIGURATION 0 (`end()` then does not return). The request's wValue and the descriptor's wDetachTimeOut (1000 ms) are not used: the device detaches itself (WILL_DETACH). EspUsbDevice v3 keeps the same contract.
