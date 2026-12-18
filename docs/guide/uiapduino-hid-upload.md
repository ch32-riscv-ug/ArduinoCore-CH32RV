# HID upload for the UIAPduino Pro Micro CH32V003 V1.4

[日本語](uiapduino-hid-upload.ja.md)

The board's FQBN is `ch32-riscv-ug:ch32rv:UIAPDUINO_V003_V14`, and the bootloader's USB ID is `1209:b803`.

## Ordinary upload

1. Hold RESET while plugging into USB, and **release RESET as soon as it is plugged in**
2. When `1209:b803` appears, select the UIAPduino board and its port in the Arduino IDE
3. Run Upload

If you keep holding RESET, the bootloader is not entered and the application starts. If `1209:b803` does not appear, unplug
USB and start again from step 1. Pressing RESET while USB is plugged in does not enter the bootloader.

Why:

- The bootloader stays only when there is a record of a reset by the RESET pin (`RCC_RSTSCKR.PINRSTF`). Power-on alone does
  not set this flag, so RESET is pressed while plugging in.
- After RESET is released and the bootloader starts, it moves on to the application if no USB traffic comes from the host
  within a short time. In the source settings this is about 525 ms (`BOOTLOADER_TIMEOUT_PWR = 7`).
- This board has a fixed pull-up from D- to 3.3 V, so the host starts enumerating the moment it is plugged in. While RESET
  is held the board cannot answer, so if you keep holding it the host gives up enumerating and no traffic comes within the
  bootloader's wait time.

To write directly from the CLI:

```sh
ch32rv boot hid flash MySketch.ino.elf --usb-id 1209:b803
```

The IDE also passes the `.elf` the Arduino build produced (`.bin` can be written too). An image larger than the chip's
flash, and an ELF image linked with more RAM than the chip has, are refused before writing. After writing, the data is read
back and verified. On success the application starts, so it is normal for the HID device to disappear from USB.

## Writing without RESET (automatic upload)

The factory bootloader stays only after a reset by the RESET pin, so as shipped the steps above are needed every time. To
write with just the IDE's Upload, both of the following are needed.

1. **Update the bootloader to this core's one (softreboot).** Write the example
   [UIAPduinoProMicroBootloader](../../libraries/CH32RV/examples/08.Boards/UIAPduinoProMicro/UIAPduinoProMicroBootloader/README.md)
   once (using the ordinary steps above). With a debug probe, Tools > Burn Bootloader also installs it
   ([bootloaders/uiapduino](../../bootloaders/uiapduino/README.md)). The upload conventions (`1209:b803`, the HID reports) are
   the same as the factory one, and the RESET steps still work.
2. **The running sketch runs SerialSoftUSB or declares DFU runtime
   ([CH32RVSoftUsbDevice](../../libraries/CH32RVSoftUsbDevice/README.md)).** Select the `ch32rv-hid://<USB location>` port the
   IDE shows and press Upload: ch32rv asks the sketch (DFU_DETACH if it has DFU runtime, otherwise SerialSoftUSB's CMD `B`),
   the sketch does a software reset into the bootloader, the bootloader sees it and stays, and the upload goes ahead.

While a sketch that does not run USB is running (such as the blink in
[UIAPduinoProMicroBasic](../../libraries/CH32RV/examples/08.Boards/UIAPduinoProMicro/UIAPduinoProMicroBasic/README.md)), the
RESET steps are needed even with softreboot.

## How USB looks while the application runs

This board has a fixed pull-up on USB D-. When an application that does not use a USB stack releases D-, the host sees a
device that does not answer descriptor requests. The dedicated variant's `initVariant()` drives PD4 low as an output to
make it look disconnected.

USB libraries set up PD3 / PD4 themselves when they start. If a sketch defines its own `initVariant()`, that sketch is also
responsible for PD4's initial state.

## When the bootloader cannot be re-entered

The bootloader checks the record of an external reset (`RCC_RSTSCKR.PINRSTF`) and the boot condition. Once the application
has cleared the reset flags, a software reset alone cannot keep the bootloader in. Use the RESET pin and then do the boot
entry.

On a fixture with an OEP probe wired to SWIO/RESET, the helper in `oep_client.v1.uiapduino` can be used.

```python
from oep_client.v1 import link, riscv, core, uiapduino

host = link.open_host("<probe-port>")
host.open()
wire = riscv.Wire(host, "oep.wire.swio")
gpio = core.find(host, "oep.fixture.gpio")

uiapduino.enter_bootloader(host, wire, gpio, <reset-gpio>)
```

SWIO is the UIAPduino's PD1, RESET is PD7, and the logic level is 3.3 V. Share GND, and make sure no other probe holds the
same SWIO.

## Recovery principles

- Do not overwrite the bootloader area just because HID is not visible
- First isolate the cable, USB enumeration, RESET and the SWIO response
- Treat user-flash recovery and bootloader recovery as separate operations
- Removing read protection may erase the user flash, so do not do it without a backup
- A failure capture contains the firmware contents, so check it before sharing

If an HID transfer fails part way, you can enter the bootloader again and run the same command again. Each page is compared
first, and pages that already match are not rewritten.

```sh
ch32rv --capture hid-failure.ndjson \
  boot hid flash MySketch.ino.elf --usb-id 1209:b803
```

The dedicated variant also provides `pinV32_DisconnectDebug(PD_1)`, compatible with the original UIAP core. This call
disables SWIO until reset, so only applications that use PD1 as a GPIO call it explicitly.
