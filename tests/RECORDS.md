# Records in the probe's memo area

[日本語](RECORDS.ja.md)

The rules for the records this core's hardware tests keep per port in an OEP probe's memo area: names, content shape, the shape of each member, how to read and how to write.

The memo area itself and the rules common to every host are in oep-spec's [interfaces/oep-if-memo.ja.md](https://github.com/Open-Embedded-Probe/oep-spec/blob/main/interfaces/oep-if-memo.ja.md) (§1-§3 normative, §4 how hosts use it). This page builds on that §4 and defines this core's share (`io.github.ch32-riscv-ug.arduino/…`). Other host implementations reading the same records take this page as the definition too.

The checks are implemented in [harness/records.py](harness/records.py); choosing test cases from the records is `choose_cases` in [harness/place.py](harness/place.py). When this page and the code disagree, the code is fixed to match this page.

## 1. What goes there

Only **facts that differ per board and cannot be read from the devices**: which board model is on the port, what is wired besides the probe's lines, where the DUT's USB goes, and defects of that board alone.

What does not go there:

- **What the probe can say**: lines and the pins at their ends (the probe's labels `<port>.<role>`, `<port>@<pin>`).
- **What the chip can say**: part number, UID, chip ID (`ch32rv target info`). Only `part` (§3), for when the chip ID does not settle the part number, is kept.
- **What is the same per model or series**: parts on a board model and peripherals per series are held by the tests (code and tables).
- **Values that must be enforced**: the probe does not read the contents, so safety values such as "never drive this pin" go in the probe's settings (oep-if-memo §4.2).

The records are copies. Keep the correct contents on the host side too.

## 2. Names and how contents are written

Each port has two records.

| Name | Owner | Rules |
|---|---|---|
| `oep.probe.memo/port/<port>` | OEP (common to all hosts) | oep-if-memo §4.3; how this core uses it is §3 |
| `io.github.ch32-riscv-ug.arduino/port/<port>` | this core | §4 of this page |

- **The port name** is the `<port>` of the probe's labels in lower case (`X035` → `x035`). The whole name is at most 64 bytes (oep-if-memo §4.1); port names are at most 16 characters, so it fits.
- **No version number.** Members can be added at any time, and readers skip members they do not know. To change a member's meaning or shape, change the name (`…/port2/<port>` and so on). Never change the meaning under the same name.
- **Contents** are UTF-8 JSON whose outermost value is an object, written compactly without spaces (`{"board":"wch:CH32X035C8T-R0"}`). The size is within the probe's `max_object`; today's probes allow 2048 bytes.
- **When rewriting**, read and write inside a session holding the probe's lock, so no other host writes meanwhile. Change only the members given and keep members you do not know (other tools'). When the contents become empty, delete the object.
- **Dates** are `YYYY-MM-DD`.

## 3. `oep.probe.memo/port/<port>` (the common record)

The shape follows oep-if-memo §4.3. This core uses these 3 members.

| Member | Shape | How this core uses it |
|---|---|---|
| `target` | `<family>-<UID in hex>` (lower case, e.g. `ch32x035-1ff9abcd880ebc48`) | The unit that should be on the port. Before testing, the chip is read and matched; on a mismatch the run stops without writing anything. The same shape as the third part of an address (`oep://<unit>/<port>/<target>`). `<family>` is `ch32rv target info`'s `family` in lower case, not a part number (V203 / V208 are `ch32v20x`) |
| `part` | The part number as the maker writes it (e.g. `CH32V103C8T6`) | Written only when the chip ID does not settle the part. The run stops unless it is one of `ch32rv target info`'s candidates |
| `note` | string | A note for people. Tests do not read it |

Without `target`, matching is skipped with a warning.

## 4. `io.github.ch32-riscv-ug.arduino/port/<port>` (this core's record)

Every member may be left out. A missing member reads as "not written", not "the fact is absent"; tests that need it skip with the reason. Pins are the DUT's pin names in lower case (`pa5`).

### 4.1 `board`

The board model, written `<maker>:<model>`. The maker is lower case, digits and `-`; the model is alphanumerics and `.` `_` `-` `&` (e.g. `wch:CH32X035C8T-R0`, `weact:CH32X035-CoreBoard-V1.0`, `uiapduino:pro-micro-ch32v003-v1.4`, `wch:CH32F&V208W-R0`). The model is written as the maker writes it (the `&` of WCH's evaluation boards stays, so it can be searched with the same characters as the documents and the board's printing). Bench names (port names, profile names) do not use the model, so `&` never appears in shell or environment variable names.

Parts on a board model are held by the tests. Today only `uiapduino:pro-micro-ch32v003-v1.4` changes the cases (hid).

### 4.2 `supply`

Where the board's power comes from: `{"from": "probe" | "usb" | "other"}`.

- `probe`: powered from the probe. Cutting the probe's USB port also cuts the board's power. Includes power from a probe GPIO. The power case runs only then.
- `usb`: powered from the board's own USB.
- `other`: anything else (an external supply and so on).

### 4.3 `usb`

Where the DUT's own USB connector goes.

| Shape | Meaning | Cases run |
|---|---|---|
| `{"to": "host"}` | Connected to the host running the tests | usb, usb-classes, usb-media, usb-ss-iso, usb-upload (uploading from the app's USB; only series that can enter factory USB ISP) |
| `{"to": "host", "ss_only": true}` | The same, but the cable carries only the SuperSpeed lines (USB 2.0 lines cut or absent) | The same. usb's switches to ISP (dfu-detach, 1200 bps) are skipped (the ISP bootloader is USB 2.0 and cannot be seen) |
| `{"to": "esp32-s3", "serial": "<USB serial>", "mac": "<12 digits>"}` | Connected to a peer ESP32-S3 (full speed) | Each usb-peer case. USB host cases only on parts with a USB host |
| `{"to": "esp32-p4", "serial": "<USB serial>", "mac": "<12 digits>"}` | Connected to a peer ESP32-P4's OTG HS port (high speed) | usb-peer's device-side cases, and usb-peer-host / usb-peer-host-classes (the DUT as USBHS host). input and storage are skipped (no P4 sketch) |
| `{"to": "rp2040", "port": "<port>"}` | Connected to an RP2040 (Pico) on port `<port>` of the same OEP probe (full speed). A Pico on another probe is `"port": "oep://<unit_id>/<port>"` (for a DUT behind a WCH-Link and so on) | Each usb-peer case (except usb-peer-media: the RP2040 host has no isochronous) |
| `{"to": "ch32rv", "port": "<address>", "controller": "<port>"}` | Connected to the `controller` port of another CH32RV board. `port` is that board's address (`oep://<unit_id>/<port>[/<target>]` or `wchlink://<serial>`), `controller` a key named as in "Per-port shape" below | Each usb-peer case. In device cases the peer is the host, in host cases the device. Cases the peer's libraries do not have yet are skipped (below) |

`serial` is the USB serial of the port through which the ESP32 reaches this host (the USB-UART bridge's, or the USB-Serial/JTAG's); any host finds the ESP32 by it. `mac` is the ESP32's MAC as 12 lower-case hex digits without separators. At least one of the two is required. For bridges without a USB serial, such as the CH340, leave out `serial` and write only `mac`; the port is then found by board-identify's name (`/run/board-identify/by-id/<chip>-<mac>`), so only on hosts running board-identify.

The ESP32-P4 runs the same sketch as the ESP32-S3 (`tests/sketch_support/usb_peer/*/peer_s3`) with sketch.yaml's `p4_host` setting. Both start their answer lines with `S3 `.

**A CH32RV peer.** The peer board is found by its own address, like the DUT. run_hardware.py reads the chip of the `port` board with ch32rv (the record's `part` on that port when the chip ID does not settle the part), builds the peer sketch (`tests/sketch_support/usb_peer/*/peer_ch32rv`) for that board's fqbn using the `board` and `options` of that port's record, writes it to that address with arduino-cli, and talks over SerialDMSeq (`TEST_SERIAL_PORT_PEER_CH32RV`). If the `target` in the peer port's record differs from the chip, the run stops. `controller` goes into the peer sketch's build_opt.h (`PEER_USB_HOST_PORT` for device cases, `PEER_USB_CONTROLLER` for host cases). In device cases the peer is the host, so they are skipped with `usbd` or on parts without a host (X035F8U6 and so on). When the DUT side's port is set by a key, the test takes the connection speed from the slower port (3 for SS to SS, 1 if either is FS). The `usb` of the peer board's record may point back at the DUT (it is not followed).

**A hub in between.** Adding `"hub": "fs" | "hs-stt" | "hs-mtt"` to a peer shape (esp32-s3 / esp32-p4 / rp2040 / ch32rv) says there is a hub of that kind between DUT and peer (`fs` an FS hub; `hs-stt` / `hs-mtt` an HS hub with one transaction translator or one per port). Host cases check with the DUT's `where` that the peer is behind that hub (an FS peer behind an HS hub is reached by split). Without it, the peer is directly on the root port. It cannot be written for `{"to": "host"}`.

Cases the CH32RV libraries cannot serve as peer are skipped with the reason (`CH32RV_PEER_LACKS` in place.py). It is empty now: every case has a CH32RV peer sketch.

```json
{"usb": {"super_speed": {"to": "ch32rv", "port": "oep://30eda0e31108/h417-c", "controller": "super_speed"},
         "full_speed": {"to": "host"}}}
```

**Per-port shape.** On chips with several USB controllers whose ports go to different peers (H417's official EVT: a Pico on FS, the PC on SS), write a shape from the table above for each, keyed by the controller's name.

```json
{"usb": {"full_speed": {"to": "rp2040", "port": "rp2040-h417"}, "super_speed": {"to": "host", "ss_only": true}}}
```

- The keys are the core's names for choosing a port (`CH32RVUsbController`'s `FullSpeed` and so on, `CH32RV_USB_HOST_PORT_FULL_SPEED` and so on) in lower case: `full_speed` (USBFS / OTG_FS), `high_speed` (USBHS), `super_speed` (USBSS), `usbd` (V20x's USBD), `high_speed_2` (V407 / V467's second USBHS). V20x's two Full Speed controllers are told apart as `full_speed` and `usbd`.
- A key says only which controller. The cases that can run there (device only, or host too) are decided by the tests from the series data and the state of implementation (place.py's choose_cases). X315's `super_speed` is device only; H417's `super_speed` does both in hardware but the implementation is device only today (the host is a draft): the same key covers different ground by chip and implementation.
- usb, usb-classes, usb-media and usb-ss-iso run on the `{"to": "host"}` port; each usb-peer case runs on the port of a probe or other peer (esp32-s3 / esp32-p4 / rp2040 / ch32rv). run_hardware.py passes that port to the sketch (`USB_TEST_CONTROLLER` for devices, `USB_PEER_HOST_PORT` for hosts). A single shape leaves the series' default controller (`Auto`).
- Writing: `tests/bench_record.py set <address> --usb rp2040,port=rp2040-h417 --usb-port full_speed` (a CH32RV peer: `--usb ch32rv,port=oep://<unit_id>/<port>,controller=super_speed --usb-port super_speed`). Only the `--usb-port` port is rewritten and the records of other ports stay (a single-shape record is replaced by the per-port shape).

### 4.4 `parts`

Parts added outside the board: `{"<part>": {...}}`. Unknown parts are skipped.

**`sd`**: an SD card slot. `bus` says how it is connected.

| `bus` | Members needed |
|---|---|
| `spi` | `sck`, `miso`, `mosi`, `cs` |
| `sd1` | `clk`, `cmd`, `dat0` |
| `sd4` | `clk`, `cmd`, `dat0`, `dat1`, `dat2`, `dat3` |

Example: `{"bus": "sd1", "clk": "pa5", "cmd": "pa7", "dat0": "pa6"}`. Every member other than `bus`, `to`, `kind` and `note` is checked as a pin.

**`eth`**: the board's Ethernet port is on the same LAN as this host (with DHCP): `{"to": "lan"}`. The eth case runs only with this and a series that has Ethernet.

### 4.5 `pd`

The board's USB-C has a USB PD sink with a charger attached: `{"max_mv": <integer>, "vbus_pin": "<pin>", "vbus_ratio": <number>}`.

- `max_mv`: the highest voltage the board accepts (mV, 5000-48000). 5000 when left out.
- `vbus_pin` and `vbus_ratio`: the pin measuring divided VBUS and the divider's ratio, written together. With them, the contracted voltage is measured and checked.

### 4.6 `defects`

Defects of that board (that unit) alone: `[{"id": "<name>", "lose": ["<feature>", ...], "why": "<reason>"}]`.

- `id`: the defect's name, lower case and `-`, not clashing with others (e.g. `x035-adc-ch-i2c-unavailable`).
- `lose`: features that cannot be used. The current names and the cases they skip:

  | Feature | Cases skipped |
  |---|---|
  | `i2c` | wire |
  | `spi` | spi |
  | `uart` | uart |
  | `usb` | usb and every usb-peer case |
  | `sd` | sd |
  | `pd` | pd |
  | `eth` | eth |

  Other names may be written; they just skip no case today. Finer ones are written `<feature>:<number>` (e.g. `adc:3` for ADC channel 3).
  `pad:<pin>` (e.g. `pad:PB6`) takes that pin out of the test lines (`bench_lines.port_lines`: even with a label, no test drives or reads it). Used when a part on the board holds the pin (the 5.1 kΩ CC resistors of L103's evaluation board pull PB6 / PB7 Low).
- `why`: what was seen to decide it. Write the date too.

### 4.7 `options`

Board menu values needed when testing on that stand: `{"<menu>": "<value>", ...}`, with names and values as in boards.txt's `<board>.menu.<menu>.<value>` (e.g. `{"vio18": "3v3"}`).

- Tests put these into the fqbn before building and uploading. When `CH32_TEST_OPTIONS` names the same menu, it wins.
- A value not in boards.txt stops the run before touching the chip.
- Example: H417's official EVT (6-2) needs `vio18: 3v3` because the probe drives its VIO18 pins.
- Written with `bench_record.py set <address> --option vio18=3v3`.

### 4.8 `link_uart`

A field for WCH-Link ports only: which DUT pins the Link's UART bridge reaches. `{"tx": "<pin>", "rx": "<pin>"}`, `tx` being the DUT's TX (the Link receives) and `rx` the DUT's RX (the Link sends).

- A direction not connected is left out. With neither connected it is `{}`.
- The uart test checks the round trip with both, only the DUT's sending direction with `tx` alone, and skips with `{}`. If the pins differ from Serial's default, Serial is opened on those pins.
- A port without this field checks the round trip on Serial's default pins.
- The records of WCH-Link ports are written in tests/.env as `OEP_PORT_MEMO_<serial>` (bench_record.py handles OEP ports only).
- Example: nanoCH32H417 v1.0 (built-in LinkE; in the schematic, the Link's UART3 goes through SB3 / SB4 to PA10 / PA9) is `{"tx": "pa9", "rx": "pa10"}`. The M030 motor board has TX only.

### 4.9 `spi`

A field for OEP ports: the labelled line the spi test uses as SPI's CS, `{"cs": "<pin>"}`.

- If CS is a line running next to the SPI lines (SCK, MOSI, MISO) in the harness, it picks up their edges, short Highs get into CS, and the probe's SPI peer takes them as frame ends and restarts counting (it happened on 6-2 with PD6 next to PD7). The probe's channel numbers do not tell the harness order, so the record names a line that runs apart.
- Without this field the test chooses itself (a line apart as a DUT pin, then a probe channel apart).
- Writing: `tests/bench_record.py set <address> --spi-cs pa0`.

### 4.10 `peer_only`

When `true`, that stand runs only the cases that need a USB peer (the usb-peer family). Other cases are kept in the results as skips.

- Used for a second board of the same series placed for the peer attached to it. Example: X035's x035c8t6-s3 (the board with an S3 as peer). gpio, uart and the rest run on the x035c8t6-pico board, whose peer is a Pico.
- In an all-stand run, such stands are also listed with `--probe`; the record narrows the cases run there.
- Writing: `tests/bench_record.py set <address> --peer-only true` (remove with `--remove peer_only`).

### 4.11 `note`, `updated`

- `note`: a note for people. Tests do not read it.
- `updated`: the day it was last written (`YYYY-MM-DD`). `bench_record.py set` fills it in on every write.

## 5. Reading

- A name with no object (refused with `no_resource`) reads as an empty record.
- A broken object (bad crc, oep-if-memo §3) and anything that is not a JSON object read as empty with a warning. Rewriting fixes it.
- A record that fails the checks stops the run before touching the chip.
- Probes without a memo area and WCH-Links cannot hold records; cases that need records do not run.
- A WCH-Link's record can be written in tests/.env as `OEP_PORT_MEMO_<serial>`, JSON of the same shape as §4. `<serial>` is the serial of the address `wchlink://<serial>`; it applies to that Link only and passes the same checks (e.g. `OEP_PORT_MEMO_BC5F4B9807F7='{"parts": {"eth": {"to": "lan"}}}'`; uv's env-file reads it only in single quotes). The name belongs to oep-client's pytest plugin and follows from the WCH-Link's lock name `probe:<serial>`. A WCH-Link has no port record either, so the port record's `part` (when the chip ID leaves several) goes in the same JSON, with the same check (`'{"part": "CH32V103R8T6"}'`).
- An OEP port's record is on the probe. In the tests under tests/hw, oep-client's plugin reads it, and if tests/.env has `OEP_PORT_MEMO_<unit>_<port>` (upper case, `-` as `_`) that is used whole instead (with a warning if both exist and differ). The core checks the contents either way.

## 6. Writing and viewing

Use [bench_record.py](bench_record.py). `set` changes only the members given.

```sh
# view
uv run --project tests --locked --extra hardware python tests/bench_record.py show oep://80f1b2d835d6/x035c8t6-pico

# write (--target auto reads the chip and fills in target)
uv run --project tests --locked --extra hardware python tests/bench_record.py set oep://80f1b2d835d6/x035c8t6-pico \
  --target auto --board weact:CH32X035-CoreBoard-V1.0 --supply usb --usb esp32-s3,serial=58FA041040,mac=e4b063b49f2c

# remove a member
uv run --project tests --locked --extra hardware python tests/bench_record.py set oep://80f1b2d835d6/x035c8t6-pico --remove pd

# what runs on that port (seen without running)
uv run --project tests --locked --extra hardware python tests/bench_record.py plan oep://80f1b2d835d6/x035c8t6-pico
```

## 7. Examples

Port `x035f8u6-s3` of probe 30eda0e31108.

`oep.probe.memo/port/x035f8u6-s3`:

```json
{"target":"ch32x035-c016abcd283fbc5c"}
```

`io.github.ch32-riscv-ug.arduino/port/x035f8u6-s3`:

```json
{"board":"weact:CH32X035-CoreBoard-V1.0","supply":{"from":"usb"},"usb":{"to":"esp32-s3","serial":"58FA041040","mac":"e4b063b49f2c"},"note":"powered from the ESP32-S3's USB host port","updated":"2026-11-05"}
```

A defect, on port `x035c8t6-s3` of the same probe.

```json
{"board":"wch:CH32X035C8T-R0","defects":[{"id":"x035-adc-ch-i2c-unavailable","lose":["i2c","adc:3","adc:7","adc:11","adc:15"],"why":"lot digit 5 from the end is 0 (errata); I2C1 drives SDA high, the ADC channels read the previous one; confirmed 2026-11-03"}],"updated":"2026-11-05"}
```
