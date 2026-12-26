# Using USB (device, host, PD)

[日本語](usb.ja.md)

The chip's USB can do three things: turn the board into a peripheral of a PC, connect USB devices to the board, and take a
voltage from a USB-C charger. Each is its own library.

| What you want | Library | First example | Examples and preparation |
|---|---|---|---|
| Make the board a USB device of a PC (serial, keyboard, mouse, MIDI, USB drive, network, audio, camera and more) | [CH32RVUsbDevice](../../libraries/CH32RVUsbDevice/README.md) | [SerialUSBEcho](../../libraries/CH32RVUsbDevice/examples/SerialUSBEcho/README.md) | [Device examples](../../libraries/CH32RVUsbDevice/examples/README.md) |
| Connect USB devices to the board (keyboard, USB serial, USB drive, MIDI, card reader and more) | [CH32RVUsbHost](../../libraries/CH32RVUsbHost/README.md) | [DeviceInfo](../../libraries/CH32RVUsbHost/examples/DeviceInfo/README.md) | [Host examples](../../libraries/CH32RVUsbHost/examples/README.md) |
| Ask a USB-C charger for a voltage, or supply one | [CH32RVUsbPd](../../libraries/CH32RVUsbPd/README.md) | [ListProfiles](../../libraries/CH32RVUsbPd/examples/ListProfiles/README.md) | [PD examples](../../libraries/CH32RVUsbPd/examples/README.md) |

`Serial` is the serial port on the UART pins, not USB. The USB serial port is `SerialUSB`.

The V00x and M007 have no USB, but can be a low-speed USB device (serial and HID) with GPIO alone, through
[CH32RVSoftUsbDevice](../../libraries/CH32RVSoftUsbDevice/README.md) (an experimental library).

## The first sketch

Connected to a PC, a USB serial port appears and returns every character sent to it.

```cpp
#include <CH32RVUsbDevice.h>

void setup() {
  SerialUSB.begin();
}

void loop() {
  while (SerialUSB.available()) {
    SerialUSB.write(SerialUSB.read());
  }
}
```

- The first upload goes through a probe or the chip's bootloader. After that, some series take the next upload from the USB port chosen in the IDE ([Writing](#writing)).
- If no port appears, look at [When begin() fails](#when-begin-fails), and check that the connector belongs to the port you chose. Nothing appears on a charge-only cable.

Declare a class to add another function, such as a keyboard.

```cpp
#include <CH32RVUsbDevice.h>

CH32RVUsbDeviceHidKeyboard keyboard(USBDevice);

void setup() {
  SerialUSB.begin();          // a composite device: a serial port and a keyboard
}

void loop() {
  if (SerialUSB.available()) {
    SerialUSB.read();
    keyboard.write("Hello\n");
  }
}
```

## Support

### Ports by series

"Value" is what goes into `config.controller`. Bold is the port used when nothing is set (`Auto`).

| Series | Port (value) | D+ / D− | Speed | Host |
|---|---|---|---|---|
| V103 | **`FullSpeed`** | PA12 / PA11 | Full | yes |
| V203, V208 | **`FullSpeed`** | PB7 / PB6 | Full | yes |
| 〃 | `Usbd` | PA12 / PA11 | Full | − |
| V203F6P6, G6U6, F8U6 | **`Usbd`** | PA12 / PA11 | Full | − |
| V303 | **`FullSpeed`** | PA12 / PA11 | Full | yes |
| V305, V307, V317 | **`FullSpeed`** | PA12 / PA11 | Full | yes |
| 〃 | `HighSpeed` | PB7 / PB6 | High | yes |
| V205 | **`FullSpeed`** | PA12 / PA11 | Full | yes |
| 〃 | `HighSpeed` | PB6 / PB7 | High | yes |
| V407, V467 | **`HighSpeed`** | PA12 / PA11 | High | yes |
| 〃 | `HighSpeed2` | PB7 / PB6 | High | yes |
| X033, X035 | **`FullSpeed`** | PC17 / PC16 | Full | X035 R8T6, C8T6, G8U6 and G8R6 only |
| X305, X315 | **`HighSpeed`** | PD7 / PD6 | High | yes |
| X315 | `SuperSpeed` | its own pins | Super | − |
| L103, M103 | **`FullSpeed`** | PA12 / PA11 | Full | yes |
| M030 | **`FullSpeed`** | PB0 / PB1 | Full | yes |
| H415 | **`FullSpeed`** | PA12 / PA11 | Full | yes |
| H416, H417 | **`SuperSpeed`** | its own pins | Super | yes |
| 〃 | `FullSpeed` | PA12 / PA11 | Full | yes |
| H415, H416, H417 | `HighSpeed` | PB8 / PB9 | High | yes |

- Full is 12 Mbps, High 480 Mbps and Super 5 Gbps. A High port also works with a Full partner. A Super port works with a USB 3 partner only.
- **`Auto` is a fixed port per series; it does not look at which connector is plugged in.** If the board's connector is wired to another port, set `config.controller`.
- V203F8P6 has no `Usbd` port.
- Small packages do not bring out every port. Check the part's pins with [PinCapabilities](../../libraries/CH32RV/examples/02.GPIO/PinCapabilities/README.md) or in the datasheet.
- V002 to V007 and M007 have no USB.

```cpp
CH32RVUsbDeviceConfig config;
config.controller = CH32RVUsbController::HighSpeed;
config.product = "My device";
if (!USBDevice.begin(config)) {
  Serial.println(USBDevice.lastErrorName());
}
SerialUSB.begin();
```

### Crystal and clock

| Port | What it needs |
|---|---|
| Full (except H41x), `Usbd` | Works without a crystal. If communication is unstable on anything but X035 / X033, set [Clock Source](board-menus.md#clock-source-clocksrc) to `crystal` |
| `HighSpeed` (X305 / X315 as a device) | Works without a crystal |
| `HighSpeed` (the other series, and X305 / X315 as a host) | A crystal. With one other than 8 MHz on V305 / V307 / V317, set its frequency in `config.hseHz` |
| `SuperSpeed` | A crystal (25 MHz on H416 / H417, 20 MHz on X315) |
| Every port of H41x | A 25 MHz crystal |

USB does not work at a CPU Clock whose menu label says "no USB". On V208 and V203RB no clock serves USB and Ethernet at the same time ([CPU Clock](board-menus.md#cpu-clock-clock)).

### Sharing with other functions

- **H41x `HighSpeed` uses the debug pins (PB8 / PB9).** After `begin()`, a probe cannot connect until the next reset.
- **`Usbd` on V203 / V208 shares its memory with CAN.** Use one or the other.
- One port cannot be a device and a host at once. The `begin()` that comes second returns false.

### Series with PD

| Series | CC1 / CC2 |
|---|---|
| X035 | PC14 / PC15 |
| L103, M103 | PB6 / PB7 |
| V205 | PA0 / PA1 (chips whose lot number has 0 as its fifth digit have no PD) |
| X305, X315 | PD4 / PD5 |
| M030 | PA0 / PA1 |
| H415, H416, H417 | PB3 / PB4 |

X033 has no CC pins, so PD is not available there.

### Controller and speed

The port and the speed set how much goes out at a time.

| Port | Bulk | Isochronous (audio, camera) | Endpoint numbers |
|---|---|---|---|
| Full | 64 bytes | 64 bytes / 1 ms | 1–7 |
| `Usbd` | 64 bytes | 64 bytes / 1 ms (all endpoints share 512 bytes of memory) | 1–7 |
| `HighSpeed` | 512 bytes | 1024 bytes / 125 µs | 1–7 (1–15 on V305 / V307 / V317) |
| `SuperSpeed` | 1024 bytes | up to 48 KB / 125 µs | 1–7 |

- On Full, audio goes up to 32 kHz mono or 16 kHz stereo at 16 bits. Use a `HighSpeed` port for 48 kHz stereo.
- `USBDevice.maxPacketSize()` gives the size on the port in use.

### When begin() fails

When `begin()` returns false, `USBDevice.lastErrorName()` gives the reason.

| Value | Meaning and what to do |
|---|---|
| `Unsupported` | This series has no USB device |
| `PortUnavailable` | This part does not have the port you asked for, or the crystal it needs is not running |
| `TooManyInstances` | More of one class than its limit ([Combining classes](#combining-classes)) |
| `OutOfEndpoints` | Not enough endpoints. Use fewer classes |
| `ReportIdConflict` | Two HID classes use the same report ID |
| `DescriptorTooLarge` | A class's descriptor cannot be built (an invalid HID report descriptor, for example) |
| `InvalidArgument` | A setting is not valid (the form of `deviceInterfaceGuid`, for example) |
| `NotStarted`, `NotReady` | Something was sent before `begin()`, or before the PC finished recognizing the device |

`begin()` returning true does not mean the PC has recognized the device. `USBDevice.ready()` tells you that, and `SerialUSB.connected()` tells you that a program on the PC has opened the serial port.

## Combining classes

Classes declared before `begin()` all appear over one cable. Examples: [CompositeHidCdcMsc](../../libraries/CH32RVUsbDevice/examples/CompositeHidCdcMsc/README.md), [SerialMulti](../../libraries/CH32RVUsbDevice/examples/SerialMulti/README.md).

- Of one class you can have 4 CDC (serial) or MIDI, 2 vendor or video, 8 MSC (disks), and 1 of the others. No build-time setting is needed.
- HID classes such as keyboard and mouse share one endpoint, however many you declare.
- Classes you do not declare use no flash and no RAM.
- Each class's `configure()` changes its buffer sizes.

CDC takes two endpoint numbers, all HID classes together one, and MIDI, vendor and MSC one each.

## How the stack runs

USB work is done after `loop()` returns, inside `delay()`, and inside functions such as those of `SerialUSB`. There are no interrupts or tasks to set up.

- **Do not hold `loop()` for long.** Waiting without `delay()` also stops the replies to the PC. Call `USBDevice.task()` in the middle of long calculations.
- **Notification callbacks (`onRx()`, `onLineState()`, `onOutputReport()` and so on) run where you call `deliverEvents()`.** Call it in `loop()`.

```cpp
void loop() {
  deliverEvents();
}
```

- Only callbacks the PC is waiting on (MSC's `onRead()` / `onWrite()`, the card reader's `onApdu()` and so on) are called from inside the USB work. A long wait in them stops USB for that time.

See [How to structure a sketch](sketch-guide.md) for the whole pattern, and [SerialEvents](../../libraries/CH32RVUsbDevice/examples/SerialEvents/README.md) for an example.

## Writing

Once a USB sketch is running, some series take the next upload over the USB cable alone. In the Arduino IDE, choose the USB port and press Upload.

| Series | Upload over USB alone |
|---|---|
| X033, X035, X305, X315 | Yes. The sketch enters the chip's bootloader, which is then written to |
| H41x | Yes. The sketch rewrites its own flash |
| Others | Enter the chip's bootloader with a button (BOOT0), or use a probe |

- This entry (the DFU runtime) is added by itself to every sketch that starts the USB device. Opening the CDC port at 1200 baud and closing it also works.
- **After uploading a sketch that does not use USB, there is no way in over USB.** Use the button or a probe.
- To leave the entry out, use `config.dfuRuntime = false`, and `SerialUSB.setBootTouchEnabled(false)` for the 1200 baud one. To remove its code too, put `-DCH32RV_USB_NO_DEFAULT_DFU` in the sketch's `build_opt.h`.
- The DFU runtime's name (`CH32RV`) is how the upload tool finds sketches of this core. With another name, the board no longer shows up in the IDE's list.

The steps are in [Upload routes](upload-routes.md#uploading-over-usb-alone).

## Firmware update (DFU download, UF2 drive)

Your product's sketch can take a new version of itself over USB. The running sketch keeps working while it receives, what
arrived is checked, and the swap happens at the restart.

| Way | On the PC | Example |
|---|---|---|
| `CH32RVUsbDeviceDfu` | `dfu-util -a Firmware -D sketch.ino.bin` | [FirmwareDFU](../../libraries/CH32RVUsbDevice/examples/FirmwareDFU/README.md) |
| `CH32RVUsbDeviceMscFirmwareDisk` | Copy a `.uf2` or `.bin` onto the drive that appears | [FirmwareMSC](../../libraries/CH32RVUsbDevice/examples/FirmwareMSC/README.md) |
| The [Update](../../libraries/Update/README.md) library | The sketch carries it any way it likes (serial, network and so on) | [SerialUpdate](../../libraries/Update/examples/SerialUpdate/README.md) |

- **Keep the sketch to half the flash.** The new version is placed in the free space behind the running one. `Update.capacity()` tells how much fits. The [storage area](storage.md) set aside with `CH32RV_FLASH_STORE` survives an update.
- **What is checked:** nothing is missing, and the image has the form of a sketch of this core. A UF2 file's series is checked too.
- **What is not checked:** whether it is for this part, and who made it (there are no signatures). A file for another chip leaves the board unable to start. Put the part number in the names of the files you hand out.
- **If power is lost during the swap (about 1 second for 64 KB), the sketch is broken.** Write it again with a probe or the chip's bootloader. On V20x, V30x, V4x7 and H41x, turning [Remote Update](board-menus.md#remote-update-update) On makes an interrupted swap carry on at the next start, and lets you go back to the sketch before.
- `onProgress()`, `onComplete()` and `onError()` tell how it is going. To choose the moment of the restart yourself, use `restartWhenComplete(false)`.

### Using DFU

```sh
dfu-util -d 1209:0001 -a Firmware -D sketch.ino.bin
```

`-a Firmware` tells it apart from the upload entry (the DFU runtime). A sketch with `config.dfuRuntime = false` does not need it.

### Using the UF2 drive

```sh
python3 uf2conv.py -c -b 0x08000000 -f 0x699B62EC sketch.ino.bin -o sketch.uf2
```

`uf2conv.py` is from [microsoft/uf2](https://github.com/microsoft/uf2). Give `-f` the value of your series from the table below (the sketch can read it with `uf2FamilyId()`).

- A `.bin` can be copied as it is. Other files are ignored.
- 8 KB is a good size for the RAM given as `storage`, and 4 KB the least. On series with much flash, a small one also limits the size of the file.

| Series | UF2 family ID |
|---|---|
| V203, V208, V205, V303, V305, V307, V317 | `0x699B62EC` |
| V407, V467 | `0x7B8C32A7` |
| V103 | `0x5C1A4E6B` |
| L103, M103 | `0x2E97D0C3` |
| X033, X035 | `0x8F3B26A1` |
| X305, X315 | `0x46D8E15F` |
| M030 | `0xB2709C34` |
| H415, H416, H417 | `0xD5E3A87A` |

V203 to V317 share one value, so a mix-up among them is not caught.

## WebUSB and Windows

Windows opens a device with the vendor (bulk) class through WinUSB, with no driver to install. These settings let your own program find it.

| Setting | What it is |
|---|---|
| `config.deviceInterfaceGuid` | The GUID a Windows program looks for. Give each product its own (in the form `{8-4-4-4-12}`) |
| `config.webusbEnabled`, `config.webusbUrl` | Lets Chrome and other browsers open the device, and the page they offer when it is plugged in |
| `config.vid`, `config.pid` | For a product you hand out, use your own USB IDs |

Example: [USBVendor](../../libraries/CH32RVUsbDevice/examples/USBVendor/README.md)

## Suspend, and waking the PC

When the PC goes to sleep, `onBusEvent()` gets `Suspended`, and `Resumed` when it is back. `USBDevice.suspended()` tells the present state.

To wake the PC from the device:

1. Set `config.remoteWakeupSupported = true` before `begin()`.
2. If the PC allowed it (`remoteWakeupEnabled()`), call `USBDevice.remoteWakeup()` while suspended.

## Host (CH32RVUsbHost)

Connects USB devices to the board.

```cpp
#include <CH32RVUsbHost.h>

CH32RVUsbHost usb;
CH32RVUsbHostCdcSerial port(usb);       // a USB serial device as a Stream

void setup() {
  Serial.begin(115200);
  usb.onKeyboard([](const CH32RVUsbHostKeyboardEvent &e) {
    if (e.pressed && e.ascii) Serial.print((char)e.ascii);
  });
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

- **The board supplies the device's power (5 V on VBUS).** The chip has no switch for it. A USB-C connector also needs the host's resistors (Rp on CC).
- The ports that can be a host are those with "yes" in [Ports by series](#ports-by-series). Choose one that is not the default with `port` in `CH32RVUsbHostConfig`.
- One level of hub works. With `HighSpeed` on V305 / V307 / V317, slow devices (keyboards and so on) behind a High hub do not work.
- X035 F8U6, F7P6 and D8U6, X033, and V203 F6P6, G6U6 and F8U6 have no host; `begin()` gives `Unsupported`.

The devices that work and the limits are in the [CH32RVUsbHost README](../../libraries/CH32RVUsbHost/README.md).

## PD (CH32RVUsbPd)

Takes a fixed or PPS voltage from a USB-C PD charger (sink, `USBPD`). The board can also be a PD supply (source, `USBPDSource`).

```cpp
#include <CH32RVUsbPd.h>

void setup() {
  if (!USBPD.begin()) {
    return;
  }
  const uint32_t start = millis();
  while (!USBPD.ready()) {
    if (millis() - start >= 5000) {
      return;                       // no charger, or one without PD
    }
  }
  USBPD.request(9000);               // ask for 9 V; check the return value in a real sketch
}

void loop() { }                     // the core keeps the contract
```

**This request raises VBUS itself.** On a board made for 5 V, parts are destroyed. Before using it, check in the schematic that everything connected to VBUS and the 5V pin can take the voltage. The Seeed Studio XIAO CH32X035 cannot, and choosing that board makes the build fail.

- PD and a USB device work at the same time on one USB-C connector.
- A board used as a source must have Rd (5.1 kΩ) on CC removed. Sink and source do not run at the same time.
- Examples: [ListProfiles](../../libraries/CH32RVUsbPd/examples/ListProfiles/README.md) (the voltages a charger offers), [CycleVoltages](../../libraries/CH32RVUsbPd/examples/CycleVoltages/README.md) (switch with a button), [PowerSource](../../libraries/CH32RVUsbPd/examples/PowerSource/README.md) (be the supply)

## How much it takes

What is added to an empty sketch on X035, with the upload entry (the DFU runtime) included.

| Used | Flash | RAM |
|---|---|---|
| `SerialUSB` | 13.1 KB | 2.4 KB |
| One keyboard | 16.0 KB | 2.1 KB |
| Vendor (bulk) | 12.5 KB | 2.4 KB |
| MSC with an 8 KB RAM disk | 14.4 KB | 10.5 KB (the disk included) |
| Card reader (CCID) | 13.4 KB | 2.6 KB |
| Network (NCM, raw frames) | 13.4 KB | 5.9 KB |
| Audio (a 16 kHz mono microphone) | 18.4 KB | 2.8 KB |
| Camera (a generated picture) | 14.4 KB | 2.1 KB |

- From the second class on it takes much less, because the common part (about 10 KB) is shared.
- V203 without a part chosen (32 KB of flash) leaves little room. Choose the [Part Number](board-menus.md#part-number-part) to use all of the chip.

## Sending fast

`write()` puts one byte at a time into a buffer, which is too slow for High and Super.

- **`writeDirect()`** sends the sketch's own buffer. Do not change its contents until `onDirectTxComplete()` comes. Two buffers sent in turn keep the data flowing.
- **On Super, longer transfers are faster.** Bulk IN on an H417 gives about 160 MB/s at 16 KB a time and about 400 MB/s from 192 KB.
- **On H416 / H417, mark buffers for fast sending `CH32RV_DMA_MEM`, or take them from `malloc()`.** Others are copied elsewhere before they are sent.
- **Isochronous transfers (audio, camera) are not sent again when damaged on the wire.** Send data that must not have gaps over bulk.

## When something is wrong

| Symptom | Where to look |
|---|---|
| The PC notices nothing | What `begin()` returned, which port the connector belongs to, the CPU Clock label, a charge-only cable |
| The device comes and goes, or gives errors | Set Clock Source to `crystal`. On a board without one, put CPU Clock back to its default |
| Linux cannot open the port or the device | [Linux permissions](getting-started.md#permissions-on-linux) |
| The PC loses the device during `loop()` | Call `delay()` or `USBDevice.task()` inside long work |
| Uploading over USB stopped working | There is no way in over USB after a sketch without USB, or on a read-protected chip. [Upload routes](upload-routes.md) |

Other problems are in [Troubleshooting](troubleshooting.md).
