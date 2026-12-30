# Troubleshooting

[日本語](troubleshooting.ja.md)

This page goes from a symptom to its cause and its cure. Find the nearest entry in the tables, then follow its link.

## Find it by symptom

### The build stops

| What you see | Cause and cure |
|---|---|
| `will not fit in region 'FLASH'`, `Sketch too big` | Not enough flash. Check that Part Number is the part you have, then [make the sketch smaller](small-sketch.md) |
| `will not fit in region 'RAM'` | Too many global variables. Shrink the large arrays. [Memory and capacity](memory.md) |
| `no LED_BUILTIN on this board` | Generic boards do not know the LED's pin. Put a line like `#define LED_BUILTIN PC1` at the top of the sketch |
| `use of undeclared identifier` with a pin's or a function's name | A pin or a feature this series does not have. [Support and limits by series](../reference/support-status.md) |
| A sketch that builds on another core does not build here | [Moving from another environment](moving-from-other-cores.md) |

### The port is missing or does not open

| Symptom | Cause and cure |
|---|---|
| On Linux, no WCH-Link, OEP probe or USB bootloader | The [udev rules](#on-linux-a-wch-link-or-oep-probe-is-not-listed-or-cannot-be-opened) are missing |
| The port of a board that ran USB is gone | A sketch without USB was written. Enter with BOOT again ([below](#uploading-over-usb-entered-with-the-boot-download-key-but-the-upload-fails)) |
| `arduino-cli upload` stops with `Error getting port metadata: port not found` for a port that is connected | arduino-cli looks for ports for one second by default; with many probes, or on a busy PC, that is too short. Add `--discovery-timeout 10s` |
| With `--discovery-timeout`, `arduino-cli`'s `upload` or `monitor` starts only after waiting that long | On a PC with more than ten ports, arduino-cli can lose ports while it asks Arduino's server about their USB IDs. `arduino-cli config set network.cloud_api.skip_board_detection_calls true` stops the questions |
| The UIAPduino does not appear | It appears only while its bootloader runs. [Uploading to the UIAPduino](uiapduino-hid-upload.md) |

### The upload stops

The upload tool (ch32rv) tells what kind of failure it was by its exit code, near the end of the IDE's output.

| Exit code | Meaning | Check first |
|---|---|---|
| 10, 11 | No probe or board found, or it cannot be opened | The USB connection, permissions on Linux |
| 13 | Something else is using it | Close the Serial Monitor or the debugger; wait for another upload to end |
| 14 | More than one candidate | Choose the port, or connect only one |
| 15 | No password, or a wrong one | ArduinoOTA's password |
| 20, 22 | The chip does not answer | Power, GND, the SWDIO / SWCLK (SWIO) wires. Whether the chip holds [a sketch that uses the debug pads](#after-the-debug-pads-were-released-the-probe-cannot-connect) |
| 21 | The chip is read-protected | [Remove it and upload](#the-upload-stops-with-errortarget-protected-exit-21) |
| 23 | The wrong board or port: the chip does not match the part chosen | [When the part chosen is not the chip](upload-routes.md#when-the-chip-is-not-the-part-chosen) |
| 24 | That way of uploading cannot do it | If a full erase is chosen, set it to Disabled. [Upload routes](upload-routes.md) |
| 30, 40 | The transfer broke, or the read-back differs | Shorten the wires; upload again |
| 50 | Written, but the sketch does not start | [It stops, or keeps resetting](#it-stops-or-keeps-resetting) |

### It runs, but not as it should

| Symptom | Cause and cure |
|---|---|
| Nothing, or garbage, in the Serial Monitor | [When it does not come out](debug-output.md#when-the-text-does-not-come) |
| It stops, or resets by itself | [Below](#it-stops-or-keeps-resetting) |
| `printf()` prints `%.2f` as `%.2f` | [printf and floating point](printf-float.md) |
| A pin does nothing | Is it shared with debugging, reset, USB or the crystal? [Pins to check before using them](pins-and-peripherals.md#pins-to-check-before-use) |
| A PWM frequency changed when another pin was set | They share a timer. [Who gets which timer](pins-and-peripherals.md#sharing-the-timers) |
| An I2C device is not found | Pull-up resistors, power, SDA and SCL swapped. The example [I2CScanner](../../libraries/Wire/examples/I2CScanner/README.md) looks for its address |
| `millis()` runs late | Interrupts are held off for long, or a pin ended a sleep. [Sleep and time](low-power-and-time.md) |
| A callback is never called | `loop()` never returns. [Common mistakes](sketch-guide.md#common-mistakes) |
| USB is not recognized, or drops | [USB's own table](usb.md#when-something-is-wrong) |
| The network does not come up | [The network's own table](networking.md#when-it-does-not-work) |

## The upload stops with `error[target-protected]` (exit 21)

The chip is read-protected. Some boards ship protected (PPVision CH32X035).

- Set Tools > Remove Read Protection Before Sketch Upload to Enabled (`remove`) and upload again.
- Removing the protection erases all of the code flash (what `Preferences` and `CH32RV_FLASH_STORE` saved, too).
- Set it back to Disabled afterwards, so another protected board is not erased by accident.

More in [Upload routes](upload-routes.md#removing-read-protection-remove-read-protection-before-sketch-upload).

## Uploading over USB: entered with the BOOT (DOWNLOAD) key, but the upload fails

- **While in BOOT, the sketch's `ch32rv-app://` port is gone.** The sketch stopped and the bootloader took over, so choose the
  bootloader's port (`ch32rv-isp://`, or UIAPduino's `ch32rv-hid://`), or `ch32rv-bootloader://WAIT_FOR_BOOT`, which is
  always in the list.
- **The USB bootloader built into the chip goes back to the sketch after about 10 seconds.** Entered first with BOOT, it may
  leave again while the sketch builds. Choosing `WAIT_FOR_BOOT`, pressing Upload, and entering with BOOT once it waits is the
  sure way (it waits 60 seconds).
- **From the second upload on, BOOT is not needed.** If the sketch you wrote runs USB (`SerialUSB` and the like), choose its
  `ch32rv-app://` port or its serial port. The series that can do this are in the table in [Upload routes](upload-routes.md#from-the-second-time).

## On Linux, a WCH-Link or OEP probe is not listed or cannot be opened

The udev rules are not installed. Install them once ([Getting started](getting-started.md#permissions-on-linux)).

```sh
~/.arduino15/packages/ch32-riscv-ug/tools/ch32rv/<version>/ch32rv doctor --emit-udev | sudo tee /etc/udev/rules.d/60-ch32rv.rules
sudo udevadm control --reload-rules && sudo udevadm trigger
```

## It stops, or keeps resetting

These steps, in order, narrow it down.

1. **Print the reason for the reset.** Show `CH32RV.getResetReasonName()` at the top of `setup()`.

   ```cpp
   #include <CH32RV.h>

   void setup() {
     Serial.begin(115200);
     Serial.print("reset: ");
     Serial.println(CH32RV.getResetReasonName());
   }

   void loop() {}
   ```

   | Reason | Where to look |
   |---|---|
   | `panic` | The stack overflowed (with Stack Check on). Go to 2 |
   | `watchdog` | Too long between `CH32RV.wdtFeed()` calls. [The watchdog](low-power-and-time.md#the-watchdog) |
   | `poweron`, untouched | The supply dips. Check the voltage when a motor or LEDs come on, and what the USB port can give |

2. **Watch the stack.** Set Tools > Stack Check to Reset on overflow and upload again. An overflow then resets the chip, and the reason is `panic`.
   Move large arrays from local variables to `static`, or raise Stack Size ([where the stack meets the heap](sketch-guide.md#6-the-boundary-between-stack-and-heap)).
3. **Have failures explained.** With Tools > Core Debug Level at Error or above, the core and the libraries print what failed to `Serial` ([Logging](logging.md)).
4. **See where it stopped.** With a probe, stop the sketch in the [debugger](debugger.md) and see which function it is in. A sketch that reads or writes
   an invalid address stops there.

If it does not run from power-on, check the clock too. With Clock Source at `crystal`, the board needs a crystal of the right frequency
([Clock Source](board-menus.md#clock-source-clocksrc)).

If a CH32H415 / H416 / H417 runs after an upload or a reset but not when its power comes back, run `ch32rv recover`. If it says
`boot-area-empty`, the bootloader the chip came with is erased. This chip starts there at power-on (some H41x chips start in the
sketch instead), so it runs only after a reset through a probe (`ch32rv reset`). To put the bootloader back, read it from another CH32H415 / H416 / H417 that has it, then
write it to the chip without it:

```sh
ch32rv read --range 0x1fff0000+0x2c00 -o boot.bin    # the chip that has it
ch32rv flash boot.bin --at 0x1fff0000                # the chip without it
```

ch32rv only fills an erased area here: if anything else is there, it refuses and writes nothing.

## After the debug pads were released, the probe cannot connect

A sketch that calls `CH32RV.releaseDebugPins()` uses the debug pads (X035's PC18 / PC19, V003's PD1 and so on) as ordinary
pads until the next reset, so a WCH-Link or OEP probe cannot connect.

- A chip that can be written over USB (X035 and others): write through the `ch32rv-app://` port or the serial port. Unless
  the sketch that releases the pads runs a USB device, the next upload can only go through the board's BOOT / DOWNLOAD key.
- A chip without a USB upload (V00x and others): power it off and on, and write while it waits at start. Building risky
  sketches with `-DCH32RV_BOOT_HOLD_MS=1000` lets the probe catch the chip right after reset ([waiting at start](upload-routes.md#trying-images-that-may-lock-out-the-debugger-boot-hold)).
- If it still cannot be caught, use `ch32rv recover`. Without arguments it diagnoses what is happening and suggests a way;
  `--method auto` runs it (`power-off`, which erases with the WCH-LinkE's power cut, or `nrst` with an OEP probe wired to
  NRST). The code flash is erased.

See "The debug pads" in [the CH32RV README](../../libraries/CH32RV/README.md).

## UIAPduino Pro Micro CH32V003

- **Every upload needs RESET.** The factory bootloader stays only after a reset by the RESET pin. How to enter it, and how to
  do without: [Uploading to the UIAPduino Pro Micro CH32V003 V1.4](uiapduino-hid-upload.md).
- **Once entered by RESET, every reset goes back to the bootloader.** The mark of that reset stays in the chip. Powering off and on clears it.
- **A long write through a probe fails midway.** It happens while the board's USB D- is low. Unplug USB from the PC and upload.
