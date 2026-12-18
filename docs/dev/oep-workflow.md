# Development workflow with OEP

[日本語](oep-workflow.ja.md)

The division of work between the IDE port, discovery, the probe's serial port, the monitor and the pytest tools, and the
rules that span repositories. [Upload routes](../guide/upload-routes.md) is the source of truth for each route's status
and how each series is entered; each repository's documents are the source of truth for their own specs. A port is the
`S` of the pin labels `S.N` saved in the probe, an address is `oep://<probe>[/<port>[/<target>]]` (oep-spec host guide
§5.3), and the console to a plain terminal is probe.config's `console-passthrough`.

## 0. Terms

| Term | Meaning |
|---|---|
| **transport** | Anything that can carry OEP frames: vendor bulk, HID, USB CDC, USB-Serial/JTAG, UART bridge, TCP |
| **serial port** | A transport the OS sees as a serial device (a USB CDC interface, USB-Serial/JTAG, a UART bridge). The probe declares them by number. It always accepts OEP, and other bytes go to where console-passthrough sends them (§5.2). Vendor bulk and HID are transports but not serial ports |
| **stream** | A positioned byte sequence inside the probe: the target console and fixture UART reception. Reading does not consume it, and there can be several readers |
| **port** | Which group of the probe's pins. The name is the `S` of the labels `S.N` saved in the probe's settings (`S.swdio`, `S.swclk`, `S.swio`, `S.nrst`, `S.rx`, `S.tx`). A probe without named ports is taken to have one unnamed port (selectable only with `any`). IDE ports are per port |
| **connection** | A live attach to a port, created anew at every attach |
| **console-passthrough** | A probe.config item. Per serial port (the number of an fn 0 transport), the probe makes a non-halting attach and streams the console to that port only while no session has come |
| **IDE port** | One line listed by Arduino's discovery. A different concept from the probe's serial port |
| **broker** | One ch32rv process per probe, nobody's child. It holds the probe's session and bundles clients (each ch32rv command, pytest). It ends 3 s after the last client leaves |

wire (the interface that drives the debug lines: `oep.wire.rvswd` / `oep.wire.swio`), pins and console are the spec's
terms as they are.

## 1. Who is involved

| Component | Repository | Responsible for |
|---|---|---|
| ArduinoCore-CH32RV | [ch32-riscv-ug/ArduinoCore-CH32RV](https://github.com/ch32-riscv-ug/ArduinoCore-CH32RV) (this repository) | The core, board definitions, tests, this document |
| ch32rv | [ch32-riscv-ug/ch32rv](https://github.com/ch32-riscv-ug/ch32rv) | The bundled upload tool: upload, debug, monitor, **discovery**, broker |
| wch-protocols | [ch32-riscv-ug/wch-protocols](https://github.com/ch32-riscv-ug/wch-protocols) | The ledger of measurements (read only) |
| OEP spec | [Open-Embedded-Probe/oep-spec](https://github.com/Open-Embedded-Probe/oep-spec) | The protocol between probe and host |
| OEP probe | [Open-Embedded-Probe/oep-probe-arduino](https://github.com/Open-Embedded-Probe/oep-probe-arduino) | Probe implementations for ESP32-P4, classic ESP32, RP2350 |
| OEP client | [Open-Embedded-Probe/oep-client-python](https://github.com/Open-Embedded-Probe/oep-client-python) | The Python host side. The pytest plugin in extra `[pytest]` has `oep_host`, `oep_uart`, port records (`port_memo`), lock names `probe:<id>`, RP2040 flashing |
| WireSkein | [Open-Embedded-Probe/wireskein](https://github.com/Open-Embedded-Probe/wireskein) | Analysing and checking logic recordings (a pure module) |
| pytest-embedded-arduino-cli | [tanakamasayuki/pytest-embedded-arduino-cli](https://github.com/tanakamasayuki/pytest-embedded-arduino-cli) | upload / monitor from pytest through arduino-cli |
| pytest-embedded-arduino-cli-ch32rv | [ch32-riscv-ug/pytest-embedded-arduino-cli-ch32rv](https://github.com/ch32-riscv-ug/pytest-embedded-arduino-cli-ch32rv) | ch32rv's path, WCH-Link lock names, `ch32_uart` (the WCH-Link's UART) |
| pytest-embedded-wireskein | [Open-Embedded-Probe/pytest-embedded-wireskein](https://github.com/Open-Embedded-Probe/pytest-embedded-wireskein) | Recording and checking per test |

## 2. Situations

| Situation | Upload | Watching output while running | Waveforms |
|---|---|---|---|
| User, WCH-LinkE | ch32rv (choose LinkE's CDC or `wchlink://`) | ch32rv's monitor (uart / sdi / dmdata / dmseq / rtt) | — |
| User, OEP probe | ch32rv (choose `oep://<probe>/<port>` or the probe's serial port) | ch32rv's monitor (the same IDE port) | — |
| User, UIAPduino (USB only) | ch32rv (HID bootloader; manual pin reset) | None (from LinkE / OEP) | — |
| Development, bench (pytest) | arduino-cli → ch32rv | arduino-cli monitor → ch32rv | OEP client → WireSkein |

## 3. Upload routes

### 3.1 Supported routes

The list of routes and their status is in [Upload routes](../guide/upload-routes.md). Every route uses one upload tool,
ch32rv, and the IDE port's protocol (`serial`, `wchlink`, `oep`, `ch32rv-hid`, `ch32rv-app`, `ch32rv-isp`) decides the
route. Factory UART ISP and a bootloader of our own (UF2 / UART) are not implemented
([Unimplemented features](../reference/unimplemented.ja.md) (Japanese)). ARM SWD (`oep.wire.swd`, LinkE's DAP mode)
does not come up for this core's targets.

### 3.2 Upload just by choosing the IDE port

As with Uno, no programmer choice is needed. Boards have `upload.protocol` (without it arduino-cli asks for a programmer),
and one upload tool (ch32rv) decides the route from the IDE port's protocol and properties. Every
`upload.tool.<protocol>` is ch32rv. The programmer menu stays as an override for when several upload devices are
connected. `--upload-property` / `--build-property` are not used (it works with sketch.yaml's `default_fqbn` /
`default_port` / `default_programmer` / profiles and the platform / boards definitions alone).

| IDE port chosen | How it is identified | Upload through |
|---|---|---|
| LinkE's CDC (serial) | ch32rv looks up the Link from `probe list`'s `ports` (`--probe <path>`; traceable by topology even without a serial number) | LinkE |
| `wchlink://<serial>` | discovery (implemented) | LinkE |
| `oep://<probe>/<port>` | discovery (§3.3) | That port |
| An OEP probe's serial port (probes without a dedicated PID) | ch32rv opens it and describe answers | That port if exactly one is determined (§3.4) |
| `ch32rv-hid://<topology>` (UIAPduino) | discovery | HID bootloader |
| `ch32rv-app://<USB serial>` (a sketch running CH32RVUsbDevice, H41x's DFU runtime) | discovery | Enters factory ISP (DFU on H41x) with DFU_DETACH or a 1200 bps touch, then writes |
| `ch32rv-isp://<USB position>` (factory USB bootloader) | discovery | Factory USB ISP |
| No port | `upload.tool.default` | ch32rv scans USB; with one candidate it uses it, with several it lists them and refuses |

### 3.3 discovery

The tool doing discovery is **ch32rv** (`ch32rv arduino discovery`, speaking the pluggable discovery protocol as JSON on
stdio). It is registered with platform.txt's `pluggable_discovery.ch32rv.pattern` (once one custom discovery is written,
the built-in serial / mdns must also be listed with `pluggable_discovery.required.N`). Installing the core from Board
Manager installs ch32rv as a tool dependency, so users install nothing separately. The built-in discoveries (serial, mdns,
dfu) run alongside, and the built-in one lists ordinary serial ports.

**ch32rv's discovery does not open ordinary serial ports** (opening resets some boards through DTR, sends characters to
targets that are not OEP, and conflicts with other tools' exclusive opens). There is no host-side learning (showing a
port from then on once it has been opened).

| What it lists | Condition | Contents |
|---|---|---|
| `wchlink://<serial>` | LinkE (`1a86:8010` / `8012`) | USB descriptors only. The target is not looked up (LinkE's attach reconfigures the target's clock) |
| `oep://<probe>/<port>` | Probes enumerating over USB with a dedicated PID (the P4's HS port, RP2350; OEP has a PID from pid.codes), and TCP probes found by DNS-SD | One per labelled port. Probes without named ports are not listed (`oep://<probe>` points at the probe itself and selects no port). Reads the settings' labels without a lock |
| `ch32rv-hid://<topology>` | UIAPduino's bootloader (`1209:b803` / `b003`) | Shows the board name from boards.txt's `upload_port.0.vid/pid` |
| `ch32rv-app://<USB serial>` | A running sketch with CH32RVUsbDevice's DFU runtime | Only the sketch's USB descriptors; it is not opened |
| `ch32rv-isp://<USB position>` | A device waiting in the factory USB bootloader | Excluding LinkE's IAP |

OEP probes without a dedicated PID (a plain ESP32 behind a bridge chip, a P4 with only USJ) are not listed; users choose
the serial port.

OEP probes are identified by the project's USB ID **1209:4F45** (`usb` in oep-spec's registry) (oep-spec transports §3).
The ports within that device are determined by interface type (CDC is a serial port, vendor-class bulk is vendor bulk,
vendor-defined HID is HID). Interface and device strings (iProduct) are for display and not used for identification.
When a user names `oep://<unit_id>`, the device with the same USB serial number is opened and confirmed by describe's
unit_id.

The `<port>` of `oep://<probe>/<port>` is the port name (the `S` of the labels `S.N`; every level uses `a-z 0-9 - .`).
Addresses are written into sketch.yaml and pytest's `--port`, so readability comes first. Changing a label changes the
address. The third level, the target (`<family>-<UID in hex>`), is optional and is a check value, not a search key: when
given, the working connection confirms it is that unit before any side effect such as writing, and stops without doing
anything if it differs. discovery does not attach and does not know the UID, so the IDE default goes up to
`oep://<probe>/<port>`. Write the target in the settings when a fixture should pin a unit.

### 3.4 Choosing the port

Upload and monitor follow the same rule ("resolution" in oep-spec host guide §5.3). The probe and port are narrowed
using only information known without attaching: discovery's unit_id, the port name, and whether the port has the wire the
target family uses (swio for V003, rvswd for L103 / X035). **If not exactly one remains, stop** (0 is not found, 2 or more
is ambiguous; a list is shown). It does not attach to search for a port that matches the board's family. The family is
used only for narrowing by wire and for the fail-closed check after attaching (ch32rv's `--chip`, the monitor's `chip`).

- A probe with named ports: name it with `oep://<probe>/<port>` (choosing discovery's IDE port is the least confusing).
  If no port has that name it stops (ch32rv exit 10, with the list of ports). Addresses are always written in full (there
  is no `any`).
- A probe without named ports: addresses cannot select. Give pins directly with ch32rv's
  `--pins swdio=<pin>,swclk=<pin>` (`swio=<pin>` for one wire), combined with `oep://<probe>` (the probe itself).
- When given the path of a serial port of a probe without a dedicated PID, it uses the named port if there is exactly
  one (a convenience of the tool). With 2 or more it stops (with a list); then choose `oep://<probe>/<port>`.
- The route to the same probe is chosen with the address's `?via=` (`usb`, `bulk`, `hid`, `cdc`, `net`,
  `tcp:<host>:<port>`, `tty:<path>`; oep-spec host guide §5.3). Network probes use `oep://<probe>/<port>?via=net`, and
  `?via=tcp:<host>:<port>` when mDNS does not reach. `via` is not part of the location; without it the host chooses.
- Pins come from the port's labels `S.swdio` / `S.swclk` / `S.swio`. With a wire whose pins the host chooses and no labels,
  it stops; it does not scan for a pair.

## 4. Principles for the probe's serial port

### 4.1 Always accepts OEP; everything else goes to the console

1. Transports that look serial (USB CDC, USB-Serial/JTAG, UART bridge) always accept OEP frames. Bytes outside frames
   are where the console-passthrough console flows (nothing flows without the setting).
2. On probes with vendor bulk / HID, the host speaks OEP there (the order in oep-spec transports §3). In practice only the
   console flows on CDC, but it does not stop accepting OEP (Web Serial and environments without permissions can speak
   over CDC).
3. Requests from any transport share one session and lock (oep-spec transports §3).
4. There are no boot modes (setup / debugger). Settings are made on the same port and take effect at once. No restart,
   and no way back to setup is needed.

### 4.2 Frame format and sharing rules

- Every transport that looks serial uses **COBS + CRC-16/CCITT-FALSE, delimited by 0x00** (as UART). `length(u16)
  message` is only for vendor bulk and HID (and TCP). COBS adds 1 byte per 254; CDC is used only for control, so the
  difference does not matter.
- PC → probe: on 0x00, buffer until the next 0x00 and decode; if the CRC matches it is OEP. If not (or after a 200 ms
  gap), the buffered bytes go to the console. Bytes other than 0x00 go to the console at once.
- probe → PC: responses and pushes are `0x00 <COBS> 0x00`. **One send queue per serial port** (units are whole frames or
  console chunks of about 64 bytes; one writer emits them unsplit; frames may go before chunks, chunks keep their order;
  chunks are read from the positioned stream so none need be dropped). The current Endpoint writes straight to `Serial`,
  and `HardwareSerial::write` only locks per call, hence this form.
- **Raw forwarding stops only on the serial port where requests from the lock-holding session arrive.** When a session
  is on another transport, that serial port's raw forwarding does not stop. Bytes outside frames from the PC during a
  session are discarded.
- When the session ends (`end`, lease expiry), raw forwarding resumes **from where it stopped** (from the oldest byte if
  it overflowed).
- Client: bytes outside frames are discarded as noise, and missing responses are judged by timeout alone.

### 4.3 Exclusion and taking the lock

- **OEP tools always open serial ports exclusively** (`TIOCEXCL` on Linux / macOS; Windows is exclusive anyway).
  Without exclusion, response bytes go to another process and the route does not work at all. `arduino-cli monitor`
  already uses TIOCEXCL.
- **On a probe whose only transport is one serial port**, once it opens exclusively the previous owner is dead, so the
  lock may be taken with force on the spot.
- **On a probe with several transports**, read the owner and remaining lease with `lock_state`, wait out only the
  remainder (up to a few seconds), and if the owner keeps renewing, fail naming it. Force only when the user asks.
  Interactive tools use short leases (2-3 s), pytest long ones (10 s, renewed).
- "Only one serial port" is judged from **fn 0 describe's list of routes** (a new tag; a list of kinds: UART bridge / USB
  CDC / USB-Serial/JTAG / vendor bulk / HID / TCP). USB enumeration is used only so discovery can group ports per probe.

### 4.4 Preventing probe restarts

| Port | How to stop it |
|---|---|
| P4's USB-Serial/JTAG | `USB_UART_CHIP_RST_DIS` (bit2) of `USB_DEVICE_CHIP_RST_REG`. arduino-esp32 3.3.12's HWCDC has no API |
| TinyUSB's CDC (`USBCDC`) | `enableReboot(false)` (stops the DTR / RTS sequence and the 1200 baud touch) |
| EspUsbDevice's CDC (P4's HS) | Does not have it |
| Classic ESP32's UART bridge | A circuit, so firmware cannot stop it. Opening with both DTR and RTS on does not restart (`arduino-cli monitor`'s default) |

### 4.5 Link speed

UART bridge probes start at 115200, and the broker raises it to **500000** with port_speed (oep-spec link §3). Faster
speeds are tried only when the user sets `CH32RV_PORT_SPEED` (a CH340 passed the check at 921600 but corrupted long
responses on every upload; 500000 held on it and on a CH552). After the host has been silent for a set time, the probe
returns to its boot speed. On USB CDC / USJ the baud rate is only a number passed along and does not matter.

## 5. Configuring the OEP probe

### 5.1 Flow

1. Open the probe in the browser settings page or with `oep config` (in the OEP repositories). The same OEP over any
   transport (describe, session, probe.config).
2. Label pins per port (`S.swdio` / `S.swclk`, `S.swio`, `S.nrst`, fixture UART `S.rx` / `S.tx`). Labels are saved in the
   probe, so every host sees the same names. A label names a "place", not a "chip", and is not changed when the chip is
   swapped.
3. Set `console-passthrough` on serial ports whose console should show in a plain terminal (below).
4. `save`.

### 5.2 console-passthrough

- A probe.config item. The key is the serial port (the number of an fn 0 transport); the data are wire_fn, swdio, swclk,
  max_speed, console_fn, mechanism. Example:
  `oep config console-passthrough <port> 0 oep.wire.swio 16 --console oep.target.console --mechanism dmseq --save`.
- Only while no session request comes from that port and no session holds those pins, the probe makes a non-halting
  attach and streams the console to the port. When a session comes, the passthrough steps aside first. The monitors of
  the IDE and pytest are attached by ch32rv itself (a broker session).
- Retries: for swio, at intervals the probe decides. For rvswd, wake may reset the target, so only once each time the
  conditions hold. There is no setting for the retry interval.
- How rvswd rests is decided by the probe from target_id (oep-spec debug §3.1; CH32L103 is low). The per-port setting
  `rvswd-rest` can turn it off.
- Fixture UART pins are planned from the port's `rx` / `tx` labels.

## 6. Ties to the IDE

### 6.1 monitor

- This platform's pluggable monitor for protocol serial is **ch32rv** (`pluggable_monitor.pattern.serial`). Whether
  LinkE's CDC, an OEP probe's serial port, `wchlink://` or `oep://`, the monitor process is ch32rv. DESCRIBE's `source`
  (auto default / uart / sdi / dmdata / dmseq / rtt) stays at ch32rv's default (auto). No board default
  (`monitor_port.<protocol>.source`) is passed. IDE 2's Serial Monitor window shows only the baud rate of the monitor's
  settings (confirmed in the Windows IDE).
- ch32rv's monitor, for OEP probes (and sources using LinkE's debug port), receives the console stream **as a broker
  client** and passes it to the pluggable monitor's TCP (§7.2).
- Settings precedence is `--config` > the profile's `port_config` > the board default (boards.txt
  `monitor_port.serial.<id>`). With `-m <profile>`, the top-level `default_port_config` does not apply. Keys the monitor
  does not declare in a profile make arduino-cli stop with exit 7.
- The board defaults have no `monitor_port.<protocol>.chip`. ch32rv's monitor uses chip only for the check after
  connecting, and decides how to read from the connected chip's ID. IDE 2 saves monitor settings per board, port and
  protocol and prefers them over the menus, so passing the Part Number would make OPEN fail the check after switching to
  another part. chip affects wire choice only when OEP's port labels do not settle one wire or two, and bench ports are
  settled by labels.

### 6.2 What ch32rv's monitor needs

- DESCRIBE's key is `port_description`, and the key of enumerated values is `value` (singular).
- It accepts a serial port's path as the address and looks up the Link / probe from `probe list`'s `ports`. Source
  `uart` is CDC passthrough.
- **It always ends on stdin EOF** (arduino-cli can die without sending CLOSE / QUIT, and the tool is in another process
  group, so killpg does not reach it either; closing stdin delivers CLOSE but not QUIT). When it fails (connection lost
  and so on), it streams the reason as a data line before ending (arduino-cli does not show the tool's stderr and ends
  with exit 0).
- Returning an error to OPEN makes arduino-cli exit 1 with the tool's message on stderr.

## 7. The pytest tools

### 7.1 Family

```text
pytest-embedded
 ├─ pytest-embedded-arduino-cli            upload / monitor
 │   ├─ pytest-embedded-arduino-cli-ch32rv  ch32rv's path, WCH-Link lock names (probe:<serial>), ch32_uart
 │   └─ oep-client-python[pytest]           oep_host, oep_uart, port_memo, lock names probe:<unit_id>, RP2040 flashing hook
 └─ pytest-embedded-wireskein              ws_run per test, recordings in the log directory, verify at teardown (imports wireskein)

oep-client-python   a pure module (pip). Hands captures to a recording sink (callback); does not depend on wireskein
wireskein           a pure module (pip). runlog uses only the standard library, verify uses numpy
```

- conftest holds settings only. Tying the ch32rv plugin to the wireskein plugin (`oep_host`'s captures to `ws_run`) is
  optional, only when both are installed.
- **The runtime stays `dut`; only when the profile's platform has its own monitor (`pluggable_monitor.pattern.<protocol>`)
  does it automatically receive through a child process `arduino-cli monitor -m <profile> -p <port> -l serial --quiet`**
  (placed behind `dut` as a pyserial URL handler). No `pdut`. An escape hatch pinning pyserial is an option. No markers.
  Calling the tool directly is not offered even as an option. Closing closes stdin, waits a little, and sends SIGTERM if
  it does not end. stdout EOF without stdin closed is an abnormal end.
- The information needed for the decision comes from arduino-cli (`pluggable_monitor.*` from
  `compile --show-properties --profile <p>`; `board details -b` does not take a profile and is not used). No fqbn needed
  (`-m <profile>` with cwd = sketch).

### 7.2 Broker

**Only the broker** holds the probe's transport and session. Every ch32rv command (upload's flash, monitor, gdb, one-off
read / reset) and pytest's `oep_host` are **clients** of the broker.

- The broker is **a process that is nobody's child** (ch32rv starts it detached, with stdio discarded), one per probe. A
  client asks to "connect to this probe's broker", starting it if there is none (races to start are settled to one by a
  lock in the per-user runtime directory, as with DeviceLock). **It ends 3 s after the last client leaves** (keeping the
  session and the raised speed between the IDE closing the monitor and starting an upload, and no longer).
- The interface is TCP on 127.0.0.1, accepting OEP frames (the spec's TCP form) and bundling them into one session with
  the probe. It rewrites corr per client, absorbs clients' `open` / `end` without passing them to the probe, keeps a
  ledger of each client's resources (connections, plans, streams, halted harts), and releases only that client's share
  when it disconnects. Where it listens is in the runtime directory (ch32rv's internals; users ask
  `ch32rv broker endpoint --probe <sel> --json`).
- **The same whatever the start order.** The IDE can start debugging with the monitor open and open the monitor during
  debugging (§10), so the monitor and the gdb server become clients of the same broker whichever comes first. The same
  with three or more. No promotion or hand-over (when a client falls, only its resources are released).
- One-off commands take the same path (there is one path).
- LinkE likewise: the broker holds LinkE's debug port (vendor), and gdb and monitors such as dmseq can be used at once.
  The uart-source monitor uses only CDC (exclusive with TIOCEXCL), so it does not connect to the broker or take the probe
  lock.

On the pytest side:

1. upload / monitor: pytest-embedded-arduino-cli → arduino-cli → ch32rv (client).
2. Fixture: oep-client's pytest plugin makes `oep_host`. It finds the broker by OEP's standard (oep-spec host guide §7.1 /
   §7.2: `oep.probe.share`, per-user `oep/brokers/<unit_id>.json`), and when ch32rv's monitor holds the probe it waits up
   to the ini's `oep_broker_wait` seconds for that broker to appear. ch32rv's broker uses the same standard. The probe's
   serial port must not be opened as the plugin's peers (pyserial would grab it).

No spec change (the probe still sees one transport and one session).

### 7.3 How the bench installs the platform

The bench (`tests/run_hardware.py`) symlinks the working tree into each test's `user/hardware`, and points
`platform.local.txt` at pinned versions of ch32rv and ch32rv-toolchain (fetched by `tools/index/fetch_tools.py`;
`CH32_TEST_CH32RV` and `CH32_TOOLCHAIN_BIN` switch to other versions). The "install from the index" check users would
do runs before a release with `tools/index/install_check.py` (it builds archives and an index, serves them on loopback,
and runs `core install` into a fresh data directory).

## 8. ch32rv's scope

Upload, debug, the monitor for people, discovery, the broker. Even for OEP probes `ch32rv gdb` provides a gdb server (DM
operations sit on `DtmAccess`, which the OEP transport implements). The broker tracks the resources of clients holding
sessions long (the gdb server) per client, and the gdb server is a broker client too (§7.2). It does not mediate
captures or fixtures (during tests, pytest's `oep_host` speaks OEP directly through the broker).

## 9. Open questions

- Whether a detached broker survives on Windows / macOS (whether the IDE / arduino-cli kill children together through job
  objects and the like). Confirmed on Linux (§10).
- Checking on Windows / macOS how ESP32-family probes reset when their port is opened (end of §10).

## 10. Confirmed facts (the basis of the rules)

- On Linux ttys, `TIOCEXCL` makes a second open fail with `EBUSY`, also while `arduino-cli monitor` has it open. root
  passes through.
- Classic ESP32's UART bridge does not restart when opened with both DTR and RTS on, and restarts when opened with both
  off. `arduino-cli monitor` defaults to dtr=on, rts=on.
- CH32 debug lines do not overcome the probe's internal pulls and look the same as unconnected pins (X2). The time for a
  briefly driven pin to return through the internal pull did not differ between connected and unconnected pins either. A
  non-halting attach does not disturb a running application at 0.5 µs resolution and takes about 170 ms (X3).
- arduino-cli 1.3.1: without `upload.protocol` on a board, a plain upload says "A programmer is required".
  `upload.tool.<protocol>` and the port's properties (vid / pid / serialNumber) can decide the route. Custom discovery is
  `pluggable_discovery.<id>.pattern`, a custom monitor `pluggable_monitor.pattern.<protocol>`. With ch32rv's discovery
  registered, 7 LinkEs were listed as `wchlink://<serial>`, and `upload -p wchlink://…` wrote without a programmer.
- Pluggable monitor: control with the tool is on stdio, data on TCP (on OPEN <host:port> arduino-cli listens and the tool
  connects). A child process `arduino-cli monitor --quiet` is byte-transparent both ways (0x00-0xFF, CR / LF), 0.4 ms
  latency from tool to pytest, about 1 s from start to the first byte (0.8 s with `-l serial`). Bytes written to stdin
  before OPEN are not discarded and arrive in order right after the data connection (the same with OPEN delayed 2 s).
  With stdin at EOF it only enumerates settings and exits 0 without opening a session. The tool is started twice, once
  for enumeration and once for real, in another process group. Closing stdin delivers CLOSE (no QUIT) and it exits 0 in
  0.02 s. The key of DESCRIBE's enumerated values is `value`. DESCRIBE's `protocol` is checked against the port's
  protocol; if different it exits 1 before OPEN with "invalid monitor protocol 'serial': only '…' is accepted" (the
  `--describe` display passes). Settings precedence is `--config` > the profile's `port_config` > the board default;
  with `-m` the top-level `default_port_config` does not apply; only changed settings are CONFIGUREd; undeclared keys
  exit 7. An OPEN error gives exit 1 + stderr; a tool falling during a session gives stdout EOF + exit 0 + no stderr. With
  `-m`, the platform.txt read is the profile's copy (`~/.arduino15/internal/`). An OPEN reply 6 s late still works, but
  9 s late it closes right after the data connection without error (exit 0). If the tool does not reply,
  `Port monitor error: timeout waiting for message` with exit 1.
- Arduino IDE 2.3.10: before an upload it pauses the monitor (`notifyUploadStarted` → pause), but starting a debug session
  (`startDebug` → `arduino.debug.start`) does not touch the monitor. Debugging can start with the monitor open, and the
  monitor can be opened during debugging.
- Linux: a detached child (double fork + setsid) started from the monitor tool arduino-cli launched survives arduino-cli's
  exit (another session, reparented to init), and arduino-cli's exit is not delayed.
- sketch.yaml's `default_fqbn` / `default_port` / `default_programmer` / `default_port_config` work without CLI flags.
  `compile --show-properties=expanded` returns `runtime.tools.*.path` resolved. On a platform installed through a symlink,
  tool dependencies are not resolved.
- Factory ISP: families with a BOOT pin, and families enterable only from software (V003 / V00x, X035 / X315). M030 has
  none. UART uses `57 AB` framing at 115200 (wch-protocols).
- ESP32-family probe ports do not reset on open or close with DTR left up (pyserial's default) (P4's USB-Serial/JTAG,
  classic ESP32 and P4 behind CH340, S3 behind CH343). Opening with DTR=0 resets because pyserial writes DTR first and RTS
  after, passing through RTS=1 / DTR=0 = EN low on the way. esp-idf-monitor drops RTS first and does not reset. RP2350
  (arduino-pico, USB by picosdk) does not reset with any combination; with DTR=0 only the CDC output stops. Not measured
  on Windows / macOS.
