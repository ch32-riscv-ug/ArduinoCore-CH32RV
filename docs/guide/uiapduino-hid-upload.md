# Uploading to the UIAPduino Pro Micro CH32V003 V1.4

[日本語](uiapduino-hid-upload.ja.md)

A UIAPduino can be written with nothing but its USB cable. Its CH32V003 has no USB peripheral; the bootloader it ships with
speaks USB in software. Uploads work only while that bootloader runs, so the first thing to learn is how to get into it.
[Replacing the bootloader](#uploading-without-pressing-reset) does away with that step.

## Uploading from the IDE

1. Tools > Board: choose "UIAPduino Pro Micro CH32V003 V1.4".
2. Tools > Port: choose `ch32rv-bootloader://WAIT_FOR_BOOT`, and press Upload.
3. When the output says it is waiting, **hold the board's RESET, plug in USB, and let go of RESET at once**.
4. The upload starts as soon as the bootloader is found, and the sketch runs when it is done.

On Linux, install the [udev rules](getting-started.md#permissions-on-linux) once first.

If the bootloader does not come up:

- **Holding RESET down keeps you out.** The board cannot answer the PC meanwhile, and the PC gives up on it. Let go within a second of plugging in.
- **Pressing RESET with USB already plugged in may not work.** Unplug USB and start again from step 3.
- **About 0.5 s after RESET is released, the sketch starts if the PC has said nothing.** If a hub makes that too slow, plug straight into the PC.

If an upload fails part way, enter the bootloader again and run the same upload. Pages that already match are skipped, so it carries on from there.

## Uploading from the command line

With arduino-cli, give the same name as the port:

```sh
arduino-cli upload -b ch32-riscv-ug:ch32rv:UIAPDUINO_V003_V14 -p ch32rv-bootloader://WAIT_FOR_BOOT MySketch
```

A board already in its bootloader can be written with `ch32rv` directly:

```sh
ch32rv boot hid flash MySketch.ino.elf --usb-id 1209:b803
```

## Uploading without pressing RESET

With these two in place, pressing Upload in the IDE is all it takes.

1. **Replace the bootloader with this core's softreboot.** Upload the example
   [UIAPduinoProMicroBootloader](../../libraries/CH32RV/examples/08.Boards/UIAPduinoProMicro/UIAPduinoProMicroBootloader/README.md)
   once (entering the bootloader as above). Uploads work the way they did with the factory one, the RESET steps still work, and
   the original can be put back.
2. **Run USB in software from your sketch.** Calling [SerialSoftUSB](../../libraries/CH32RVSoftUsbDevice/README.md)'s
   `begin()` is enough.

Choose `ch32rv-hid://<USB location>` as the port. ch32rv asks the running sketch, the sketch goes to the bootloader, and the
upload follows. The Serial Monitor works on the same port.

While the board holds a sketch that does not run USB, such as a plain blink, the RESET steps are needed even with softreboot.

## USB while the sketch runs

The board ties D- to 3.3 V, so when a sketch without USB lets go of D-, the PC sees an "unrecognized USB device". This board's
definition drives PD4 low at start, which looks like nothing plugged in. The USB libraries set PD3 / PD4 up again when they
begin. A sketch with its own `initVariant()` has to decide PD4's first state there too.

## Uploading and repairing with a debug probe

When USB uploads no longer work, connect a WCH-LinkE or another probe:

| Probe | Board |
|---|---|
| SWIO | 11 (PD1) |
| GND | GND |
| NRST (if it has one) | 17 (PD7) |

Signals are 3.3 V. Choose the probe as the port and upload as usual. The bootloader has an area of its own (the BOOT area), so
uploading a sketch does not erase it.

- **A broken bootloader** is put back by uploading UIAPduinoProMicroBootloader through the probe, or with Tools > Burn Bootloader.
  When it merely does not show up on USB, check the cable and the steps above before deciding it is broken.
- **A sketch that uses PD1 as an ordinary pin** keeps probes out until a reset
  ([After releasing the debug pads](troubleshooting.md#after-the-debug-pads-were-released-the-probe-cannot-connect)). The UIAP
  core's `pinV32_DisconnectDebug(PD_1)` works on this board too.
- **Unplug USB while uploading through a probe.** A long write can fail part way while USB's D- is low.

## When the bootloader stays

| | Factory | softreboot |
|---|---|---|
| Reset by the RESET pin | Yes | Yes |
| The sketch asked for it | — | Yes |
| Power-on, a watchdog, `CH32RV.restart()` | — | — |

The mark of a RESET-pin reset stays in the chip until power is cut or a sketch clears it. That is why every reset after entering by RESET goes back to
the bootloader. A sketch that calls `CH32RV.getResetReason()` clears the mark.

The images compared, and how they are built: [bootloaders/uiapduino](../../bootloaders/uiapduino/README.md).
