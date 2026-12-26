# Documentation

[日本語](README.ja.md)

Documents for people using the core are in [1](#1-getting-started) to [3](#3-looking-things-up); those for people working on the
core are in [4](#4-for-developers) and [5](#5-decision-records). Each bundled library's functions and examples are in its own README
([Bundled libraries](reference/libraries.md) links to them).

| Folder | Reader | Contents |
|---|---|---|
| guide/ | People writing sketches | How to use the core |
| reference/ | People writing sketches | Tables to look things up in (libraries, series, peripherals, caveats, API) |
| dev/ | People working on the core | How it is built, rules, procedures, measured values |
| adr/ | People working on the core | Why the current design was chosen |

## 1. Getting started

New here? Read these from the top.

| Document | Contents |
|---|---|
| [Getting started](guide/getting-started.md) | What you need, installing, wiring, a blinking LED, `Serial`'s output |
| [Pins and peripherals](guide/pins-and-peripherals.md) | Pin names, digital and analog, PWM, the pins of `Serial`, I2C and SPI |
| [How to structure a sketch](guide/sketch-guide.md) | Interrupts only signal, code that does not wait, disabling interrupts, callbacks and `deliverEvents()` |
| [Guide to the examples](guide/examples.md) | Examples by purpose, and the order to try them in |
| [Troubleshooting](guide/troubleshooting.md) | What to check when a sketch does not upload, does not run or prints nothing |

When you need them:

| Document | Contents |
|---|---|
| [Choosing a chip](guide/choosing-a-chip.md) | From what you build to a series; clocks, flash, RAM and supply voltage; how to read a part number |
| [Moving from another environment](guide/moving-from-other-cores.md) | What differs from AVR, ESP32, other CH32 cores and WCH's EVT |
| [Board menus](guide/board-menus.md) | What the entries of the Tools menu mean and how to choose |
| [Upload routes](guide/upload-routes.md) | Uploading by probe, USB and bootloader, and the pins of the debug lines |

## 2. Using each feature

**Connecting and keeping**

| Document | Contents |
|---|---|
| [Using USB (device, host, PD)](guide/usb.md) | Being a USB device, connecting USB devices, asking for a voltage with USB PD |
| [Using the network](guide/networking.md) | Ethernet and networking over USB, a web server, HTTPS, updating over the network |
| [Keeping data](guide/storage.md) | Choosing between Preferences, an SD card and the built-in flash |
| [Saving to flash](guide/flash-store.md) | Reserving built-in flash by type, reading and writing it (advanced) |
| [Sleep and time](guide/low-power-and-time.md) | Running from a battery, waking at a set time, setting the clock |
| [Using both cores of CH32H41x](guide/dual-core.md) | `setup1()` / `loop1()`, passing data, the rules |

**Looking inside**

| Document | Contents |
|---|---|
| [Debug output](guide/debug-output.md) | Ways to see text without UART wires, and which to choose |
| [Logging (log_e to log_v)](guide/logging.md) | The core's and the libraries' log, and your own |
| [GDB debugger](guide/debugger.md) | Stopping and looking at variables with IDE 2 and arduino-cli |

**Size**

| Document | Contents |
|---|---|
| [Making sketches smaller](guide/small-sketch.md) | What menus, output routes and coding style save (measured values) |
| [Finding what uses flash](guide/flash-size.md) | Finding what uses the flash |
| [Memory and capacity](guide/memory.md) | What the chip has, what was linked, what is left of heap and stack |
| [printf and floating point](guide/printf-float.md) | Printing decimals and choosing the Floating Point menu item, the formats that work, differences from C |

**Boards that upload over USB alone**

| Document | Contents |
|---|---|
| [Uploading to the UIAPduino Pro Micro CH32V003 V1.4](guide/uiapduino-hid-upload.md) | The upload steps, uploading without pressing RESET, repairing |
| [USB bootloaders](../bootloaders/README.md) | The bootloaders for WeAct's CH32V003 / V006 CoreBoards and the like |

## 3. Looking things up

| Document | Contents |
|---|---|
| [Bundled libraries](reference/libraries.md) | All libraries: what they do and on which series |
| [Support and limits by series](reference/support-status.md) | What to watch out for on each series, flash and RAM, product boards, what is not there yet |
| [Peripheral support table (by family)](reference/peripheral-support.md) | What works for each peripheral, and the functions to use |
| [Series caveats](reference/chip-caveats.md) | Chip behaviour that trips you up, for people who write to registers |
| [HID Serial (the convention)](reference/hid-serial.md) | How `SerialSoftUSB` and a program on the PC exchange bytes, for people writing a tool on the PC |
| [Public API](reference/public-api.md) | What is kept across versions (APIs, headers, macros) and what is internal |

## 4. For developers

Read these from the top when working on the core.

**The whole**

| Document | What it is the reference for |
|---|---|
| [Project scope](dev/project-scope.md) | What is and is not in scope |
| [Unimplemented features](dev/unimplemented.md) | Every feature not there yet, with priorities |
| [Architecture](dev/architecture.md) | Component boundaries and the direction of dependencies |
| [Responsibilities of board, series, part and sketch](dev/board-layer-rules.md) | What each of series, part, product board and sketch may define |
| [Using device data](dev/device-data.md) | Pinning `ch32-device-data` and updating the generated files |
| [Toolchain](dev/toolchain.md) | Pinning the compiler and the C/C++ runtime |
| [Bringing in third-party source](dev/vendor-policy.md) | Bringing in, locking and licensing third-party source |
| [Libraries in WCH's EVT shipped only as .a files](dev/wch-evt-binary-libraries.md) | Features the EVT ships only as .a files, and what their licences say |

**Contracts of the core's parts**

| Document | What it is the reference for |
|---|---|
| [Timer resource contract](dev/timer-design.md) | Ownership of SysTick and the TIMs, and the rules for conflicts |
| [Software peripherals](dev/software-peripherals.md) | Criteria for bundling SoftSPI, SoftWire and the like |
| [Time, sleep and clocks](dev/time-sleep-clock.md) | The rules for the time ladder, HSE, the time source, sleep and the WDT, RTC and BKP, timer input and TouchKey |
| [IP stack design](dev/network-stack.md) | Network and NetworkClientSecure: scope, structure, measured values |
| [How Remote Update works](dev/remote-update.md) | The update loader, the flash layout, installing and rolling back |
| [File system](dev/filesystem.md) | What the FS library needs, and why it uses FatFs |
| [Matching the API with EspUsbDevice v3](dev/usb-espusbdevice-v3.md) | Where CH32RVUsbDevice's API differs from EspUsbDevice's, and why |

**CH32H417**

| Document | What it is the reference for |
|---|---|
| [How the CH32H417 cores are used](dev/h417-cores.md) | What the V5F, the V3F and the PIOC are each used for |
| [CH32H417 dual core (measured)](dev/h417-multicore.md) | Speed, contention and lock cost of the two cores |
| [CH32H417 continuous GPIO capture (SRAM banks and DMA limits)](dev/h417-capture.md) | The basis of CH32RVLogicCapture and of where its buffers go |
| [Analysis of the CH32H417 UHSIF](dev/h417-uhsif.md) | How the UHSIF works, and the basis of CH32RVUhsif |
| [Writing to and recovering the CH32H417 evaluation board](dev/h417-bench.md) | Writing and recovering with SS plugged in, and what not to do |

**Measured values**

| Document | What it is the reference for |
|---|---|
| [Size compared with ch32fun](dev/size-vs-ch32fun.md) | The yardstick for ADR-0016's "light enough that nobody leaves for ch32fun" |
| [How code flash behaves (measured)](dev/flash-raw.md) | Erase and write times per series, and how the flash behaves |
| [Candidates for parallel input](dev/parallel-capture.md) | Ways to sample many GPIOs at fixed intervals (the basis of CH32RVLogicCapture and CH32RVUhsif) |

**Procedures and rules**

| Document | What it is the reference for |
|---|---|
| [Development workflow](dev/development-workflow.md) | Checks that need no hardware, and the flow of a change |
| [Development workflow with OEP](dev/oep-workflow.md) | Division of work between the IDE port, discovery, the probe, the monitor and pytest |
| [How printf and floating point are built](dev/printf-float-internals.md) | The size of each part, why the defaults are what they are, measurements per series |
| [How USB works inside](dev/usb-internals.md) | The controller drivers and clocks, the habits of H41x and SuperSpeed, where a firmware update goes and how it is checked, suspend signals |
| [How the upload routes work](dev/upload-internals.md) | Each route's implementation, what the ELF and `.bin` say about their target, entering write mode over USB |
| [Build rules for examples](dev/examples-build-rules.md) | Generating the bundled examples' profiles |
| [Link rules for documents](dev/link-rules.md) | How to write links in documents, and the checks |
| [Test plan](../tests/TEST_PLAN.md) | What the tests guarantee, equipment, environment separation, division of responsibility |
| [Implementation and test coverage](dev/test-coverage.md) | Implementation scope, and what existing tests guarantee and miss |
| [Records kept in the probe's memo field](../tests/RECORDS.md) | Rules for the per-port records kept in the OEP probe's memo field |

The generators and the distribution tools are described in [Generating the platform from device data](../tools/generate/README.md)
and [Generating the Board Manager release](../tools/index/README.md).

## 5. Decision records

[Architecture Decision Records](adr/README.md): the decisions that bind the current design, and their reasons.

## Rules for documents

When a document and the implementation disagree, check the facts in this order: the generator source, the code, the
settings, the lock files; then fix the document in the same change.

Add only content that fits one of these:

- Needed for users to use an API or tool correctly
- Constraints or compatibility promises the code alone cannot express
- Decisions and reasons, so the same decision is not made again in a future change
- The origin, pinning and licence handling of third-party work

Investigation processes, lists of compared candidates, work handovers, lists awaiting approval and finished work do not
go here. Unfinished work goes in TODO, per-version differences in the CHANGELOG and the Git history, and reproducible
facts in tests or generators.
