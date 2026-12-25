# Upload routes

[日本語](upload-routes.ja.md)

Which routes can write to each series and product board, and how each enters write mode. The upload tool is the bundled
`ch32rv` only ([ADR-0008](../adr/0008-upload-strategy.md)). For how IDE ports map to routes and how discovery is
designed, see §3 of [Development workflow including OEP](../dev/oep-workflow.md).

## Routes

| Route | What you need | Done with just the IDE's Upload | Manual board action | Enter write mode from the app | ch32rv | This core |
|---|---|---|---|---|---|---|
| WCH-Link / WCH-LinkE | External probe, debug lines | ○ writing, reset and checking that it starts | Not needed | Not needed (the debug module stops the CPU) | Implemented | Wired (`serial`, `wchlink://`) |
| OEP probe | OEP probe, debug lines | ○ written with ch32rv's RAM loader | Not needed | Not needed | Implemented | Wired (`oep://`, the probe's serial port) |
| HID bootloader (UIAPduino's `1209:b803`, rv003usb's `1209:b003`) | USB only | The UIAPduino factory one is entered by hand. The softreboot and rv003usb ones are automatic from sketches that run software USB | UIAPduino factory one: needed (hold RESET while plugging into USB, release at once) | UIAPduino factory one: not possible (it checks for an external reset). softreboot and rv003usb ones: possible (SerialSoftUSB's CMD `B`, or DFU_DETACH to `CH32RVSoftUsbDevice`'s DFU runtime) | Implemented (`boot hid flash`, CH32V003 / V006) | Wired (`ch32rv-hid://`) |
| Factory USB ISP (`4348:55e0`), series entered with the BOOT0 pin | USB | Entered by hand | Needed: BOOT0 (BOOT0 / BOOT1 on V103) | Not possible (BOOT0 is a pin) | Implemented (`isp flash`; bootloaders of V103, V20x, V30x, L103) | Wired (the `ch32rv-isp://` port) |
| Factory USB ISP, X033 / X035 | USB | ○ automatic from a running app | Needed the first time: power up with PC17 (USB D+) High | Possible: `CH32RVUsbDevice`'s DFU_DETACH or a 1200 bps touch → set boot mode → software reset | Implemented | Wired (the `ch32rv-app://` and `ch32rv-isp://` ports; `--entry auto`) |
| Factory USB ISP, X305 / X315 | USB | ○ automatic from a running app | Not needed (by the option bytes' default it boots from the BOOT area at power-up; below) | Possible: the same steps as X033 / X035 | Implemented (`isp flash`) | Wired (same recipe) |
| Factory UART ISP | USB-UART adapter | — | — | Through the app on V00x, BOOT pins on others | Not implemented | Not implemented ([list of unimplemented features](../reference/unimplemented.md)) |
| DFU (the app's DFU runtime, CH32H41x) | USB only | ○ entered with DFU_DETACH to the running app | Not needed | Possible (the DFU runtime is included by default) | Implemented (`boot dfu flash` / `boot dfu info`) | Wired (CH32H41x's `ch32rv-app://` port, platform.txt's ch32rv_dfu) |
| Network (the sketch's ArduinoOTA) | A network such as Ethernet, and a sketch running ArduinoOTA | ○ select the network port and upload | Not needed | Possible (the sketch receives the image and installs it at a restart) | Implemented (`ota list` / `ota flash`) | Wired (the `ch32rv-ota://` port, platform.txt's ch32rv_ota) |
| Own bootloader (UF2 / UART) | Depends on the board | — | — | — | `boot uf2` / `boot uart` are reserved only | Not implemented ([list of unimplemented features](../reference/unimplemented.md)) |

Even on the debug-line routes, a connection is not possible if the app has turned SWIO into a GPIO
(`pinV32_DisconnectDebug()`) or during deep sleep. Recovery then is the LinkE's power-off erase, or `recover --method nrst`
on an OEP port with NRST wired. Routes that can enter write mode automatically from the app are the factory USB ISP of series
with USB (DFU_DETACH / 1200 bps touch), H41x's DFU, and the software-USB HID bootloader (SerialSoftUSB's CMD `B`, or
DFU_DETACH). DFU_DETACH is received by the app's DFU runtime (named `CH32RV`). With software USB, the DFU runtime is included
only when declared. The differences between the HID bootloader images are in [USB bootloaders](../../bootloaders/README.md).

## Debug lines

CH32 debug lines come in two kinds: 1-wire SWIO (SDI) and 2-wire RVSWD. Depending on the series, one or both are supported.
The source is `crates/target/generated/debug_wiring.csv`, which ch32rv generates from ch32-device-data's
`index/debug_interfaces.csv`.

| Series | Supported lines | SWIO / SWDIO | SWCLK |
|---|---|---|---|
| CH32V002 / V003 / V004 | 1-wire only | PD1 | — |
| CH32V005 / V006 / V007, CH32M007 | Both | PD1 | PB3 |
| CH32M030 | Both | PA3 | PA2 |
| CH32V205, CH32V407 / V467, CH32X305 / X315 | Both | PA13 | PA14 |
| CH32V103, CH32V203 / V208, CH32V303 / V305 / V307 / V317, CH32L103 / M103 | 2-wire only | PA13 | PA14 |
| CH32X033 / X035 | 2-wire only | PC18 | PC19 |

How each probe handles the lines:

| Probe | Lines it can use | Line used on series that support both |
|---|---|---|
| WCH-Link (CH549, no E) | 2-wire only | 2-wire. Cannot connect to the 1-wire-only V002 / V003 / V004 |
| WCH-LinkE | 1-wire, 2-wire | The LinkE decides |
| OEP probe | `oep.wire.swio` / `oep.wire.rvswd` as declared by the probe | If both exist, SWIO for V00x / M007 and RVSWD for others |

To use 1-wire with OEP on a series that supports both other than V005 / V006 / V007 / M007 (M030, V205, V407 / V467,
X305 / X315), the probe side must offer only SWIO.

## Support by series

Legend: ○ = ch32rv writes it; Not possible = ch32rv refuses; — = not applicable.

| Series | WCH-Link / LinkE | OEP probe | HID | Entering the factory USB ISP | USB device |
|---|---|---|---|---|---|
| CH32V003 | ○ (LinkE required) | ○ (SWIO) | UIAPduino and WeAct boards | — | — |
| CH32V006 | ○ (ch32rv's loader) | ○ | WeAct board | — | — |
| CH32V002 / V004 | ○ (LinkE required) | ○ | — | — | — |
| CH32V005 / V007, CH32M007 | ○ | ○ | — | — | — |
| CH32V103 | ○ (CH549 Link, LinkE) | ○ | — | BOOT0 / BOOT1 | FS |
| CH32V203 / V208 | ○ | ○ | — | BOOT0 | FS |
| CH32V205 | ○ (ch32rv's loader) | ○ | — | Not investigated | FS / HS |
| CH32V303 / V305 / V307 / V317 | ○ | ○ | — | BOOT0 | FS |
| CH32L103 / M103 | ○ | ○ | — | BOOT0 | FS |
| CH32X033 / X035 | ○ | ○ | — | PC17 = High at power-up, or from the app | FS |
| CH32X305 / X315 | ○ (ch32rv's loader) | ○ | — | Boots from the BOOT area at power-up (below) | HS |
| CH32V407 / V467 | ○ | ○ | — | BOOT0 | HS |
| CH32M030 | ○ | ○ (128 B pages written with EVT's steps) | — | None | FS |
| CH32H415 / H416 / H417 | ○ | ○ | — | None (the app's DFU) | FS / HS / SS |

| Product board | Standard route | Other routes |
|---|---|---|
| UIAPduino Pro Micro CH32V003 V1.4 | HID bootloader. Hold RESET while plugging into USB and release at once. To write automatically, update the bootloader to softreboot and run SerialSoftUSB in the sketch ([HID upload for the UIAPduino Pro Micro CH32V003 V1.4](uiapduino-hid-upload.md)) | LinkE / OEP probe on PD1 = SWIO |
| WeAct CH32V003F4U6 / CH32V006F8U6 CoreBoard | HID bootloader (rv003usb, 1209:b003). Install it first by writing the board's example `<board>Bootloader` with a probe. Automatic from sketches that run software USB ([WeActCH32V006F8U6Basic](../../libraries/CH32RV/examples/08.Boards/WeActCH32V006F8U6/WeActCH32V006F8U6Basic/README.md)) | LinkE / OEP probe on PD1 = SWIO |
| Seeed Studio XIAO CH32X035 | Factory USB ISP. The first time, plug the USB in while holding B (BOOT), with no battery connected. Automatic from sketches that run USB. The TinyUF2 it comes with is erased ([SeeedXIAOCH32X035Basic](../../libraries/CH32RV/examples/08.Boards/SeeedXIAOCH32X035/SeeedXIAOCH32X035Basic/README.md)) | LinkE / OEP probe on the back's test points SWDIO (PC18) and SWCLK (PC19) |

- With firmware 2.11 on the first WCH-Link (CH549), the target may not start after writing a CH32V103R8T6. Use firmware
  2.12 or later.
- The "USB device" column is whether the hardware has it. This core's USB device support is in
  [Using USB (device, host, PD)](usb.md).

## Erasing everything before writing (Erase All Flash Before Sketch Upload)

Chosen under Tools → Erase All Flash Before Sketch Upload (the same name and values as arduino-esp32). The pages holding the
sketch are rewritten either way.

| Item | Passed to ch32rv | Behaviour |
|---|---|---|
| Disabled (default) | Nothing (ch32rv's default `--erase keep-store`) | Erases and writes only the pages holding the sketch and keeps the rest, including the end reserved with `CH32RV_FLASH_STORE`. With WCH-Link and OEP, ch32rv saves it and writes it back ([saving to flash](flash-store.md)) |
| Enabled | `--erase chip` | Erases the whole chip first. Works with WCH-Link, OEP and the factory ISP |

A build with Tools → Remote Update On writes the loader and the sketch. With Disabled, the receiving area, the sketch kept before and the records at the end of the flash stay, but they do not belong to the sketch just written and are not used (the next update overwrites them). With Enabled they are erased too.

- The value is an upload setting (`upload.erase_args`), so switching it does not trigger a rebuild.
- H41x's DFU route cannot erase the whole chip. With Enabled, ch32rv refuses to write (exit 24).
- When writing to a `ch32rv-hid://` port (the standard route of the UIAPduino and WeAct boards), the HID bootloader cannot
  erase everything, so with Enabled ch32rv refuses to write (exit 24). On the same board, it works when writing with a
  debug probe.

## Removing read protection before writing (Remove Read Protection Before Sketch Upload)

A chip with read protection (RDPR) cannot be written as it is. ch32rv detects the protection before writing, stops, and
prints the following error (exit 21). The wording differs a little by route, but all contain `error[target-protected]` and
`read-protected`, with the part number (and, for the factory ISP, the bootloader version) in parentheses.

```
ch32rv: error[target-protected]: the chip (CH32X035G8U6) is read-protected: code flash cannot be written while it is
ch32rv: error[target-protected]: the chip (CH32X035G8U6, bootloader 2.60) is read-protected: its bootloader does not write code flash while it is
```

**When this error appears, set Tools → Remove Read Protection Before Sketch Upload to Enabled and write again.** Some
boards ship with protection set (for example PPVision's CH32X035). On such boards the first write always gives this error.

| Item | Passed to ch32rv | Behaviour |
|---|---|---|
| Disabled (default) | Nothing | If protection is set, stops before writing (exit 21) |
| Enabled (erases all flash) | `--unprotect` | If protection is set, removes it and then writes. Removing it erases all of code flash (including what `CH32RV_FLASH_STORE` saved). Does nothing if protection is not set |

- Choosing it in the menu counts as consent, so no confirmation is shown. Removing protection also erases contents someone
  may not want read, so the default is Disabled. Setting it back to Disabled after writing keeps you from erasing another
  protected board by accident.
- By route: WCH-Link and OEP (debug lines) and the factory ISP remove the protection and then write. H41x's DFU route does
  nothing (the bootloader does not run while protected). The UIAPduino HID bootloader cannot remove protection and stops
  with instructions on how to remove it. In that case, run `ch32rv recover --method unprotect` with a debug probe such as a
  WCH-Link (code flash is erased).
- With the factory ISP of X035 and the like, a bootloader entered with the BOOT key appears on USB even while protected,
  but writing does not change the contents. Routes that enter the bootloader from a running sketch's USB or over debug lines
  do not work while protected, because the bootloader does not run. For the first write to a protected board, enter with
  the BOOT key and write with Enabled.
- When the factory ISP removes protection, the setting takes effect from the chip's next reset. So the **BOOT key is used
  twice**.
  1. Enter the bootloader with the BOOT key and press Upload. ch32rv removes the protection, resets the chip, and prompts
     "read protection is off; ... put the chip in its bootloader again now (hold BOOT and reset it ...)".
  2. When the prompt appears, hold the BOOT key again and reset (or unplug and replug USB). ch32rv waits up to 60 seconds
     at the same USB location and writes to the bootloader that appears.
- It also works with Erase All Flash Before Sketch Upload Enabled at the same time.
- The value is an upload setting (`upload.unprotect_args`), so switching it does not trigger a rebuild.

## Trying images that may lock out the debugger (boot hold)

An image you write may not accept the debugger. For example, one that switches at once to a clock the probe cannot follow,
or one that uses the debug pins for something else. With such images, even connecting with NRST held may fail to stop
them, because the image runs first right after NRST is released.

Build the image you are trying with `CH32RV_BOOT_HOLD_MS`. At every power-up and reset, before switching the clock and
before touching pins, it waits that long at the reset clock. During that time a debugger can stop it and rewrite it.

```sh
arduino-cli compile --fqbn ch32-riscv-ug:ch32rv:CH32L103:part=CH32L103C8T6,clock=96 \
  --build-property "build.extra_flags=-DCH32RV_BOOT_HOLD_MS=1000" <sketch>
```

- It is not added by default. Without it, the code does not grow by a single byte.
- The wait is counted at the reset clock (HSI or slower), so it is longer than specified. On L103, 1000 ms comes to about
  2 seconds.
- Do not add it to product images. Startup is delayed by that much.

Example: a CH32L103 running at 72 / 96 MHz.

- The RP2350 version of the OEP probe cannot connect to this chip (it can at 8 / 48 MHz). When the connection fails the chip
  is reset, and an image without the wait goes back up to 96 MHz before the probe can stop it. `--connect-under-reset` does
  not get through either.
- An image with the wait can be rewritten with an ordinary `ch32rv flash` right after the failure (while it is reset and
  waiting).
- The WCH-LinkE and the P4X version of the OEP probe can connect at any of 96 / 72 / 48 MHz.

## Factory USB ISP on X033 / X035 / X305 / X315

X033 / X035 have no BOOT0 pin, but PC17 (USB D+) is the BOOT detection pin. If PC17 is High at power-up, the bootloader in
the BOOT area starts (CH32X035 datasheet V2.3, note 8 of the pin table). So with a button or jumper that pulls PC17 to
3.3 V through a resistor, even a blank chip or a board whose debug lines cannot be used can be written over USB from the
first time.

Example: the DOWNLOAD KEY (K1) of the WeAct CH32X035 CoreBoard V1.0 connects VDD33 to PC17 through 5.1 kΩ (R1)
(`Hardware/WeAct-CH32X035_CoreBoard_V10 SchDoc.pdf` in WeActStudio.CH32X035CoreBoard). The circuit enters the factory USB
ISP when you plug into USB with the DOWNLOAD KEY held.

On boards that use RVSWD's PC18 / PC19 for something else, such as I2C, this route becomes the normal way to write. In the
IDE, select the `ch32rv-isp://` port the bootloader presents and write. If the chip is not yet in the bootloader when you
press Upload, select `ch32rv-bootloader://WAIT_FOR_BOOT`, which is always in the list. Press Upload, then hold BOOT and
connect, and it writes to the one device that appears.

- It waits 60 seconds or more.
- If two or more appear, it stops.
- Probes are not candidates.
- The target is set by the chip. Chips with USB wait for the factory USB ISP. Chips without USB (V002–V007, M007) wait for
  the HID bootloader (UIAPduino's 1209:b803, rv003usb's 1209:b003).

**Which USB socket it writes to:** the port you choose sets where it writes.

| Port chosen | Writes to |
|---|---|
| `ch32rv-bootloader://WAIT_FOR_BOOT` | The one device that appears with BOOT after you press Upload, on any USB socket |
| `ch32rv-hid://<topology>` (UIAPduino's HID bootloader) | Only the bootloader currently on that USB socket (`<topology>` is the position of the PC's USB socket) |
| `ch32rv-isp://<topology>` (factory USB ISP) | Likewise, only the bootloader on that USB socket |

`ch32rv-hid://` and `ch32rv-isp://` set the port by the socket position, so plugging the board into another socket gives
another port. To write wherever it is plugged in, or to enter BOOT after pressing Upload, choose `WAIT_FOR_BOOT`.

**The factory USB ISP returns to the app on a timeout.** If no write comes, it returns to the app after about 10 seconds
(X035). If you enter BOOT first, it may return before you press Upload in the IDE (including the build time). The reliable
way is to choose `WAIT_FOR_BOOT`, press Upload, and enter BOOT after ch32rv starts waiting.

**From the second time, BOOT is not needed.** If the written sketch runs USB with `CH32RVUsbDevice` (such as `SerialUSB`;
the DFU runtime is included by default), ch32rv's discovery presents a `ch32rv-app://<USB serial>` port (shown as
"<product name> <USB serial> (<serial port>)", for example "CH32X035F8U6 AFC6ABCD17D0BC3D (COM6)"). Select that port and
press Upload, and it enters the ISP with DFU_DETACH (or a 1200 bps touch) and writes ([Using USB (device, host, PD)](usb.md)).
Selecting the same device's CDC serial port (`COMx`, `/dev/ttyACM…`) works the same way (ch32rv recognises it as a CH32RV
sketch's serial port and writes with `isp flash --entry auto`). If no driver attaches to the sketch's DFU runtime on
Windows, it enters with a 1200 bps touch.

On X305 / X315, booting from the BOOT area at power-up (`START_MD`) and "USBFS download without key operation"
(`USBFSDLEN`) are enabled in the option byte defaults (CH32X315 reference manual). With these defaults, it is set to enter
the USB ISP without a button.

## Uploading over the network (ArduinoOTA)

A sketch that runs [ArduinoOTA](../../libraries/ArduinoOTA/README.md) can be replaced from a PC on the same LAN. The
first time, that sketch is written by another route.

- The Arduino IDE and arduino-cli show it as a `ch32rv-ota://<address>` port (ch32rv finds it with a UDP broadcast).
  Uploading to it makes ch32rv send the image; the board receives and checks it, restarts and installs it.
- When the sketch set a password, the IDE asks for it at the upload. With arduino-cli it is
  `--upload-field password=<password>`.
- ch32rv compares the chip the board answers with and the image's before sending ("When the chip is not the part
  chosen" below).
- If the uploaded sketch does not run ArduinoOTA too, the port does not appear again.
- The port has no serial monitor.
- The largest image, and going back to the sketch before with Tools > Remote Update On, are as
  [Update](../../libraries/Update/README.md) says.

## What the ELF says about its build (`.ch32rv.info`)

The sketch's ELF carries a section named `.ch32rv.info` that says what the image is built for. The section is not
loaded: it takes no flash and is not in the `.bin` or `.hex`. A tool that is handed the ELF can read it before it
writes, and refuse an image built for another chip.

It is ASCII lines of `name=value`, each ending in a newline. A name is lower-case letters, digits, `_` and `.`, and
comes once. The order of the lines is not fixed, and a reader skips the names it does not know. Numbers are decimal.
A line is left out on a board that has no such setting.

| Name | Value |
|---|---|
| `chip` | `<series>/<part>`, such as `CH32V307/CH32V307VCT6`; the part is `ANY` on a board with no part chosen |
| `core` | The core's version |
| `board` | The board's id in `boards.txt` |
| `fqbn` | The board and the menu entries the build named (an entry left at its default is not in it) |
| `f_cpu` | `F_CPU` in Hz |
| `flash`, `ram` | The sizes the image is linked for, in bytes |
| `flash_far` | The code flash past the zero-wait part, in bytes (0 where there is none) |
| `run` | `v5f` when the sketch runs on CH32H41x's V5F |
| `hse` | The crystal's frequency in Hz, when the clock source is the crystal |
| `vio18` | CH32H41x's VIO18 in mV, when the build sets it |
| `user.ramsplit`, `user.resetpin`, `user.iwdg` | `<value>/<mask>`: the bits of the USER option byte the image writes at boot when the chip's differ (Flash / RAM Split, Reset Pin, Watchdog Auto Start) |

To read it: `llvm-objcopy --dump-section .ch32rv.info=info.txt sketch.elf`.

## When the chip is not the part chosen

On the routes that tell the chip's part number, ch32rv compares the part chosen and the image with the chip before it
writes.

| The chip | What happens |
|---|---|
| Another series | Refused, nothing is written (exit 23) |
| The same series, with less flash or RAM than the part chosen | The same |
| A CH32V203 whose interrupt vectors are laid out differently (CH32V203RBT6 against the other parts) | The same |
| Another part of the same series, with at least the flash and RAM of the part chosen | Written, with a warning that names both parts (`chip-part-differs`) |

A sketch written with that warning runs with the pins and the sizes of the part chosen; a pin the chip lacks does
nothing. The warning goes away when the Part Number menu names the chip.

## The name an image carries (0x18 of the `.bin` / `.hex`)

A sketch's image says what it is built for in the 8 bytes at offset 0x18. They stay in the `.bin` and `.hex`, so a tool
handed one of those can tell an image for another chip before it writes, as it does from the ELF's `.ch32rv.info`.

- It is the part number without its leading `CH32`, eight characters (`V307VCT6`). On a board with no part chosen it is
  the series' four characters and four zero bytes (`V307`).
- The place is two reserved entries of the vector table (6 and 7), so the sketch does not grow. On CH32H41x the image
  starts with code, so a jump is put first and the name goes at the same 0x18 (32 bytes more, only in a build that
  runs the sketch on the V3F).
- Nothing on the chip reads it. A running sketch does not check the name of an image it is given: hand Update,
  HTTPUpdate, and USB UF2 or DFU an image built for this board.
- An image built with another tool has 0 or something else there. A tool takes what does not look like a name (one
  capital letter and three digits first) as an image that names nothing.

## Assumptions for adding routes that use USB

- To enter write mode from the app, the app must run USB with `CH32RVUsbDevice` ([Using USB (device, host, PD)](usb.md)).
- The factory USB ISP is WCH's own protocol, not the USB DFU class. Writing is handled by ch32rv's `isp`.

### Entering write mode from the app's USB

The USB DFU class (DFU 1.1) defines a DFU mode for writing and a run-time mode while the app runs, separately. A run-time
DFU interface can sit beside CDC on the app's USB, so the app can start as a CDC + DFU composite device. When the host sends
DFU_DETACH, the app switches to write mode.

| Entry | Host-side action | Advantages | Disadvantages |
|---|---|---|---|
| 1200 bps touch (CDC) | Open and close the CDC at 1200 bps | Arduino convention | A private convention that uses the CDC line settings as a signal |
| DFU detach (DFU run-time interface) | DFU_DETACH request | A standard request. The host can tell from the interface whether the device can enter write mode | One more interface |

There are two kinds of write mode to switch to.

| Switch to | Writing | Flash used | Suited series |
|---|---|---|---|
| Factory USB ISP (set boot mode → software reset) | ch32rv `isp` | None | Series that can switch to the BOOT area in software (X033 / X035 / X305 / X315 and so on) |
| Own DFU-mode bootloader in user flash | dfu-util (Arduino's built-in dfu-discovery) | The bootloader's size | Series that cannot enter the factory USB ISP in software, boards that should be written with standard tools |

When entering the factory USB ISP from DFU detach, the device after detach is not in DFU mode, so dfu-util cannot write it.
ch32rv does the detach and `isp flash` in a row (`--entry auto`).

To recover when the app stops USB or breaks, an entry that does not depend on the app is needed: PC17 at power-up on
X033 / X035, BOOT0 on series with a BOOT0 pin, and the debug lines otherwise.

### Series without USB

On V002–V007 / M007, the same software-USB (rv003usb) HID as UIAPduino takes its place.

## Update procedure

When the ch32rv version is raised, reflect the following in this document and in [What each series supports](../reference/support-status.md).

- `tools/index/ch32rv_chips.csv`, regenerated from `ch32rv db list --json`
- Changes to the series and probes ch32rv writes, from ch32rv's CHANGELOG
- Changes to ch32rv's `crates/target/generated/debug_wiring.csv`
