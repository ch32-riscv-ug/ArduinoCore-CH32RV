# Documentation

[日本語](README.ja.md)

The documents are split four ways by who reads them and why. Read from the top and you go from first steps to how the
core is built.

| Folder | Reader | Contents |
|---|---|---|
| [guide/](#1-getting-started) | People writing sketches | How to use the core, in reading order |
| [reference/](#3-reference) | People writing sketches | Tables to look things up in (series, peripherals, caveats, API) |
| [dev/](#4-for-developers) | People working on the core | How it is built, rules, procedures, measured values |
| [adr/](#5-decision-records) | People working on the core | Why the current design was chosen |

Each bundled library's API and examples are in its own `libraries/<name>/README.md`.

## 0. Installing

Installing with the Board Manager, Linux permissions and the first upload are in the repository's [README](../README.md).

## 1. Getting started

| Step | Document | Contents |
|---|---|---|
| 1 | [Example sketch guide](guide/examples.md) | A guide to all bundled examples: preparation, entry points by goal, each example's APIs, operation and cautions |
| 2 | [How to structure a sketch](guide/sketch-guide.md) | Interrupts only signal, code that does not wait, disabling interrupts, callbacks and `deliverEvents()`. Read it after Blink |
| 3 | [Upload routes](guide/upload-routes.md) | Upload routes, debug lines, how to enter write mode |
| 4 | [Troubleshooting](guide/troubleshooting.md) | Read protection, BOOT and WAIT_FOR_BOOT, Linux permissions, after the debug pins are given up, UIAPduino |

## 2. Using each feature

| Document | Contents |
|---|---|
| [Using USB (device, host, PD)](guide/usb.md) | USB device, host and PD, entry points to the examples, wiring, operation and writing over USB |
| [HID Serial (the convention)](guide/hid-serial.md) | The convention for exchanging bytes in HID Feature reports (spoken by SerialSoftUSB) |
| [Debug output](guide/debug-output.md) | Choosing between UART, SDI, DMDATA and DMSEQ |
| [Logging (log_e to log_v)](guide/logging.md) | `log_e` to `log_v`, Core Debug Level and the output destination |
| [GDB debugger](guide/debugger.md) | `arduino-cli debug` and the IDE 2 debugger (the bundled ch32rv is the GDB server) |
| [Memory and capacity](guide/memory.md) | The flash and RAM the chip has (measured on hardware), what was linked, what is in use (heap, stack) |
| [Making sketches smaller](guide/small-sketch.md) | The effect of menus, output routes and coding style (measured values) |
| [Finding what uses flash](guide/flash-size.md) | Finding what uses flash, and reducing it |
| [printf and floating point](guide/printf-float.md) | The printf family, the cost of the Floating Point and parseFloat menus, differences from C, time functions |
| [Saving to flash](guide/flash-store.md) | Saving to the internal flash (for advanced users): constraints, API, choosing and cost |
| [HID upload for the UIAPduino Pro Micro CH32V003 V1.4](guide/uiapduino-hid-upload.md) | UIAPduino HID upload and recovery |
| [USB bootloaders](../bootloaders/README.md) | HID bootloaders for software-USB boards: image differences, writing without buttons, installing |

## 3. Reference

| Document | Contents |
|---|---|
| [What each series supports](reference/support-status.md) | Build, upload and hardware-checked coverage per series |
| [Peripheral support table (by family)](reference/peripheral-support.ja.md) (Japanese) | What each peripheral supports, and its limits |
| [Series caveats](reference/chip-caveats.md) | Behaviour that is not in the errata but trips you up, and what the core does |
| [Public API](reference/public-api.md) | What is kept across versions (APIs, headers, macros) and what is internal |
| [Unimplemented features](reference/unimplemented.ja.md) (Japanese) | Features not there yet, with priorities |

## 4. For developers

Read these from the top when working on the core.

**The whole**

| Document | What it is the reference for |
|---|---|
| [Project scope](dev/project-scope.ja.md) (Japanese) | What is and is not in scope |
| [Architecture](dev/architecture.ja.md) (Japanese) | Component boundaries and the direction of dependencies |
| [Responsibilities of board, series, part and sketch](dev/board-layer-rules.ja.md) (Japanese) | What each of series, part, product board and sketch may define |
| [Using device data](dev/device-data.ja.md) (Japanese) | Pinning `ch32-device-data` and updating the generated files |
| [Toolchain](dev/toolchain.ja.md) (Japanese) | Pinning the compiler and the C/C++ runtime |
| [Bringing in third-party source](dev/vendor-policy.ja.md) (Japanese) | Bringing in, locking and licensing third-party source |
| [Libraries in WCH's EVT shipped only as .a files](dev/wch-evt-binary-libraries.ja.md) (Japanese) | Features the EVT ships only as .a files, and what their licences say |

**Contracts of the core's parts**

| Document | What it is the reference for |
|---|---|
| [Timer resource contract](dev/timer-design.ja.md) (Japanese) | Ownership of SysTick and the TIMs, and the rules for conflicts |
| [Software peripherals](dev/software-peripherals.ja.md) (Japanese) | Criteria for bundling SoftSPI, SoftWire and the like |
| [Time, sleep and clocks](dev/time-sleep-clock.ja.md) (Japanese) | The rules for the time ladder, HSE, the time source, sleep and the WDT, RTC and BKP, timer input and TouchKey |
| [IP stack design](dev/network-stack.ja.md) (Japanese) | Network and NetworkClientSecure: scope, structure, measured values |
| [File system](dev/filesystem.ja.md) (Japanese) | What the FS library needs, and why it uses FatFs |
| [Aligning the API with EspUsbDevice v3](dev/usb-espusbdevice-v3.ja.md) (Japanese) | Where CH32RVUsbDevice's API differs from EspUsbDevice's, and why |

**CH32H417**

| Document | What it is the reference for |
|---|---|
| [How the CH32H417 cores are used](dev/h417-cores.ja.md) (Japanese) | What the V5F, the V3F and the PIOC are each used for |
| [CH32H417 dual core (measured)](dev/h417-multicore.ja.md) (Japanese) | Speed, contention and lock cost of the two cores |
| [CH32H417 continuous GPIO capture (SRAM banks and DMA limits)](dev/h417-capture.ja.md) (Japanese) | The basis of CH32RVLogicCapture and of where its buffers go |
| [Analysis of the CH32H417 UHSIF](dev/h417-uhsif.ja.md) (Japanese) | How the UHSIF works, and the basis of CH32RVUhsif |
| [Writing to and recovering the CH32H417 evaluation board](dev/h417-bench.ja.md) (Japanese) | Writing and recovering with SS plugged in, and what not to do |

**Measured values**

| Document | What it is the reference for |
|---|---|
| [Size compared with ch32fun](dev/size-vs-ch32fun.ja.md) (Japanese) | The yardstick for ADR-0016's "light enough that nobody leaves for ch32fun" |
| [How code flash behaves (measured)](dev/flash-raw.ja.md) (Japanese) | Erase and write times per series, and how the flash behaves |
| [Candidates for parallel input](dev/parallel-capture.ja.md) (Japanese) | Ways to sample many GPIOs at fixed intervals (the basis of CH32RVLogicCapture and CH32RVUhsif) |

**Procedures and rules**

| Document | What it is the reference for |
|---|---|
| [Development workflow](dev/development-workflow.ja.md) (Japanese) | Checks that need no hardware, and the flow of a change |
| [Development workflow with OEP](dev/oep-workflow.ja.md) (Japanese) | Division of work between the IDE port, discovery, the probe, the monitor and pytest |
| [Build rules for examples](dev/examples-build-rules.ja.md) (Japanese) | Generating the bundled examples' profiles |
| [Link rules for documents](dev/link-rules.ja.md) (Japanese) | How to write links in documents, and the checks |
| [Test plan](../tests/TEST_PLAN.md) | What the tests guarantee, equipment, environment separation, division of responsibility |
| [Implementation and test coverage](dev/test-coverage.ja.md) (Japanese) | Implementation scope, and what existing tests guarantee and miss |
| [Records kept in the probe's memo field](../tests/RECORDS.ja.md) (Japanese) | Rules for the per-port records kept in the OEP probe's memo field |

The generators and the distribution tools are described in [`tools/generate/README.ja.md`](../tools/generate/README.ja.md)
(Japanese) and [`tools/index/README.ja.md`](../tools/index/README.ja.md) (Japanese).

## 5. Decision records

[Architecture Decision Records](adr/README.ja.md) (Japanese): the decisions that bind the current design, and their reasons.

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
