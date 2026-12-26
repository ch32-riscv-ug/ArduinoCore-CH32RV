# Upload routes

[日本語](upload-routes.ja.md)

The ways to write a sketch to a chip, the pins to connect and the upload settings. For your first upload, read [Getting started](getting-started.md) first.

- [Which way to upload](#which-way-to-upload)
- [Debug lines](#debug-lines)
- [Uploading over USB alone](#uploading-over-usb-alone)
- [Uploading over the network (ArduinoOTA)](#uploading-over-the-network-arduinoota)
- [Replacing the sketch from an SD card or over Serial (Update)](#replacing-the-sketch-from-an-sd-card-or-over-serial-update)
- [Erasing what was there (Erase All Flash Before Sketch Upload)](#erasing-what-was-there-erase-all-flash-before-sketch-upload)
- [Removing read protection (Remove Read Protection Before Sketch Upload)](#removing-read-protection-remove-read-protection-before-sketch-upload)
- [When the chip is not the part chosen](#when-the-chip-is-not-the-part-chosen)
- [Trying images that may lock out the debugger (boot hold)](#trying-images-that-may-lock-out-the-debugger-boot-hold)

## Which way to upload

| Way | Chips | Port to choose | Good for |
|---|---|---|---|
| **WCH-LinkE** | All | `wchlink://...` | The one to start with. It rewrites a broken sketch too, and also does the serial port and the debugger |
| WCH-Link (the first one) | All but V002 to V007 and M007 | `wchlink://...` | If you already have it |
| OEP probe | All | `oep://...` | Several chips on one probe, use from another PC |
| **USB alone** | Chips with USB, and CH32V003 / V006 boards with a USB bootloader installed | `ch32rv-app://...`, `ch32rv-isp://...`, `ch32rv-hid://...` | Uploading without a probe |
| Network | A board running a sketch with ArduinoOTA | `ch32rv-ota://...` | Devices out of reach |

With any of them, pressing Upload in the Arduino IDE does everything up to the reset and the start. No programmer has to be chosen for an upload (the debugger uses that setting). There is no upload through a UART bootloader.

## Debug lines

Connect a WCH-Link, WCH-LinkE or OEP probe to these pins and GND.

| Series | SWDIO | SWCLK |
|---|---|---|
| CH32V002 / V003 / V004 | PD1 | Not needed |
| CH32V005 / V006 / V007, CH32M007 | PD1 | Not needed (PB3 to use two wires) |
| CH32V103, V203 / V205 / V208, V303 / V305 / V307 / V317, V407 / V467, X305 / X315, L103 / M103 | PA13 | PA14 |
| CH32X033 / X035 | PC18 | PC19 |
| CH32M030 | PA3 | PA2 |
| CH32H415 / H416 / H417 | PB9 | PB8 |

- The first WCH-Link (without the E) has no one-wire mode and cannot write V002 to V004. If a CH32V103 does not start after an upload, update the WCH-Link's firmware to 2.12 or later.
- While a sketch uses these pins for something else, or the chip is in deep sleep, no probe can connect. How to get back is in [Troubleshooting](troubleshooting.md#after-the-debug-pads-were-released-the-probe-cannot-connect).

## Uploading over USB alone

### The first time

Put the chip in its bootloader, then upload. How to do that depends on the chip and the board.

| Chip, board | How |
|---|---|
| CH32X033 / X035 | Power it up with PC17 (USB D+) pulled to 3.3 V. On a board with a BOOT or DOWNLOAD key, hold it while plugging in USB |
| Seeed Studio XIAO CH32X035 | Disconnect the battery and hold B (BOOT) while plugging in USB. The factory TinyUF2 is erased |
| CH32X305 / X315 | With the factory settings, plugging in USB is enough |
| CH32V103, V203 / V208, V303 / V305 / V307 / V317, L103 / M103 | Reset it with BOOT0 High and BOOT1 (PB2) Low |
| UIAPduino Pro Micro CH32V003 V1.4 | Hold RESET while plugging in USB and release it at once ([how](uiapduino-hid-upload.md)) |
| WeAct CH32V003F4U6 / CH32V006F8U6 CoreBoard | [Install a bootloader](../../bootloaders/README.md) with a probe first. After that, just plug in USB |

Write CH32V205, V407 / V467, M030 and H415 / H416 / H417 with a probe the first time.

Then:

1. Choose `ch32rv-bootloader://WAIT_FOR_BOOT` under Tools > Port and press Upload.
2. When the build is done and it starts waiting, put the board in its bootloader as in the table, within 60 seconds. The one that appears is written (if two or more appear, nothing is written).

The bootloader inside the chip goes back to the sketch after about 10 seconds without an upload, so this order works better than entering it beforehand.

You can also enter the bootloader first and choose the `ch32rv-isp://...` or `ch32rv-hid://...` port that appears. Such a port stands for a position on the PC's USB: plugged in elsewhere, the board gets another one.

### From the second time

If the sketch on the board runs USB (`SerialUSB.begin()` and the like), no button is needed. Choose `ch32rv-app://...` with the board's name, or the board's serial port (`COM6`, `/dev/ttyACM0`), and press Upload: the sketch is stopped, the bootloader entered and the new sketch written.

| Chip | Upload without a button |
|---|---|
| X033 / X035, X305 / X315 | Yes |
| H415 / H416 / H417 | Yes (the sketch takes the upload itself; only the first one needs a probe) |
| CH32V003 / V006 with a sketch that runs `SerialSoftUSB` or the like | Yes (the UIAPduino needs its [bootloader updated](uiapduino-hid-upload.md)) |
| V103, V203 / V208, V303 / V305 / V307 / V317, L103 / M103 | No. Use BOOT0 every time |
| V205, V407 / V467, M030 | No. Use a probe |

After a sketch that does not run USB, the next upload needs the button again. How to give a sketch a USB port is in [Using USB](usb.md).

## Uploading over the network (ArduinoOTA)

A sketch that runs [ArduinoOTA](../../libraries/ArduinoOTA/README.md) can be replaced from a PC on the same LAN. The first time, write that sketch another way.

- The board shows up in the Arduino IDE and arduino-cli as a `ch32rv-ota://<address>` port. Upload to it: the board takes the new sketch, checks it, restarts and puts it in place.
- If the sketch sets a password, the IDE asks for it when uploading. With arduino-cli it is `--upload-field password=<password>`.
- Put ArduinoOTA in the new sketch too, or this port will not appear again.
- The serial monitor does not work on this port.
- How large a sketch may be, and going back to the previous sketch when the new one fails, are in [Remote Update in Board menus](board-menus.md#remote-update-update) and [Update](../../libraries/Update/README.md).

## Replacing the sketch from an SD card or over Serial (Update)

A sketch that uses the [Update](../../libraries/Update/README.md) library can replace itself with a `.bin` it received any way it likes. The examples are [SdUpdate](../../libraries/Update/examples/SdUpdate/README.md) (a file on an SD card), [SerialUpdate](../../libraries/Update/examples/SerialUpdate/README.md) (Serial) and [HttpUpdate](../../libraries/Update/examples/HttpUpdate/README.md) (a web server).

- The file to hand over is the `.ino.bin` that Sketch > Export Compiled Binary makes.
- **A file built for another chip cannot be told apart.** Installing one leaves the board unable to start, and it has to be written again with a probe or the like.

## Erasing what was there (Erase All Flash Before Sketch Upload)

| Entry | What it does |
|---|---|
| Disabled (default) | Erases and writes only where the sketch goes and keeps the rest, including what Preferences and `CH32RV_FLASH_STORE` keep |
| Enabled | Erases all of the chip's flash first, saved data too |

- It works with probes and with the bootloader inside the chip. The HID bootloaders of the UIAPduino and WeAct boards and H41x's upload over USB cannot erase everything: with Enabled the upload is refused (exit code 24).
- With Remote Update on, Disabled also leaves the copy of the previous sketch in flash, but it is not used (the next update overwrites it).
- Changing it does not build the sketch again.

## Removing read protection (Remove Read Protection Before Sketch Upload)

If the chip is read-protected, the upload stops with this error (exit code 21). Some boards leave the factory protected (the PPVision CH32X035, for one).

```
ch32rv: error[target-protected]: the chip (CH32X035G8U6) is read-protected: code flash cannot be written while it is
```

**Set Tools > Remove Read Protection Before Sketch Upload to Enabled and upload again.**

| Entry | What it does |
|---|---|
| Disabled (default) | Stops before writing if the chip is protected |
| Enabled (erases all flash) | If the chip is protected, removes the protection and writes. **Removing it erases all of the flash**, saved data too. If it is not protected, it does nothing |

Set it back to Disabled afterwards, so that another protected board is not erased by accident.

It differs by route:

- **The bootloader inside the chip (USB):** the BOOT key is used twice.
  1. Enter the bootloader with the BOOT key and press Upload. The protection is removed, the chip resets, and it says `read protection is off; ... put the chip in its bootloader again now`.
  2. Within 60 seconds, enter the bootloader with the BOOT key once more. The upload goes on.
- **HID bootloaders such as the UIAPduino's:** they cannot remove the protection. Run `ch32rv recover --method unprotect` with a probe.
- **H41x's upload over USB:** a protected chip does not run the sketch, so it cannot be used. Upload with a probe.

## When the chip is not the part chosen

Before writing, the part you chose is compared with the chip.

| The chip | What happens |
|---|---|
| Another series | Nothing is written (exit code 23) |
| The same series, with less flash or RAM than the part chosen | The same |
| A CH32V203RBT6 where another V203 was chosen, or the other way round | The same |
| Another part of the same series with enough flash and RAM | Written, with a warning (`chip-part-differs`) |

A sketch written with that warning runs with the pins and sizes of the part chosen; pins the chip does not have do nothing. The warning goes away when Part Number names the chip.

## Trying images that may lock out the debugger (boot hold)

Some sketches keep a probe from connecting once they run: ones that switch the clock themselves, or use the debug pins for something else. Build them with `CH32RV_BOOT_HOLD_MS` while you try them.

```sh
arduino-cli compile --fqbn ch32-riscv-ug:ch32rv:CH32L103:part=CH32L103C8T6,clock=96 \
  --build-property "build.extra_flags=-DCH32RV_BOOT_HOLD_MS=1000" <sketch>
```

- At every reset the chip waits that long before it touches clocks or pins, so a probe can connect and write again.
- The wait can be longer than you ask for (on CH32L103, 1000 gives about 2 seconds).
- It delays the start, so leave it out of a finished sketch. Without it neither size nor start changes.
- An RP2350 OEP probe cannot connect to a CH32L103 running at 72 / 96 MHz. Use this wait, or a WCH-LinkE.

What the ELF and the `.bin` say about the chip they are built for, and how each route is implemented, are in [How the upload routes work](../dev/upload-internals.md).
