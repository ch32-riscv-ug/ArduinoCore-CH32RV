# Documentation

[日本語](README.ja.md)

This directory holds only how to use the core, the specifications needed to maintain it, and the design decisions needed
when changing it. Past investigations, experiments, work notes and completed TODOs are found in the Git history.

When a document and the implementation disagree, check the facts in this order: the generator source, the code, the
settings, the lock files; then fix the document in the same change.

## For users

| Document | Contents |
|---|---|
| [Example sketch guide](guide/examples.md) | A guide to all bundled examples: preparation, entry points by goal, each example's APIs, operation and cautions |
| [How to structure a sketch](guide/sketch-guide.md) | Interrupts only signal, code that does not wait, disabling interrupts, callbacks and `deliverEvents()`, examples in the order to learn |
| [What each series supports](reference/support-status.md) | Build and upload support per series |
| [Upload routes](guide/upload-routes.md) | Upload routes, debug lines, how to enter write mode |
| [Troubleshooting](guide/troubleshooting.md) | Read protection, BOOT and WAIT_FOR_BOOT, Linux permissions, after the debug pins are given up, UIAPduino |
| [Peripheral support table (by family)](reference/peripheral-support.ja.md) (Japanese) | What each peripheral supports, and its limits |
| [Series caveats](reference/chip-caveats.md) | Behaviour that is not in the errata but trips you up, what the core does, and what you need when you write it yourself |
| [Using USB (device, host, PD)](guide/usb.md) | USB device, host and PD, entry points to the examples, wiring, operation and writing over USB |
| [HID serial (protocol)](guide/hid-serial.md) | HID serial: the protocol for exchanging bytes in HID Feature reports (spoken by SerialSoftUSB) |
| [Debug output](guide/debug-output.md) | Choosing between UART, SDI, DMDATA and DMSEQ |
| [Logging (log_e to log_v)](guide/logging.md) | `log_e` to `log_v`, Core Debug Level and the output destination |
| [GDB debugger](guide/debugger.md) | `arduino-cli debug` and the IDE 2 debugger (the bundled ch32rv is the GDB server) |
| [HID upload for the UIAPduino Pro Micro CH32V003 V1.4](guide/uiapduino-hid-upload.md) | UIAPduino HID upload and recovery |
| [USB bootloaders](../bootloaders/README.md) | HID bootloaders for software-USB boards: image differences, writing without buttons, installing |
| [Making sketches smaller](guide/small-sketch.md) | The effect of menus, output routes and coding style (measured values) |
| [Memory and capacity](guide/memory.md) | Flash and RAM sizes: what the chip has (measured on hardware), what was linked, what is in use (heap, stack). Functions and constants |
| [Finding what uses flash](guide/flash-size.md) | Investigating and reducing flash use |
| [printf and floating point](guide/printf-float.md) | The printf family and printing floating point. The Floating Point and parseFloat menu choices and their cost, differences from C, time functions such as strftime() |
| [Saving to flash](guide/flash-store.md) | Saving to the internal flash (for advanced users): constraints, API, choosing and cost |
| [Public API](reference/public-api.md) | What is kept across versions (APIs, headers, macros) and what is internal |

Each bundled library's API and examples are in `libraries/<name>/README.md` / `README.ja.md`.

## Specifications for maintainers

The maintainer documents are in Japanese.

| Document | What it is the reference for |
|---|---|
| [Project scope](dev/project-scope.ja.md) (Japanese) | What is and is not in scope |
| [Architecture](dev/architecture.ja.md) (Japanese) | Component boundaries and dependency direction |
| [Using device data](dev/device-data.ja.md) (Japanese) | Pinning `ch32-device-data` and updating generated files |
| [Responsibilities of board, series, part and sketch](dev/board-layer-rules.ja.md) (Japanese) | The responsibilities of series, part, product board and sketch |
| [Link rules for documents](dev/link-rules.ja.md) (Japanese) | How to write links in documents (relative paths, to the same language, to the counterpart) and the checks |
| [Timer resource contract](dev/timer-design.ja.md) (Japanese) | Ownership and conflict rules for SysTick/TIM |
| [IP stack design](dev/network-stack.ja.md) (Japanese) | Choosing the IP stack (a proposal under discussion): candidates compared, sizes, stages per series, H417's LAN |
| [Writing to and recovering the CH32H417 evaluation board](dev/h417-bench.ja.md) (Japanese) | Steps for writing and recovering the CH32H417 evaluation board with SS plugged in, and what not to do |
| [Software peripherals](dev/software-peripherals.ja.md) (Japanese) | Criteria for adopting SoftSPI / SoftWire and the like |
| [Toolchain](dev/toolchain.ja.md) (Japanese) | Policy for pinning the compiler and the C/C++ runtime |
| [Policy for bringing in third-party source](dev/vendor-policy.ja.md) (Japanese) | Bringing in, locking and licensing third-party source |
| [List of .a files (libraries without source) in WCH's EVT](dev/wch-evt-binary-libraries.ja.md) (Japanese) | Features WCH's EVT ships only as .a files, and what their licences say |
| [Analysis of the CH32H417 UHSIF](dev/h417-uhsif.ja.md) (Japanese) | Analysis of the CH32H417 UHSIF (built like the FX3's GPIF II) and the basis of CH32RVUhsif |
| [How to combine the three CH32H417 cores (V5F, V3F, PIOC) (survey)](dev/h417-cores-design.ja.md) (Japanese) | A survey of how to combine CH32H417's V5F, V3F and PIOC (examples from other cores, candidates compared, recommendation) |
| [Comparison of implementation scope with ch32-rs (Rust HAL and BLE)](dev/vs-ch32-hal.ja.md) (Japanese) | Comparing scope with ch32-rs (Rust's ch32-hal and the BLE wchble), and what can be learned from it |
| [Test plan](../tests/TEST_PLAN.md) | What the tests guarantee, equipment, environment separation, division of responsibility |
| [Records kept in the probe's memo field](../tests/RECORDS.ja.md) (Japanese) | Rules for the per-port records kept in the OEP probe's memo field (names, format, members, how to read and write) |
| [Implementation and test coverage](dev/test-coverage.ja.md) (Japanese) | Implementation scope, and what existing tests guarantee and miss |
| [Architecture Decision Records](adr/README.ja.md) (Japanese) | Reasons for the current design |

For operating the generators and the distribution tools, see
[`tools/generate/README.ja.md`](../tools/generate/README.ja.md) (Japanese) and
[`tools/index/README.ja.md`](../tools/index/README.ja.md) (Japanese).

## When to add a document

Add only content that fits one of the following.

- Needed for users to use an API or tool correctly
- Constraints or compatibility contracts the code alone cannot express
- Decisions and reasons, so the same decision is not made again in a future change
- The origin, pinning and licence handling of third-party work

Do not put investigation processes, lists of compared candidates, session handovers, lists awaiting approval or completed
work here. Unfinished work is managed in issues, per-release differences in GitHub Releases and the Git history, and
reproducible facts in tests or generators.
