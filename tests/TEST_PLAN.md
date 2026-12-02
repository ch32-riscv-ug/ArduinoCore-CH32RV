# Test plan

> 日本語: [TEST_PLAN.ja.md](TEST_PLAN.ja.md)

This document outlines the test plan.
The bench's reference environment is native Linux. A plain pytest runs the board-free checks in unit/ and platform/.
The hardware contracts have an explicit entry point, run_hardware.py: from the address of the unit under test (CH32RV_PROBE or --probe) and the probe's records it picks the tests that can run, and runs them.
Explicit runs for the first bring-up live in [a separate diagnostics entry](../tools/diagnostics/core-bringup/README.ja.md) (Japanese),
and a plain pytest never touches hardware.
[Coverage](../docs/test-coverage.ja.md) (Japanese) matches implementation against test definitions;
the [README](README.ja.md) (Japanese) covers working with the workspace.

## What is guaranteed

The unit is not a feature name but a contract defined by "condition, stimulus, observation, expected result".
Wire's normal transfer, NACK, bus recovery, slave receive and slave reply are separate contracts.
A successful compile, a self-check, an external observation and interoperation with another implementation do not stand in for one another.

| Concern | What is guaranteed | How |
|---|---|---|
| Definitions and generated files | device-data, pins/routes, interrupts, boards/options, pinned dependencies | board-free checks, regeneration |
| Build and runtime | API, link, startup, constructors, heap, Print/Stream, boundary values | native / host core, builds of every target, start-up on hardware |
| Core basics | GPIO, time, UART, Wire, SPI, ADC, PWM and their behaviour on errors | DUT, independent peers / instruments |
| Series, parts, product boards | instances, package pins, clocks, reset, product pin maps | a generated build matrix and representative hardware |
| Arduino ecosystem | distribution, FQBN, standard API, external libraries, upload/discovery/monitor, HID | an isolated Arduino CLI and hardware |
| USB / USB PD | data transfer's role/class/recovery, or CC negotiation and the real voltage | USB peers, a PD source, voltage measurement |

Each case carries a stable contract ID, the API under test, preconditions, stimulus, expected value and tolerance, how it is observed, the capabilities it needs,
the target profiles and the safe state at its end. "Called every API and PASSed" is no guarantee.

## How much is checked on hardware

Boards, part numbers and CPU Clock multiplied by the opt, Floating Point, parseFloat, Clock Source, route and controller menus
make thousands of combinations for a single sketch. Not all can run on hardware, so the checks are layered.

1. **Combinations are checked by building** (CI): every profile of the examples, every CPU Clock entry of each series and so on. Overflowing memory and compile failures are caught here.
2. **Logic is host unit tests** (tests/unit): generators, ring buffers, deliverEvents, time, PD frames and so on.
3. **Table data is cross-checked**. The pin, route, clock and DMA tables are generated from device-data, and device-data's CI checks them against the datasheets and the EVT headers. No hardware.
4. **Hardware takes each branch of the code once**. Branches are counted, not combinations.
   - Once per generation of a peripheral IP (the three USBFS kinds, USBHS generations 1 and 2, SS, Ethernet 10M and 10/100M and so on).
   - Once per kind of generated clock sequence (the PLL kinds, H41x's SYSPLL, V407's CFGR2, the kind that writes out X315's sequence and so on).
   - Once at the edges (the lowest and the highest clock, the series with the least RAM).
   - Only what is known to interact is tried in combination (USB × clock, timer sharing × PWM / tone / Servo and so on).
5. **What was checked is recorded**. The peripheral table tells "checked on hardware" from "built only", and a combination not checked is not made to look checked.

The permanent bench ([BENCH.ja.md](BENCH.ja.md), Japanese) is chosen along 4: per family the part with the most features, and boundary parts where code splits by part.

## Test stages and roles (2026-11-14)

Every feature is built by default (only special ones are not; today only BLE. The user). The denominator is the silicon's features: one not implemented
stays in the table as "not implemented", not "out of scope". A feature that cannot be checked for lack of hardware or a peer is implemented first,
with its test (sketch and pytest) and a wiring proposal ready, and left "waiting for wiring".

Tests are split in two by when and by whom they run.

| Kind | How it runs | What | Where results go |
|---|---|---|---|
| Automatic (regression) | CI on every change, or run_hardware.py on the permanent bench at milestones. No hands needed | stages 0-3 | junit and coverage.py's report |
| One-off (bring-up, measurement) | Bringing up a new feature, measuring accuracy, speed or long runs, tests that move equipment. Someone sets up the equipment and runs it once | stages 4-5 | the date and conditions of the measurement in that feature's documents (docs/ or a README). In coverage, the "one-off" table |

| Stage | What | Role | Examples |
|---|---|---|---|
| 0 Board-free | logic, generated files, table cross-checks | host unit tests (tests/unit, tests/platform) | generators, ring buffers, PD frames, how coverage counts |
| 1 Build | combinations (series × menus × examples) | CI | every example × profile, every CPU Clock entry |
| 2 Self-check | the DUT reads back its own registers and pins. No wiring | the DUT alone (selfcheck, selfbus, selfsys) | clock settings, PWM measured on its own input |
| 3 External observation and peers | waveforms on the lines, and communication with an independent peer | OEP probes (judged by WireSkein), peers (Pico, ESP32-S3 / P4, CH32RV to CH32RV) | uart, wire, spi, usb-peer |
| 4 Bring-up | running a new feature on hardware for the first time. Commands by hand, checked by logs and captures. Once through, it becomes a stage 3 automatic test | developer, peers, probes | each step of the USBSS host, new peripherals |
| 5 Measurement and endurance | accuracy, speed, long runs, power loss. External instruments or dedicated equipment | instruments, dedicated chips (no destructive tests on the bench) | the ADC's curve (an external voltage source), USB transfer speed, flash endurance |

- A new feature adds its stage 0-1 tests in the same change as the implementation, and its stage 3 automatic test once it passes on hardware. Stage 4 and 5
  measurements leave their date and conditions in the documents.
- A question the automatic tests do not ask (accuracy, long runs and the like) is written in the test's documents as "not checked (measured at stage 5)", not counted as passed.
- coverage.toml lists the silicon's features the core does not have too, and the report shows them as "not implemented".

## Directory layout (proposal)

The top level splits by the equipment needed, the level below by contract.

```text
tests/
  unit/                         board-free: definitions, pure logic, host core
  platform/                     toolchain: targets / examples / package
  single/<feature>/<case>/      the DUT alone
  loopback/<feature>/<case>/    the DUT and loop-back wiring
  peer/<feature>/<case>/        the DUT and a peer
    peer_reference/             peer sketches and their own profiles
  instrumented/<feature>/<case>/ the DUT with stimulus, waveforms, voltage measurement
  manual/<feature>/<case>/      a person's hands or temporary equipment
  fixtures/                     shared equipment requirements, safe templates
  harness/                      minimal helpers to resolve settings and keep results
  diagnostics/                  preparation, connection checks (not pass/fail tests)
  sketch_support/               the control protocol the sketches share
```

The first hardware contracts are in single/runtime and instrumented/uart, gpio and power. A plain pytest selects the board-free range only,
and writing to hardware selects an equipment group explicitly. Manual does not mean advanced: it means a person or temporary equipment is needed.

Plain Python checks are kept in directories apart from sketches, since an .ino in the same directory starts build/upload.
Host-core sketches in unit are limited to profiles that need no physical board.
The DUT/peer lifecycle, port/profile resolution, build mode and lock follow the plugin's standard;
no peer framework of our own, no autouse DUT fixture that affects everything. One scenario per module as a rule.

## Targets and equipment

Silicon capability, a part/package's pins, the core's implementation, a board's wiring and a fixture's ability to stimulate and observe are kept apart.
A series' representative passing on hardware is no guarantee for every part/route/instance of the series.

| Equipment | Main responsibility | What it alone cannot guarantee |
|---|---|---|
| P4 and a representative DUT of each series | start-up, common API, external stimulus and waveforms, series-specific resources | parts not mounted, routes not wired, an independent analog reference, USB interoperation |
| LinkE and a representative DUT | differences of upload/reset/monitor and basic operation by route | precise judgements that assume the P4's capture |
| Link and CH32V103 | V103's regressions by route | other series' routes |
| UIAPduino HID | the product pin map, HID upload, reconnection, sketch start-up | USB API inside a sketch |
| FS DUTs (X035, H417 and others) and an RP2040 (Pico) | FS USB host/device contracts on both sides, and talking to a different implementation (TinyUSB). Upload and the RTT console through the same OEP probe | isochronous (the RP2040's host has none), other controllers/speeds, PD |
| FS DUTs and an ESP32-S3 | FS USB host/device on both sides. A comparison against ESP-IDF's independent stack, isochronous (usb-peer-media) | other controllers/speeds, PD |
| HS DUTs (V407 and others) and an ESP32-P4 board | HS USB host/device on both sides (the P4's OTG HS port). A board apart from the OEP probe's P4 | FS, SS, PD |
| A DUT and a cheap peer (not started) | repeated checks of the given communication contracts | a replacement for interoperation with an independent implementation |
| A PD source and a voltmeter | CC negotiation, VBUS, power recovery | USB data |

The route representatives now are Link + V103, LinkE + V307 and ESP32 + UIAPduino V003.
Apart from the P4's series representatives, the wired UART and GPIO, the product HID and PPPS recovery are run explicitly.
The series representatives are the baseline for the common API; targets with a reason for a difference in implementation - small RAM, another ABI,
several ADCs/I2Cs, a DAC, another USB controller, a product pin map and the like - are added. Builds cover every generated target, hardware checks
the representatives and the differences, and parts/routes not checked are stated. Combinations of clock/baud/mode/buffer edges are chosen per contract.

## Separating environments

What is shared is logical signal names, required capabilities, safety conditions and general tolerances.
Unit IDs, ports, actual wiring, what power is switched, instruments and measured corrections go in local settings.
Wiring templates can be shared, but without a particular unit's identifiers or measured values.

Fixture settings, when extended, are resolved in the order shared safe default → *.local.toml outside Git → environment variables → CLI.
Today's entry is only the address of the unit under test (CH32RV_PROBE or --probe). The rest is read from the records of the probe, the chip and the probe's memo field (the README's "hardware contracts").
Relative paths' base, unknown keys, types and ranges are validated, and arrays replace while tables override key by key.
The default connection target is empty: no default that could write to another board. Local search locations are limited.

Ports keep the plugin's rules.

- primary: CLI → `TEST_SERIAL_PORT_<PROFILE>` → `TEST_SERIAL_PORT` → the sketch profile's port.
- peer: `--peer-port name:port` → `TEST_SERIAL_PORT_PEER_<NAME>_<PROFILE>` → `TEST_SERIAL_PORT_PEER_<NAME>` → the peer profile's port.
- A peer profile does not inherit the primary's; it is named by `--peer-profile name:profile` or the peer's default profile.
- .env is read explicitly with uv run --env-file .env .... Handing ports over from local settings is done in one place, the harness.

Pins map to the DUT's and the peer's pads by logical names such as I2C_SDA / SPI_CS / UART_RX.
A GPIO number is not assumed to be a pin common to boards. Required values are validated when build defines are used too.
An unset environment value in build_config can become an empty string, which is not taken as valid wiring.

Linux udev/permissions, stable identities, re-resolution after re-enumeration, exclusion, power and GND are preconditions to check.
WSL/USB-IP is not part of the bench's standard procedure. The Arduino CLI's data/download/user, generated files and caches are isolated,
and the usual sketchbook and ~/.arduino15 are not changed. The DUT is the working tree; external peer cores/libraries/tools are pinned.
The core's actual location, commit/dirty, tools/firmware are recorded, and a newer version on PATH is never picked implicitly.

## Verdicts and evidence

Existing cases are not reused by default; they are taken when they meet these conditions.

- The API's output and the expected result are causally linked. An unconditional PASS right after a call is excluded.
- Correctness is not proven by the same time source, controller or codec alone.
- Each case initializes and ends safely. Upload/reset is not assumed to clear external devices or every peripheral's state.
- The result does not change run alone, in the whole run or in another order.
- A functional verdict and timing accuracy are separate, with the measurement resolution, load and tolerance stated.

An unset primary is an environment error. A peer the plugin cannot resolve is a skip, but in a required equipment group
it does not pass the gate, as "a required contract not run". Missing optional equipment, a feature the silicon lacks, a feature the core has not implemented
and a test not defined are not lumped into the same skip. A candidate firmware's READY failure is not called an equipment fault without evidence.

Results are kept per contract × target × environment × observation as PASS / FAIL / environment error / not run / not applicable.
Core/sketch/tool/firmware, the resolved settings, build/flash and both sides' logs, waveforms and measurements, and skip reasons are linked to them.
Credentials are left out, and run artifacts holding unit information are not mixed into source control.
Implementation and test definitions are kept apart from run results; release state, total test counts and total feature counts are not managed here.
Collecting the results of building every target avoids fail-fast and is kept apart from the gate on required targets.

The permanent HIL does not run firmware from an untrusted fork directly; approved sources/artifacts are its input.
Not only the DUT's lock: shared probes, power and instruments are exclusive too, and on an abnormal end outputs and power go back to a safe state.

## USB peer plan

USB data, USB PD and the HID bootloader are separate contracts. TinyUSB's source being present is not taken as the Arduino USB API being implemented.

Both host and device are checked, and a role is not fixed by a board's name.
DUT host / peer device and DUT device / peer host are defined as equal, separate cases,
each with its own role's profile, contract and run results. One passing is no guarantee for the other.
Each case confirms that the board/firmware/driver/VBUS meets the given role.
A host and a device make a pair; connecting two of the same role is not treated as a communication check.
The OEP probe (ESP32-P4) that writes and observes and the USB peer (an ESP32-P4 board and the like) are different roles on different boards.

| Contract | Observation and expected result |
|---|---|
| Enumeration, control transfers | descriptors/configuration, request answers, invalid requests |
| CDC / bulk | a known payload both ways, sequence/length/CRC, packet and buffer edges, short/zero-length |
| HID / interrupt | report descriptor/report match, input and output, the class requests taken |
| Recovery | bus reset, disconnect/reconnect, stall/clear, communication again after the peer's reset |
| Coexistence with the core | running alongside timers/UART and the like |

Of recovery, stall/clear and communication after the peer's reset, and coexistence with the core, have no test yet (what there is now is re-enumeration after end() / begin() and a power cycle).

What API/class is taken in, where not settled yet, is added to the implementation once its contract is settled.
Both sides' control logs travel apart from the USB under test. Both sides are written, the READY queries completed, and USB enabled after that.
Since the primary is uploaded first, communication started right after setup would mistake a reset during the peer's upload.
State can be queried again, and waiting for the start answer does not read away the enumeration log.

The source of VBUS, back-flow protection, how it is cut and GND are part of the wiring and safety conditions.
An FS pair does not guarantee HS. A cheap CH32X035 peer in its place keeps the contract IDs and payloads (there is no cheap-peer case yet).
The same stack on both sides passes even with a bug they share, so independent interoperation checks against the ESP32-S3 and the like stay.

Peers per speed (the policy of 2026-11-10). At every speed the DUT is checked as both host and device against a peer. Direct connection to a PC
is for early development; the final checks are mainly against peers.

| Speed | Peer | State |
|---|---|---|
| FS | RP2040 (Pico) in both roles for everything but isochronous. ESP32-S3 checks against another stack and isochronous. The S3's DUT becomes the X035 (C8T6), which has a host | 9 cases with X035 and Pico (all but media; host-input and host-storage with Pico only). Pico is to be connected to the other FS boards |
| HS | ESP32-P4 (maybe replaced by a cheaper HS board). H417's HS lines are the SS port's and shared with SWD, so it is not on the permanent bench | the core's generation 2 USBHS as device and host (checked on V407). Generation 1 device only |
| SS | H417 to H417. X315's SS is device only, so it cannot check the host | the core's USBSS as device (against a PC). The host is built with every transfer, hubs and USB 2.0 on the same port (2026-11-14, TODO). No SS peer case yet |

### USB coverage axes (redone 2026-11-14)

Today's USB tests are "device and host pass once per series", which lacks axes. A device test against a PC passes only the features the OS's
class drivers use (SS isochronous with Mult>0, streams, burst windows, how U1/U2 are entered, behaviour after a STALL and the like do not
pass). Hubs are untried at every speed. All of these axes become columns of the table (coverage).

| Axis | Values |
|---|---|
| Controller | V103's USB, USBD (V20x), the three USBFS kinds (X03x / OTG_FS / V20x, V30x), generation 1 USBHS (V30x), generation 2 USBHS (V205, V4x7 ×2, X3x5, H41x), USBSS (H41x, X315) |
| Role | device, host, both at once on one chip (V407's two, H41x's FS and SS) |
| Speed | LS (the host with LS devices, the device at LS), FS, HS, SS |
| Connection | direct, one hub, two hubs or more (up to five). Hub kinds: a hub working under an FS upstream (LS by PRE), HS hubs (single TT and multi TT, FS / LS by split), USB3 hubs (SS side and USB 2.0 side) |
| Transfers | control (long, zero-length, no data, invalid requests), bulk (zero-length end, short packets, SS burst windows 1-16, streams), interrupt (per interval), isochronous (IN / OUT, synchronous, asynchronous, adaptive, feedback, SS Mult 0-2) |
| Power saving | suspend and resume, remote wakeup, LPM (L1), U1 / U2 / U3 |
| Faults and recovery | STALL and CLEAR_FEATURE, bus reset during a transfer, unplugging during a transfer, the peer's reset, NAK / NRDY going on, timeouts, babble, warm reset (SS) |
| Count | one device, several behind a hub (especially at SS, where ERDY carries no device address), controllers in use at once |
| Classes | CDC, HID, MIDI, MSC (BOT and UAS), vendor, CCID, NCM / ECM, UAC, UVC, DFU, hub |

### The peers' roles

Every contract passes both with **a pair of our own** (every feature can be driven from both sides) and with **an independent implementation**
(which does not share the same misunderstanding).

| Peer | Role | What for |
|---|---|---|
| PC (Linux, xHCI) | host (LS to SS) | ordinary use through the OS's class drivers. **A libusb vendor test program** drives what class drivers do not (streams `libusb_alloc_streams`, isochronous with any packet count and Mult, bursts, zero-length, STALL, the suspend sequence, LPM through sysfs). Today's "against a PC" tests are class drivers only, so this is to be added |
| CH32RV to CH32RV | host and device | every feature on both sides. The device side can make STALL, NAK, NRDY and disconnects at will. Per speed: FS (H417 / X035 FS to FS), HS (V407's USBHS1 and USBHS2, on one chip), SS (H417 to H417) |
| RP2040 (TinyUSB) | FS host and device | an independent FS (all but isochronous) |
| ESP32-S3 / ESP32-P4 (ESP-IDF) | FS / HS host and device | an independent FS / HS, isochronous |
| Off-the-shelf devices | devices and hubs | USB3 memory (UAS and BOT), USB2 memory, LS keyboards and mice, USB3 hubs, USB2 hubs (single TT and multi TT). All chosen to be powered off one by one (PPPS, uhubctl), so plugging and unplugging is automated by power |

### Connecting the three H417s (proposal; USB cables only, the OEP pin lines unchanged)

Three H417s (A: a new unit, sharing the OEP through a LinkE. B: 6-2's EVB. C: 6-1's nano). The nanoCH32H417's USB3.0 port is Type-A;
its pin 1 goes straight to the board's VBUS line (no switch, schematic v1.0), and that port's USB 2.0 lines are USBHS (PB8 / PB9 = SWD). FS is another
Type-C (OTG).

| Port | Connected to | What it tries |
|---|---|---|
| A's SS (host) | a USB3 PPPS hub (externally powered) → C's SS (device), USB3 memory (UAS) | the whole SS host. A peer of our own (C) and an off-the-shelf one (memory) side by side, to try ERDY mix-ups and the hub. Plugging by the hub's port power |
| A's FS (host) | a USB2 PPPS hub → C's FS (device), Pico (device), LS devices | FS host's hub, LS (PRE), several devices. Running alongside A's SS |
| B's SS (device) | the PC's USB3 PPPS hub | SS device against an independent host (xHCI). Streams, Mult, bursts, U1 / U2 / U3 by the libusb test |
| B's FS (device) | the PC's hub | FS device against an independent host |
| C's SS / FS | A's hubs (above) | the device side of our own pair. Now and then moved to the PC for the same tests (cables only) |

- The device units' (B, C) SS ports are Type-A too, so an A-A cable is needed. Both ends' VBUS are the boards' 5 V and would clash,
  so **an A-A cable (or adapter) with VBUS cut** is used (the DCD is selfPowered and does not use VBUS).
- The USB 2.0 side (USBHS) of A's SS port is the same lines as SWD, so the permanent bench does not use it. Devices on the USB 2.0 side of a USB3 hub
  are not seen from A (that is checked separately in the HS tests).
- HS is not kept on H417 but on V407: USBHS1 (host) → a USB2 PPPS hub (multi TT) → V407's USBHS2 (device),
  P4 (device), Pico (FS, split), LS devices. Also P4 (host) ↔ V407 (device). V307's generation 1 USBHS with the P4.
- Hubs are needed at every speed (LS behind an FS hub, split behind an HS hub, SS hubs).

### Host controllers waiting for wiring (2026-11-17, drivers built only)

The cases stay usb-peer-host, -classes, -input and -storage. Which port, which peer and any hub between are decided by the DUT port record's `usb`
(RECORDS 4.3. The hub is `hub`; the test checks with `where` that the peer is behind that hub).

| What | DUT port | Peer | Record (example) | BOOT_HOLD |
|---|---|---|---|---|
| V103's USB (the old IP) as host | PA11 / PA12 of the V103 unit (the USB port) | Pico (FS). An S3 will do | `--usb rp2040,port=<Pico port>` | not needed |
| Generation 1 USBHS as host (HS) | V307's USBHS (PB6 / PB7, a board with HSE) | ESP32-P4's OTG HS | `--usb esp32-p4,serial=...,mac=... --usb-port high_speed` | not needed |
| H41x's USBHS as host (HS) | the USB 2.0 lines of H417's SS port (PB8 / PB9 = SWD) | ESP32-P4's OTG HS | `--usb esp32-p4,... --usb-port high_speed` | needed (`begin()` takes SWD away. One-off, not permanent) |
| FS behind an HS hub (split) | V407's USBHS1 | a USB2 PPPS hub (multi TT) → Pico | `--usb rp2040,port=<Pico>,hub=hs-mtt --usb-port high_speed` | not needed |
| The same, single TT | V407's USBHS1 | a USB2 PPPS hub (single TT) → Pico | `hub=hs-stt` | not needed |
| HS behind an HS hub (no split, a control for comparison) | V407's USBHS1 | the same hub → P4 | `--usb esp32-p4,...,hub=hs-mtt --usb-port high_speed` | not needed |

Parts needed: USB2 PPPS hubs (multi TT and single TT, ports switchable by uhubctl), the lines of the V103 unit's USB port, the USBHS port of a V307
board with HSE, another P4 or swapping one. LS devices (keyboards) behind HS split are one-off by hand.

### Test stages (USB)

| Stage | What | Automatic? |
|---|---|---|
| 0 | assembling descriptors, reading hub state, split arithmetic, route strings, stream tables | automatic (tests/unit) |
| 1 | builds of every series × controller | automatic (CI) |
| 3 | the axes' contracts above, with our own pairs and independent peers. A case's "which controller × which peer × which connection" comes from the records; junit keeps controller, peer and hub, and coverage splits its columns by them | automatic (permanent bench) |
| 4 | bringing up a new driver (steps 1-8 of the SS host and the like), by hand on both sides' consoles | one-off → to 3 once through |
| 5 | speed (MB/s), long runs, 100 unplug cycles, differences between PC operating systems | one-off (date and conditions in docs/usb.ja.md) |

## Sharing the work with the probes

| Owner | What it guarantees |
|---|---|
| This core | Arduino CLI recipes, DUT upload/reset/monitor, HID, the public API, a minimal E2E per route |
| ch32rv / probes | transport/protocol, transfer edges, persistent settings, flash/debug internals, firmware updates |
| Plugin / measurement side | fixture lifecycle, port/peer resolution, locks, capture, decoders |

The probes' own verification suites are not copied. A case like the existing tcp_link is split into a DUT E2E and a probe unit test.
Concrete moves are made once they map to the other repository's entry points. Plain tests never rewrite a probe on their own.

This core keeps the firmware version, protocol/interface revisions and host tool/client versions it used in its results.
It does not set a minimum probe firmware version across the board; compatibility for the features a case needs is left to the owning tool/client.
Known-bad judgements, workarounds, update images and the update process belong to the probe's providers; units and wiring to host-local settings.
Where version information cannot be had, it is recorded as unknown with the reason, and neither the latest version nor compatibility is guessed.

## Tests waiting for hardware, or failing

The tests in the table of 2026-11-05 (wire.slave, adc-stream, dac, system, Serial's routes, SPI slave, TaskKit)
run on the permanent bench's series as of 2026-11-14 (hid passes on the UIAPduino unit, 2026-12-02). What is left is below. Each series' latest results are in coverage.py's report.

| Test | State | What it needs |
|---|---|---|
| periph.hsadc | runs on H417 and fails. The permanent H417 has no line on an HSADC pin | a `<port>@<pad>` line on one of PF8-PF10 (PC0-PC3 are on the VIO18 side, not used). TODO |
| periph.adc-timer-trigger / analog-continuous | not run (added 2026-11-17, built only) | one ADC line, the same as adc |
| periph.adc-external-trigger | not run (added 2026-11-17, built only) | besides the ADC line, a `<port>@<pad>` line to the ADC's trigger pin (bit 11's pin on most series, bit 12 on X305/X315, PD3 or PC2 on V00x, PA14 or PB6 on M030; the DUT answers with tcaps). Whether today's labels have it is not checked |
| pd | not run on any unit | PD wiring on the permanent bench. TODO |
| wire.repeated-start (hardware Wire, H417) | fails on 6-2 (H417's SDA hold and the probe's input). SoftWire passes | TODO |
| USBSS peer | no test | the host's implementation and the peer's wiring. TODO |
| selfexti (EXTI lines that are not pins, and PVD) | built only (2026-11-17). An automatic self-check, no wiring. wake sleeps, so it runs with CH32_TEST_BOOT_HOLD_MS | each series of the permanent bench |
| PVD's real drop (one-off) | no test. The self-check (selfexti.pvd) only puts the threshold above and below VDD, not the way VDD falls. On a 3.3 V board only V003, V103 and X035 can put the threshold above VDD | a variable supply taking the DUT's VDD from above the threshold to below (for example 3.3 V → 2.6 V, within the series' operating range). The voltage at which the `LowVoltageDetect` example prints `Low voltage #1` and the voltage on the way back (hysteresis) are recorded, with date and conditions in libraries/CH32RV/README. Waking by the line on the AWU series (V00x, X035, M030) is seen here too, with PVD as `enableExtiLineWakeup()` |
| sd.sdio DMA, CPU, 1-bit, no flow control, high speed (test_sd_sdio_transfer, test_sd_sdio_high_speed) | not run (added 2026-11-17, built only). Writes and reads 1 MB through FatFS, compares the CRC-32 with the host's, records the blocks DMA and CPU moved and the speed (KB/s). No flow control is recorded only | the same as today's sd.sdio (nanoH417's SD slot, an SDHC or SDXC card). In the end the P4 probe's dummy SD |
| SD_MMC MMC / eMMC (4 / 8 bits, one-off) | no test (no MMC on the bench) | an eMMC board (pull-ups on CMD, D0-D7) on V307's SDIO (CK PC12, CMD PD2, D0-D3 PC8-PC11, D4-D7 PB8, PB9, PC6, PC7) or H417's PB11, PB10, PE8-PE15. CardInfo with `setPins(clk, cmd, d0, …, d7)` and `begin("/sdcard", false, false, 52000)`: `cardType()` MMC, `card().busWidth()` 8, `card().highSpeed()` and `clockHz()`, `numSectors()` matching EXT_CSD's SEC_COUNT, the CRC of 1 MB read and written (the same steps as sd.ino's big). The same with setPins without D4-D7 (4 lines) and `begin()`'s mode1bit (1 line). The date and conditions of the results in libraries/SD_MMC/README |

V103 has no DAC (the RM's comparison table with the F103). analog may stay skipped on V103.

## Order of adding tests

1. Define contract IDs, the capability/target matrix, the settings schema and safety conditions.
2. On Linux: an isolated build → upload to a unique DUT → READY → GPIO external observation → keeping the evidence.
3. Split the common API from series differences, and fill the gaps in SoftWire/SoftSPI, Wire slave against an independent peer, ADC/PWM settings and DAC (done).
4. Define the implemented range of USB host/device on both sides, and implement contracts against independent peers per role.
5. Add Arduino E2E per route, the package and external libraries.

Done means the target contracts can be observed, run on the needed targets/routes,
and reproduced on another Linux environment from the settings and the evidence.

## References

The classification by equipment and the peer/initialization policy follow
the [basics guide](https://github.com/tanakamasayuki/pytest-embedded-arduino-cli/blob/main/TESTING_BASICS.md),
the [advanced guide](https://github.com/tanakamasayuki/pytest-embedded-arduino-cli/blob/main/TESTING_ADVANCED.md)
and the [peer example](https://github.com/tanakamasayuki/pytest-embedded-arduino-cli/tree/main/examples/12_peer_host_core).
The plugin's peer skip and this plan's required-contract gate are different layers.
