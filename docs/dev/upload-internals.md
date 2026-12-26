# How the upload routes work

[日本語](upload-internals.ja.md)

The explanation for users is in [Upload routes](../guide/upload-routes.md). This page has the state of each route's implementation, what a
sketch's image says about itself, and how write mode is entered over USB. The upload tool is `ch32rv` only
([ADR-0008](../adr/0008-upload-strategy.md)). How IDE ports map to routes and how discovery is designed is in §3 of
[Development workflow including OEP](oep-workflow.md).

## Routes

| Route | What you need | Done with just the IDE's Upload | Manual board action | Enter write mode from the app | ch32rv | This core |
|---|---|---|---|---|---|---|
| WCH-Link / WCH-LinkE | External probe, debug lines | ○ writing, reset and checking that it starts | Not needed | Not needed (the debug module stops the CPU) | Implemented | Wired (`serial`, `wchlink://`) |
| OEP probe | OEP probe, debug lines | ○ written with ch32rv's RAM loader | Not needed | Not needed | Implemented | Wired (`oep://`, the probe's serial port) |
| HID bootloader (UIAPduino's `1209:b803`, rv003usb's `1209:b003`) | USB only | The UIAPduino factory one is entered by hand. The softreboot and rv003usb ones are automatic from sketches that run software USB | UIAPduino factory one: needed (hold RESET while plugging into USB, release at once) | UIAPduino factory one: not possible (it checks for an external reset). softreboot and rv003usb ones: possible (SerialSoftUSB's CMD `B`, or DFU_DETACH to `CH32RVSoftUsbDevice`'s DFU runtime) | Implemented (`boot hid flash`, CH32V003 / V006) | Wired (`ch32rv-hid://`) |
| Factory USB ISP (`4348:55e0`), series entered with the BOOT0 pin | USB | Entered by hand | Needed: BOOT0 (BOOT0 / BOOT1 on V103) | Not possible (BOOT0 is a pin) | Implemented (`isp flash`; bootloaders of V103, V20x, V30x, L103) | Wired (the `ch32rv-isp://` port) |
| Factory USB ISP, X033 / X035 | USB | ○ automatic from a running app | Needed the first time: power up with PC17 (USB D+) High | Possible: `CH32RVUsbDevice`'s DFU_DETACH or a 1200 bps touch → set boot mode → software reset | Implemented | Wired (the `ch32rv-app://` and `ch32rv-isp://` ports; `--entry auto`) |
| Factory USB ISP, X305 / X315 | USB | ○ automatic from a running app | Not needed (by the option bytes' default it boots from the BOOT area at power-up) | Possible: the same steps as X033 / X035 | Implemented (`isp flash`) | Wired (same recipe) |
| Factory UART ISP | USB-UART adapter | — | — | Through the app on V00x, BOOT pins on others | Not implemented | Not implemented ([list of unimplemented features](unimplemented.md)) |
| DFU (the app's DFU runtime, CH32H41x) | USB only | ○ entered with DFU_DETACH to the running app | Not needed | Possible (the DFU runtime is included by default) | Implemented (`boot dfu flash` / `boot dfu info`) | Wired (CH32H41x's `ch32rv-app://` port, platform.txt's ch32rv_dfu) |
| Network (the sketch's ArduinoOTA) | A network such as Ethernet, and a sketch running ArduinoOTA | ○ select the network port and upload | Not needed | Possible (the sketch receives the image and installs it at a restart) | Implemented (`ota list` / `ota flash`) | Wired (the `ch32rv-ota://` port, platform.txt's ch32rv_ota) |
| Own bootloader (UF2 / UART) | Depends on the board | — | — | — | `boot uf2` / `boot uart` are reserved only | Not implemented ([list of unimplemented features](unimplemented.md)) |

Even on the debug-line routes, a connection is not possible if the app has turned SWIO into a GPIO
(`pinV32_DisconnectDebug()`) or during deep sleep. Recovery then is the LinkE's power-off erase, or `recover --method nrst`
on an OEP port with NRST wired. Routes that can enter write mode automatically from the app are the factory USB ISP of series
with USB (DFU_DETACH / 1200 bps touch), H41x's DFU, and the software-USB HID bootloader (SerialSoftUSB's CMD `B`, or
DFU_DETACH). DFU_DETACH is received by the app's DFU runtime (named `CH32RV`). With software USB, the DFU runtime is included
only when declared. The differences between the HID bootloader images are in [USB bootloaders](../../bootloaders/README.md).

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

- To enter write mode from the app, the app must run USB with `CH32RVUsbDevice` ([Using USB (device, host, PD)](../guide/usb.md)).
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

When the ch32rv version is raised, reflect the following in this document, in [Upload routes](../guide/upload-routes.md) and in [Support and limits by series](../reference/support-status.md).

- `tools/index/ch32rv_chips.csv`, regenerated from `ch32rv db list --json`
- Changes to the series and probes ch32rv writes, from ch32rv's CHANGELOG
- Changes to ch32rv's `crates/target/generated/debug_wiring.csv`

## The debugger (GDB server and SVD)

How to use it is in [GDB debugger](../guide/debugger.md).

- arduino-cli and IDE 2 (cortex-debug) can only start OpenOCD as the GDB server, so the bundled ch32rv takes OpenOCD's arguments. The settings are in the debug
  section of platform.txt. `debug/ch32rv.cfg` is an explanatory file that ch32rv does not read.
- **Chip:** the part chosen in the board menu is passed (the series if Part Number is ANY).
- **Probe:** the port of `arduino-cli debug -p <port>` is passed. IDE 2 passes none: with one WCH-Link or OEP probe in total that one is used, and with two or more ch32rv lists them and ends with exit 14.
- IDE 2 connects over TCP and waits for the line `Info : Listening on port N for gdb connections`. It uses neither `-c init -c "reset halt"` nor `monitor shutdown`.
  Tools that start it as arduino-cli does, such as cppdbg, end ch32rv with a final `monitor shutdown` (no Windows-side ch32rv.exe started from WSL is left behind either).
- `load` writes and verifies the same way as an upload.

IDE 2's register view (SVD): `tools/generate/svd.py` makes `debug/svd/<family>.svd` per family, and the board's `build.svd` chooses one (V203 and V208 use CH32V20x, X033 uses CH32X035, and so on).
The source is ch32-device-data's register tables; the vendor's SVD files are not used.
Left out are the names EVT gives to single bits inside a field (`MODE0_0`, `CKD_1`; look at the wider `MODE0`, `CKD`) and the names of enumerated values. Other views of one address (PIOC's 8 / 32-bit views, for example) are listed with `alternateRegister`.
