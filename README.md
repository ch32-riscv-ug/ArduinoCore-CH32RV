# ArduinoCore-CH32RV

[日本語](README.ja.md)

A community-maintained Arduino core for WCH CH32 RISC-V microcontrollers.
This is not an official WCH project.

## Installation

Add this URL under Arduino IDE → Preferences → Additional Boards Manager URLs,
then install **CH32 RISC-V** from Boards Manager:

```text
https://ch32-riscv-ug.github.io/ArduinoCore-CH32RV/package_ch32-riscv-ug_index.json
```

With arduino-cli, register the URL in its configuration first, so that later
`arduino-cli core update-index` and `arduino-cli core upgrade` pick up new versions
(`core install --additional-urls ...` uses the URL for that one command only, so it never upgrades):

```sh
arduino-cli config add board_manager.additional_urls https://ch32-riscv-ug.github.io/ArduinoCore-CH32RV/package_ch32-riscv-ug_index.json
arduino-cli core update-index
arduino-cli core install ch32-riscv-ug:ch32rv
```

This also installs the toolchain (ch32-riscv-ug/ch32rv-toolchain: clang and lld with picolibc, compiler-rt, libc++ and GDB) and the `ch32rv` upload/monitor tool.
In the IDE, select a WCH-Link, OEP probe, or supported board bootloader as the port,
then press Upload.

**On Linux, install the udev rules once first.** Without them the WCH-Link and OEP probes cannot be
opened: they are missing from the port list, or uploads and the monitor fail with `permission denied`.
The Boards Manager install's output, and `ch32rv`'s error when permission is missing, print the exact
commands (with this machine's absolute path). By hand (`<version>` is the installed `ch32rv`'s):

```sh
~/.arduino15/packages/ch32-riscv-ug/tools/ch32rv/<version>/ch32rv doctor --emit-udev | sudo tee /etc/udev/rules.d/60-ch32rv.rules
sudo udevadm control --reload-rules && sudo udevadm trigger
```

Then replug the probe.

**Using only a sketch.yaml profile (no Boards Manager install):** building, uploading and the monitor
work, but arduino-cli does not start the port discovery of a platform installed through a profile, so
the `wchlink://` and `oep://` ports are not listed (they still work when named with the protocol, as in
`-p wchlink://<serial> -l wchlink`), and no udev guidance is shown either. For the Arduino IDE, or to
pick ports from a list, install through Boards Manager.

The [implementation matrix](docs/reference/support-status.md) lists which series have
build and upload support.

## First upload

1. **Pick the board.** Tools > Board > CH32 RISC-V: a product board (UIAPduino Pro Micro CH32V003 V1.4, the WeAct
   CH32V003F4U6 / CH32V006F8U6 CoreBoards, Seeed Studio XIAO CH32X035) or the
   series' Generic board (`Generic CH32V003` and so on). Part Number `ANY` fits every part of the series.
2. **Connect the probe.** A WCH-LinkE to the chip's GND, 3V3 and debug lines (PD1 alone on V002-V004, SWDIO / SWCLK on
   the others; the pads per series are under "Debug lines" in [upload routes](docs/guide/upload-routes.md)), then pick
   `wchlink://...` under Tools > Port (`oep://...` for an OEP probe). USB uploads without a probe (the UIAPduino, the WeAct CH32V00x CoreBoards, the
   BOOT key of an X035 and others) are in the same document.
3. **Upload an example.** File > Examples > CH32RV > 01.Basics > Blink, then Upload. A Generic board does not know
   where an LED is: add `#define LED_BUILTIN PA1` (the pad your LED is on) at the top of the sketch.
4. **See the output.** `Serial` shows in the Serial Monitor opened on the same `wchlink://...` port (the LinkE's UART,
   with its TX / RX lines wired). The chip's default pins are, for example, PD5 (TX) / PD6 (RX) on V00x, PA9 / PA10 on
   V20x and V30x, PB10 / PB11 on X035; they change with the part, so the series' variant `pins_arduino.h`
   (`CH32RV_SERIAL1_TX` / `_RX`) has the exact ones. Ways without extra lines: [debug output](docs/guide/debug-output.md).

When something stops you: [troubleshooting](docs/guide/troubleshooting.md) (read protection, the BOOT key,
Linux permissions, debug pins released).

## Design constraints

- The scope is RISC-V CH32 devices; Arm-based CH32F and wireless SoCs are excluded.
- The Arduino API boundary is a pinned ArduinoCore-API 1.5.2 snapshot.
- This project owns startup, CRT, vector tables, linker scripts, and peripheral implementations.
- Device, memory, pin, and interrupt data are generated from a pinned `ch32-device-data` revision.
- Normal builds are offline and consume committed generated files.
- The core is bare metal and does not bundle an RTOS.
- Upload and monitor operations use the bundled `ch32rv` tool.

The [ADRs](docs/adr/README.md) record the rationale that is still needed to maintain these decisions.

## Build menus

Uploads work with the defaults. The table below is for when you want another clock, size or pin choice.

| Menu | Default | Purpose |
|---|---|---|
| Part Number (`part`) | `ANY` | Exact part; `ANY` declares the smallest flash/RAM in the series so the result fits every part in that series |
| CPU Clock (`clock`) | per series | The system clock. Each entry names the frequency and what it allows (USB, Ethernet). Defaults: V20x / V30x 144 MHz, V205 160 MHz, V407 / V467 200 MHz, X305 / X315 240 MHz, H41x V5F 400 MHz / V3F 100 MHz, L103 / M103 96 MHz, V103 and M030 72 MHz, X035 and V00x 48 MHz. The core picks the APB dividers per entry (within the ADC's and I2C's ceilings), and Serial, SPI, Wire and the timers count from their own bus clock. Ethernet on V208 / V203RB needs `120MHz` or `60MHz (Ethernet, no USB)` (`ETH.begin()` at any other entry is a build error). X035's 8 MHz entry says "no ADC": its ADC clock cannot reach the datasheet's 3 MHz floor there, and `analogRead()` and the other ADC calls are a build error. An H41x entry names two frequencies, the V5F's and the V3F's (HCLK); which is `F_CPU`, CPU Core says (only the EVT's settings are offered). `getCpuFrequencyMhz()` / `getApbFrequency()` (as in arduino-esp32) return the clock; nothing changes it at run time |
| CPU Core (`core`) | `v5f` | The core that runs the sketch on H41x: V5F or V3F, at the CPU Clock entry's two frequencies (V5F 400 MHz and V3F 100 MHz by default). With V3F the V5F stays asleep. Peripherals and timers run on HCLK (the V3F's clock) either way; `F_CPU` is the sketch core's clock and `CH32RV_HCLK_HZ` is HCLK. `csrr mcycle` traps on V5F, so time with `micros()`. To look at V5F with the debugger use `ch32rv --core 1 dbg ...`, then `dbg resume --all` to leave both cores running ([how the CH32H417 cores are used](docs/dev/h417-cores.md)). With V5F the V3F is a second core: `setup1()` / `loop1()` in the sketch, or `CH32RV.startV3F()` ([libraries/CH32RV](libraries/CH32RV/README.md), example DualCoreV3F) |
| V5F Branch Erratum (`v5ferratum`) | `noc` | The H41x V5F's next-line branch prediction can take the upper half of a 32-bit instruction that starts 2 bytes past a 4-byte boundary for a 16-bit jump and go there (when another line's 16-bit jump left its record). Whether a build hits it depends on its layout, and a build that hits it hits it every time. `noc` drops compressed instructions (C) and XW from the V5F's -march, so the sketch, the core, the libraries, assembler files and the toolchain's runtimes are all built without them, and keeps the prediction (code about 30 % larger, CoreMark about 5 % slower). `nlpoff` keeps compressed code and turns the prediction off (CoreMark about 21 % slower). `none` does nothing (unsafe). No effect with CPU Core `v3f` |
| Clock Source (`clocksrc`) | `internal` (V208, H41x: `crystal`) | `internal` is HSI, the on-chip oscillator. `crystal` runs the same CPU Clock frequency from the external crystal (HSE). The crystal is the one EVT assumes (V00x 24 MHz; V103 / V20x / V205 / V30x / L103 / M030 8 MHz; X305 / X315 20 MHz; V407 / V467 25 MHz; the EVT schematics' Y1 agree); V208's is 32 MHz, and on V208 `crystal` comes first, since 10BASE-T asks for the crystal's accuracy (HSI is out of the spec) (the 8 MHz entry has no PLL and stays on HSI). A crystal that does not start at boot (they start in 1-2.5 ms; the core waits about 10 ms) leaves the part on HSI at the same frequency instead of stopping; `CH32RV.getClockSource()` says which. The HSE frequency USB HS and Ethernet assume follows this menu too. H41x: 25 MHz and `crystal` first, since every board carries the crystal for USB and HSI is about 1 % off, which the UHSIF and HSADC rates took over (checked on H417). X3x5 and V4x7 run EVT's own HSE steps (X3x5's PLL is the USBHS PLL; V4x7 makes 60 / 120 MHz from the USBHS PLL off the crystal); V4x7's 20 MHz is not the crystal's 25 and stays on HSI. HSE on M030, X3x5 and V4x7 is built only, not run yet |
| Optimize (`opt`) | `oz` | `-Oz` with LTO: the smallest (LTO: 9-24% less flash at the same speed, measured on CH32X035). `os` (`-Os`) is about 8% larger and faster: an interrupt path on L103 at 8 MHz took 40 us against 55. `o2` (`-O2`) and `o3` (`-O3`) put speed first. `oz_saverestore` adds `-msave-restore` for another 4-5%, but call-heavy code (elliptic-curve crypto) runs 7-9% slower. `oz_nolto` builds without LTO |
| Floating Point (`float`) | `float_printf` | Double or float arithmetic, printf's `%f`, and picolibc's float printf / scanf |
| parseFloat (`parsefloat`) | `auto` | How `Serial.parseFloat()` adds its digits up. `auto` follows Floating Point: integers under Float, double under Double |
| USART1-10, I2C1-2, SPI1-3 (`pin_usartN`, `pin_i2cN`, `pin_spiN`) | `auto` | How that peripheral's pins are chosen (the ids share a prefix so Arduino IDE 2, which lists menus by id, keeps them together). Auto decides in `begin()` (the default pins, or those `setPins()` chose). An entry naming pins (`pa9_pa10`: TX PA9, RX PA10, the roles in the label's order) fixes them in the build (for pins other than the default it is smaller than `setPins()`: 472-1028 B for Serial, 28-100 B for Wire). Off (`off`) links nothing of the peripheral. An instance left on Auto that the sketch never names costs nothing while no instance of its kind is used; once one is (Serial, Wire, SPI), the others on Auto stay reachable through `setPins()` / `begin()` with pins and keep their tables: about 200-300 B of flash and a few bytes of RAM each kind (X035's three other USARTs 276 B / 20 B, V203's I2C2 292 B, V307's SPI2 / SPI3 216 B). `Serial`, `Serial1` ... name the enabled peripherals in number order, so an Off one moves the later names down. Software (I2C, SPI) makes that name (`Wire`, `SPI` ...) a SoftWire / SoftSPI on the peripheral's default pins, linking nothing of the peripheral (a V003 Wire sketch: 2996 B, against 4008 B on the hardware I2C) |
| Flash / RAM Split (`ramsplit`) | `256k_64k` / `128k_64k` / `512k_200k` (factory) | How the SRAM is split between the zero-wait flash copy and RAM: V303 / V305 / V307 / V317 (320 KB, five splits), V203RB and V208 (128 / 144 / 160 KB of flash, the rest of 192 KB RAM) and V407 / V467 RET6, VET6, WEU6 (512 KB + 200 KB or 576 KB + 136 KB) ([implementation status by series](docs/reference/support-status.md)). A non-factory entry has the core rewrite the option byte at boot |
| VIO18 Supply (`vio18`) | `strap` | H41x's VIO18 voltage. `strap` keeps the board's XO strap; the others are set by the core at boot |
| Reset Pin (`resetpin`) | `keep` (the chip's setting) | On the series whose reset input is an option byte setting (the reset pin from the factory on V002-V006, a GPIO on V007, M007, X033, X035, M030, X305 and X315). `keep` does nothing and leaves the chip as it is set. `reset` and `gpio`, the factory value's entry too, have the core compare the option bytes at boot and, when they differ, rewrite them once and reset (276 B more on V003); a chip changed by another sketch or by ch32rv comes back with a sketch built for that entry. The XIAO CH32X035 has no such menu (its package has no reset pin) |
| Watchdog Auto Start (`wdtautostart`) | `keep` (the chip's setting) | Whether the IWDG starts by itself at power-on (`on`) or only when the sketch calls `wdtEnable()` (`off`, the factory value). The setting is the option byte IWDG_SW, kept in flash across power-off. `off` and `on` both have the core compare and rewrite the option byte at boot (264 B more on V003, 80 B when Reset Pin is chosen too, which shares the rewrite); `keep` does nothing. V00x, M007, X03x, X3x5, V103, V20x, V205, V30x, L103 / M103, V407 / V467, H41x |
| Erase All Flash Before Sketch Upload (`erase`) | `none` | Disabled (`none`): the upload rewrites the sketch's pages and keeps the rest, the flash tail a sketch reserved with `CH32RV_FLASH_STORE` too (ch32rv saves and writes it back: about 0.8 s more for 16 KB on V003, 1 s for 96 KB on V307). Enabled (`all`) erases the whole chip first. H41x's DFU route refuses Enabled. UIAPduino has no such menu (it uploads through HID alone) |
| Remove Read Protection Before Sketch Upload (`unprotect`) | `none` | Disabled (`none`): a read-protected chip is not written; ch32rv stops before writing with `error[target-protected]` (exit 21). Enabled (`remove`) passes `--unprotect`: protection on is turned off first, which erases all of code flash (`CH32RV_FLASH_STORE` data too); off, nothing changes. Some boards ship read-protected (PPVision CH32X035): pick Enabled when the first upload stops with that error. See [upload routes](docs/guide/upload-routes.md) |
| Core Debug Level (`debuglevel`) | `none` | Which `log_e()` .. `log_v()` of the core, the bundled libraries and the sketch are compiled in (arduino-esp32's menu and format). None compiles them all away; Error and above link printf (about 2.6-2.8 KB). The lines go to the Serial-family port last `begin()`-ed, or the one `setDebugOutput(true)` pins. See [logging](docs/guide/logging.md) |
| Stack Size (`stack`) | a sixteenth of the RAM (512 B to 4 KB; 16 KB on H41x) | Ids `512b`, `1k`, `2k` ...  The stack the linker reserves above the heap. The heap may grow up to the reservation, so a stack deeper than it silently writes over the heap's top (H417's OEP probe firmware broke so with 2 KB). A sketch with deep recursion or large local arrays that also uses much heap raises it here. 512 B up to a quarter of the RAM (64 KB at most); parts with 4 KB of RAM or less (V002, V003, V006, the UIAPduino) also offer 384 B, so a sketch that keeps its large data global can give the reservation to its globals (on V003, Serial's print and printf go about 280 B deep, float printf about 320 B, SerialSoftUSB about 340 B: check with Stack Check). The heap's ceiling comes down by as much as it rises |
| Stack Check (`stackcheck`) | `off` | `on` (Reset on overflow) fills the stack reservation with a pattern before `setup()`, and SysTick looks at its bottom 64 bytes every millisecond: once the stack reaches them the part resets, and the next boot's `CH32RV.getResetReason()` is `CH32RVResetReason::Panic` (ESP32's `ESP_RST_PANIC`). It also makes `CH32RV.getMinFreeStack()` work. 76-84 B of flash, 4 B of RAM. Off by default because a sketch that ran past the reservation over free heap would now reset |

The printf family (`Serial.printf`, `printf`, `sprintf`, `snprintf`), `Serial.print(float)` and `String(float)` use the core's formatter.
The default (`float_printf`) computes in float as AVR does and prints printf's `%f`: a sketch that prints a float is about 2-2.5 KB smaller than under double (V003, X035, V307).
Pick `double` / `double_printf` for 15 digits (GPS coordinates and the like). A sketch that uses printf but no floats is about 1 KB smaller under `float`, which prints `%f` as written. Without an FPU, printing a float takes no soft-float: the float steps are done on its bits.
A sketch that uses neither floats nor printf is the same size under every entry.
`strftime()`, `gmtime_r()`, `localtime_r()`, `mktime()` and `tzset()` are the core's too, with the same text as newlib 4.5's.
The parseFloat menu has `Serial.parseFloat()` add its digits up in double (`double`: the nearest float), in integers (`int`: the nearest float to 11 digits, no double arithmetic) or in float (`float`: the smallest, sometimes off by the last bit).
The entries, their costs and how the output differs from C are in [printf and floating point](docs/guide/printf-float.md).

## Repository layout

The repository root is the Arduino platform directory.

```text
platform.txt          build, upload, monitor, and debug recipes
boards.txt            generated; do not edit
cores/arduino/        core and pinned ArduinoCore-API snapshot
variants/             generated pin definitions and linker scripts
libraries/            bundled libraries and examples
bootloaders/          HID bootloader images for software-USB boards (the UIAPduino's, rv003usb's; compared in bootloaders/README.md)
debug/                debugger settings (OpenOCD cfg, SVD)
tools/generate/       generation from ch32-device-data
tools/index/          Board Manager release generation
tools/vendor/         verification of pinned third-party sources
vendor/               upstream revision, hash, and license lock files
docs/                 current specifications, user guides, and ADRs
tests/                tests: board-free checks (unit, platform) and the bench's hardware cases (run_hardware.py, instrumented)
```

Board Manager archives use an allowlist. `PLATFORM_ENTRIES` in
`tools/index/gen_index.py` is the source of truth for their contents.

## Documentation

- [Documentation index](docs/README.md)
- [Troubleshooting](docs/guide/troubleshooting.md) (read protection, BOOT and WAIT_FOR_BOOT, Linux permissions, debug pins released, UIAPduino)
- [Example sketch guide](docs/guide/examples.md): choose examples by purpose, with wiring, API use and adaptation notes
- [How a sketch is put together](docs/guide/sketch-guide.md) (interrupts, not waiting, callbacks - the next read after Blink)
- [Series and hardware support](docs/reference/support-status.md)
- [Peripheral support](docs/reference/peripheral-support.md)
- [USB Device, Host, PD and example guides](docs/guide/usb.md)
- [Debug output](docs/guide/debug-output.md)
- [Debugger setup](docs/guide/debugger.md)
- [Log output (log_e .. log_v)](docs/guide/logging.md)
- [Making a sketch small](docs/guide/small-sketch.md): menu settings, output paths and coding, with measured sizes
- [Memory and sizes](docs/guide/memory.md) (what the chip has, what the build links, the heap and the stack)
- [Flash-size analysis](docs/guide/flash-size.md)
- [Architecture decisions](docs/adr/README.md)

## License

Code and documentation authored by this project are licensed under the [MIT License](LICENSE).
Third-party material retains its own license.

| path | origin | license |
|---|---|---|
| `cores/arduino/api/` | ArduinoCore-API 1.5.2 | LGPL-2.1-or-later |
| `libraries/FS/src/fatfs/` | FatFs R0.16 with its author's patches 1 and 2 | FatFs license (1-clause BSD-style) |
| `libraries/Network/src/lwip-src/`, `lwip/`, `netif/` (its headers) | lwIP 2.2.1 | BSD-3-Clause |
| `libraries/NetworkClientSecure/src/mbedtls-src/`, `mbedtls/`, `psa/`, `tf-psa-crypto/` (its headers), `extras/mbedtls-config-check/` | Mbed TLS 4.1.1 | Apache-2.0 or GPL-2.0-or-later |
| USB serial chip sequences in `libraries/CH32RVUsbHost/src/CH32RVUsbHostCdc.cpp` | rewritten from TinyUSB's cdc_host.c (after the Linux drivers) | MIT |
| `bootloaders/uiapduino/` (three UIAPduino bootloader images and a patch) | UIAP's fork of rv003usb (YuukiUmeta-UIAP/rv003usb 7ae2940): the factory V1.41, its modified build, and softreboot built from it with a patch | MIT (`LICENSE.rv003usb`) |
| `bootloaders/rv003usb/` (three rv003usb bootloader images and a patch) | rv003usb 7f78d7b5's bootloader / bootloader_v006 (ch32fun a8242046) | MIT (`LICENSE.rv003usb`) |

Pinned revisions and file hashes are recorded in `vendor/*.lock.toml` and checked by the vendor tools.
