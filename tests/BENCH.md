# The permanent bench

[日本語](BENCH.ja.md)

The permanent bench **as it should be**. How the scope is chosen is in the [test plan](TEST_PLAN.md), "How the scope of hardware checks is chosen". What is connected where today (port names, probes, records) is defined by the oep-bench ledger and the records in the probes' memo areas.

The grounds:
- Features per part: ch32-device-data's parts.csv (values from each datasheet's part comparison table).
- What the core supports: boards.txt, the peripheral table (docs/reference/peripheral-support.md), the USB list (docs/guide/usb.md).

## 1. How the DUTs are chosen

- **One per family, the part with the most features in that family, on OEP** (the 12 base DUTs), so that hardware runs through as many of the core's branches as possible.
- **Where core code branches by part, that part is on the bench too** (boundary DUTs): features whose presence changes by part within a series (Ethernet and so on).
- **Parts that differ only in capacity and pin count are checked by build** (CI's full build). No hardware for them.
- **Product boards are permanent.** They may share an OEP with the family's DUT.
- **Boards are evaluation boards with every pin brought out** (WCH's EVT boards and so on), so that as many lines as possible can be wired.

## 2. The 12 base DUTs

| Family | Part | Why (parts.csv) |
|---|---|---|
| V003 | CH32V003F4P6 or F4U6 | The largest 20-pin part, with SPI. Its 2 KB of RAM is the smallest of all series |
| V00x | CH32V006K8U7 or V007K8U6 | 64 KB / 8 KB, 31 GPIOs, OPA (the largest of V00x's 6 series) |
| V103 | CH32V103R8T6 | 64 pins, 3 USARTs, 2 SPIs, 2 I2Cs |
| V20x | **CH32V203RBT6** | Ethernet (10M), USBFS and USBD, 51 GPIOs. The core splits Ethernet by this part (section 3), so one board is both base and boundary. ETH works only at CPU Clock 120 / 60 MHz. V208 is not on the bench (BLE is not supported) |
| V205 | CH32V205VCT6 or RCT6 | 8 USARTs, USBHS (second generation), PD. VCT6 has 80 GPIOs |
| V30x | CH32V307VCT6 | USBHS (first generation), 1G MAC + 10M PHY, 2 DACs, 2 CANs |
| V4x7 | CH32V407VET6 or WEU6 | 10 USARTs, 2 USBHS, 10/100M Ethernet, 2 DACs. VET6 has 77 GPIOs (avoid RET6, which has one USBHS) |
| L103 | CH32L103C8T6 | 48 pins, USB host / device, PD, CAN |
| M030 | CH32M030G8R7 (C8T7 / C8U7 once an official board exists) | The only board on sale now. **G8R7 has no SPI**, so M030's SPI is build-only. C8T7 / C8U7 have 35 GPIOs, SPI and 20 ADC channels |
| X035 | CH32X035R8T6 or C8T6 | USB host / device, PD. R8T6 has 60 GPIOs |
| X3x5 | CH32X315MCU6 | 64 GPIOs, USBHS and USBSS (device), ADC1-4 |
| H41x | CH32H417QEU6 | 128 pins, USBSS, 10/100M Ethernet, HSADC, 2 DACs |

## 3. Boundary DUTs (code that branches by part)

| Part | Checked on hardware | Why |
|---|---|---|
| **CH32V203RBT6** | Doubles as the base V20x (section 2) | The core splits Ethernet with `CH32RV_PART_CH32V203RBT6`, and CPU Clock has "60 MHz (Ethernet on V203RB, no USB)". The datasheet writes "10M" only in the part table (CH32V203DS0), not in the series comparison |
| CH32V317WCU6 or VCT6 | 10/100M Ethernet | A driver path (`ETH_V317`) other than V307's (10M PHY) |
| CH32V002F4P6 and similar | The small side of V00x with 4 KB of RAM | A linker setting apart from V003's 2 KB. No hardware needed if the build is enough |

Checked by build only: V004 / V005 / M007, M103, X033, X305 (no SPI1), H415 / H416 (no Ethernet or SS), V303 (no USBHS), V467, V407RET6.

## 3.1 Pin conflicts on development boards

Judged from the part's pins (pinout.csv: whether each I2C, SPI and USART instance has a route clear of the debug, USB and crystal pins).

| Board | Result |
|---|---|
| V003, V006, V103, V205, V307, V407, L103, X315, H417 | Every I2C, SPI and USART instance has a free route |
| X035C8T6 / R8T6 | SPI and USART have free routes. **Units whose lot number has 0 as the 5th digit from the end cannot use I2C or ADC ch3 / 7 / 11 / 15** (the datasheet and device-data's errata `x035-adc-ch-i2c-unavailable`). Enabling I2C1 drives SDA high and the peer cannot ACK. A broken ADC channel returns the previous channel's value (IN3 gives IN2's, IN7 gives IN6's). IN15 (VREFINT) is broken too. The bench uses a unit whose digit is not 0, with PA10 / PA11 on the probe |
| X035F8U6 (WeAct) | **I2C cannot be tested.** Its routes are only on USB (PC16 / 17) or the two-wire debug (PC18 / 19). There is no USART1, and USART3 conflicts with debug |
| M030G8R7 | **No SPI.** I2C1 and USART1 can each use only a route through PB6 (a crystal pin) (debug is single-wire, so PA2 is free). The board must have no crystal, and I2C and a UART console cannot be wired at once (with the console on DMSEQ, I2C can take it) |

Seeing M030's SPI on hardware needs a K8U7 / C8T7 adapter board or the official board.

**Check in the schematics:** no parts on the route pins, whether CC pins are brought out (PD), whether there is an HSE crystal (first-generation USBHS), whether there is an SS connector, how many USB ports there are.

## 4. Product boards

| Board | Covers |
|---|---|
| UIAPduino Pro Micro CH32V003 V1.4 | The product's pinout, HID upload (ecosystem) |
| WeAct CH32X035F8U6 | PD sink, parts without USB host such as F8U6 |
| M030 motor board (CH32M030G8R7) | Only tests that drive no pin (upload and self tests; its record's defect `m030-motor-stage` loses `gpio-drive`) |

Stand short names and profiles are in tests/hw/profiles.toml (the oep-bench ledger's short names). On series with a general stand, a product board covers only upload and what is particular to that board. Pins the board reserves are not used. Other product boards are added when wanted.

## 5. OEP assignment and wiring

### Lines per DUT (standard)

| Line | Count | Label |
|---|---|---|
| Debug | 1-2 | `swio`, or `swdio` / `swclk` |
| Reset | 1 | `nrst` |
| Power switching | 1 | `power_hi` and so on (the current name) |
| Console UART | 2 | `rx` / `tx` |
| Peripherals | about 10 | `<port>@<pin>`, lines with a role `<port>.<role>@<pin>` (table below). GPIO in/out 2 (one of them a timer pin), a second UART 2, I2C 2, SPI 4, ADC 1 |

About 16 lines per DUT. I2C pull-ups sit on the board side, switchable.

The pins worth adding per stand so tests do not skip are collected in [The preferred OEP wiring (per family)](BENCH-WIRING.md) (written by `tests/bench_wiring.py` from the probe's labels and device-data).

### Label rules

- Labels take the forms of OEP's host guide §5.3: `<port>@<pin>`, `<port>.<role>@<pin>` and `<port>.<role>`. The port is the `<port>` of the address `oep://<probe>/<port>`; the pin is the DUT's pin name in lower case (`pa10`).
  - `<port>@<pin>`: a line to that DUT pin. Any test may use it; the gpio test drives it both ways. The signals tests (analogWrite, Servo, tone, interrupts, timer input) and spi, softspi, wire and softwire also pick pins from these lines (PWM and timer input: lines the DUT says are timer pins in the variant's table; hardware SPI: the default SCK / MISO / MOSI the DUT reports plus a remaining line as CS; SoftSPI: 4 lines; Wire: the default SDA / SCL the DUT reports; SoftWire: 2 lines that are not Wire's; the second UART: a variant route with both pins labelled; ADC: lines the DUT says are ADC channels). No role label is needed.
  - `<port>.<role>@<pin>`: also a line to a pin, which a test uses in that role (table below). The pin is written, so the gpio test can find this line too.
  - `<port>.<role>`: debug and reset (`swio` / `swdio` / `swclk` / `nrst`), console (`rx` / `tx`, seen from the OEP side; the names oep-client's pytest plugin `oep_uart` reads), power (`power_hi` and so on). Not test lines (even with a pin written, the gpio test does not drive them).
- One label per line.
- **The probe's labels are the only source of truth for wiring** (a test target is named by its address alone, and facts about a unit that labels cannot carry live in the records of the probe's memo area; "Hardware contracts" in the [tests README](README.md)). When the wiring changes, fix the labels. A test looks for its role labels and skips when some are missing (`tests/instrumented/bench_lines.py`).

### Role names

A role is `<feature>_<signal>`, the signal named as seen from the DUT. A line to an outside part ("Part" column "yes") is also run to a probe channel and labelled. That probe channel stays an input, and the gpio test does not drive it.

| Feature | Required roles | Optional roles | Part | Test |
|---|---|---|---|---|
| SD card over SPI | `spisd_sck`, `spisd_miso`, `spisd_mosi`, `spisd_cs` | | yes (card) | sd |
| SD card over SDIO | `sdio_ck`, `sdio_cmd`, `sdio_d0` | `sdio_d1`-`sdio_d3` (tests 4 lines) | yes (card) | sd |
| CAN | `can_tx`, `can_rx` | | yes (transceiver) | periph (no test through a transceiver yet; fails when labelled. CAN itself is tested by selfapi's loopback) |
| I2S | `i2s_ck`, `i2s_ws` | `i2s_sdo`, `i2s_sdi`, `i2s_mck` | yes | The current test (spi.i2s) has the DUT find its pins among plain lines and does not read this role |
| ARGB (WS2812 and so on) | `argb` | | yes (LED) | signals (rgb-led-hardware, on V4x7's and X3x5's ARGB pins; the probe only reads) |
| RS485 | `rs485_tx`, `rs485_rx`, `rs485_de` | `rs485_re` | yes (transceiver) | periph (no test through a transceiver yet; fails when labelled. DE itself is checked by uart.rs485 on plain lines) |
| QSPI | `qspi_sck`, `qspi_cs`, `qspi_io0`, `qspi_io1` | `qspi_io2`, `qspi_io3` | yes | The current test (periph.qspi) has the DUT find its pins among plain lines and does not read this role |

When adding a role, change this table and `ROLES` in `bench_lines.py` together. A test that does not exist yet fails with "no test yet" when the labels are there (the sign that the bench is ready). USB PD's CC lines go to the charger and are not run to the probe, so they are not listed (the pd test is manual).
- Whether the upload reached the right unit is not checked from the probe's connection (connecting can disturb operation, as on V205). The test sketch returns its build ID in the READY answer, and that is matched.

### P4 assignment

- There are enough P4s, so **the split is decided while wiring**.
- Given the line count, **up to 2 DUTs per P4** as a guide (about 16 lines each).
- Families with many pins (V307, V407, H417, V205, X315, V20x) get one each.
- So that multi-port setups run every day, **at least one P4 carries 2 DUTs** permanently (built from the low-pin V003, V00x, M030 and product boards). Bugs that appear only with several ports on one P4 (choosing the port, looking up labels, plans or state left by the previous port's test, handing over the session when switching ports) get no chance to show otherwise.
- What tests keep to when sharing a P4:
  - A test reads only its own port's labels. It does not change other ports' lines or probe-wide settings.
  - A plan is held only during the test and always released at the end (other ports' tests follow).
  - Setups using several ports of the same P4 at once within one test (communication between two DUTs and so on) are kept separately as peer tests.

## 6. Ecosystem (upload, start-up, update)

A small group apart from the permanent OEP stands.

| Route | DUT | Needs |
|---|---|---|
| WCH-LinkE (firmware 2.22) | 2-3 boards such as V307, X035 | A LinkE, the UART wired to the Link |
| WCH-LinkE (firmware 2.12) | 1 board | To see version differences. Upgrading with WCH's tool loses it, so keep it un-upgraded if it is kept |
| WCH-Link (CH549) | 1 board | The old Link's behaviour (hand-over in units of about 16 bytes) |
| USB ISP | X035, L103 and others | A way to operate BOOT and RESET (P4 GPIOs may help, but the P4 does not write on its behalf) |
| USB DFU | H417 | The route for writing with SS plugged in |
| Product HID | UIAPduino | — |

## 7. Peers and equipment

**The permanent bench has fixed wiring, and peers are microcontrollers as a rule.** Checks against a PC (OS drivers, ISP write round trips and so on) sit outside the permanent bench. USB peers are microcontrollers so that test conditions do not depend on the PC's OS and drivers (the current PC keyboard test detaches the HID kernel driver so input never reaches the PC).

- Peer microcontrollers are also written from OEP over SWD, and test commands and results go through OEP.
- The peer's USB port is dedicated to the DUT.
- No VBUS; DUT and peer both run on 3V3. A Pico takes 3V3 on its 3V3 pin with 3V3_EN to GND, or 3.3 V into VSYS (check the datasheet before adopting). CH32RVUsbDevice does not look at VBUS, so the D+ pull-up alone makes the connection. Test sketches set `config.selfPowered = true`.
- Behaviour depending on VBUS cannot be tested (the libraries have none today; VBUS detection would need its own check).
- Plugging and unplugging is replaced by the DUT's `end()` → `begin()` and a port reset on the peer side. Suspend is the peer stopping SOF and waking it.
- Adding a class: enumeration, one round trip and declaring it together with other classes are enough. Isochronous transfers (audio, video) also measure throughput and drops.
- Adding a series: dcd, PHY and clock differ per series, so check up to large transfers both ways, plugging, suspend/resume and switching to the bootloader.
- Device tests against the PC are `tests/instrumented/usb` (`--case usb`, the host side being the PC's `PcUsbHost`); tests against microcontrollers are [tests/peer/usb](peer/usb/README.md) (Pico, ESP32-S3 / P4, a CH32RV host). The write round trip through the factory USB ISP is `--case usb-upload` (from the app port, the serial port and the ISP port; only series whose software can enter the ISP).

| DUT port | DUTs that have it | Peer |
|---|---|---|
| RJ45 (Ethernet) | V203RBT6, V307, V407, H417 | A switch and DHCP; a peer microcontroller (another DUT with Ethernet) or the permanent PC |
| USB FS | V103, V20x, V205, V307, L103, M030, X035, H417 | **On the permanent standard bench, always a Pico** (peer for host and device; peer sketches made with arduino-pico's Adafruit TinyUSB). **One X035 is paired with an ESP32-S3** (using the usb-peer tests and EspUsbHost / EspUsbDevice as they are, to check interoperability with the ESP32 USB stack once) |
| USB HS | V205, V307, V407 (2 ports), X315 | **Not decided whether to test permanently** (a P4 peer per DUT would be needed, so it may be left out). If tested, an **ESP32-P4** (a unit apart from OEP; EspUsbHost / EspUsbDevice support both host and device on the P4's HS). **H417's HS is not tested permanently** (it shares pins with SWD and is hard to verify, so manual tests only) |
| USB SS | H417, X315 | **H417 against H417.** With the DUT as device, the peer H417 is the SS host; with the DUT as host, the peer H417 is the SS device. X315's SS is device only (peer: an H417 host). While the core's SS host is a draft, the device is tested against the PC (usb-ss-iso) and the host by hand with a commercial USB 3.0 stick |
| USB-C CC (PD) | X035 (whether to put it on the permanent bench is not decided) | PD is a manual test as a rule. If permanent, **X035 against X035**, one made a source by removing its CC resistors (R4 / R5 on the WeAct board), for a sink-and-source peer test. PD on L103 / V205 / X315 / H417 / M030 is manual |

- **Finish the core's USBSS host** (a draft now). Without it, H417-against-H417 SS tests have no peer.
- **ESP32-P4s are used by revision.** OEP chooses a profile when flashing (oep-probe's `esp32p4` = ChipVariant `prev3`, `esp32p4x` = `postv3`), so they may be mixed. Peers (HS partners and so on) are **fixed to P4X (revision 3 or later)** to keep one profile for the peer sketch, and older P4s go to OEP. Check that EspUsbHost / EspUsbDevice work on a P4X before making it a peer.
- With H417's USBHS lines disconnected, it can be written over SWD (PB8 / PB9 are shared with USBHS), so DFU is not needed even with the SS port plugged in ([The H417 bench](../docs/dev/h417-bench.md)).
- Power switching is replaced by resets from OEP (NRST / debug lines); no power switches are added to the permanent bench.
- For absolute ADC / DAC values, check whether OEP's `oep.fixture.analog` is enough; if not, a voltage source and a DMM.

## 7.1 Destructive tests

**Tests that can harm the chip, such as flash endurance, protection (read protection, write protection) or overvoltage, are never done on bench chips.** A broken bench chip takes away all testing of its series. Do them only after preparing a dedicated chip (board) that is not on the bench.

Chips harmed so far:

| Chip | Where | What was done | Effect |
|---|---|---|---|
| V003 F4U6 (find its current place in the oep-bench ledger) | The last 64 B (0x08003FC0-) | Erased and written about 149,000 times (rated 10,000). No failure had appeared yet | Normal uploads and running are fine. Tests of the store area hit this page, so they run on the other V003 (F4P6) |

## 8. Open decisions

1. **M030** moves to C8T7 / C8U7 once an official board exists. **V317** depends on how far its Ethernet (10/100M) is to be seen on hardware.
2. **The P4 split** is decided while wiring (up to 2 DUTs each).
3. **Whether to keep LinkE 2.12** (upgrading removes the means of checking version differences).
4. **Choosing evaluation boards:** every pin brought out, USB, RJ45 and CC brought out, power switchable from outside.
5. **Whether to test USB HS permanently** (a P4 peer per DUT).
