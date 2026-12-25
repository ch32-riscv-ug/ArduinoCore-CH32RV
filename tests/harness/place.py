"""A bench target from its address alone (the user's rule, 2026-11-04: the tests take only the address that ch32rv
takes, CH32RV_PROBE in tests/.env; no bench file).

  oep://<unit>/<port>[/<target>]   an OEP probe's port (oep-spec host guide §5.3)
  wchlink://<serial>               a WCH-Link

Every fact comes from where it is true:
- the probe: its USB device (found by its serial, which is the OEP unit ID or the Link's serial) and its hub port,
  the lines and pads of its labels, its memo records (records.py: board, parts, where the DUT's USB goes, defects);
- the chip, over the probe (ch32rv target info): part or candidates, UID, chip ID; the part from oep.probe.memo/port's `part`
  only when the chip ID leaves several, and only one of them;
- this repository: fqbn and clock from boards.txt, which series have which peripherals (coverage.toml's needs),
  which parts have a USB host (CH32RVUsbHost);
- the bench at run time: the DUT's own USB device by its serial (CH32RVUsbDevice's default is the UID), the ESP32-S3
  peer by its port's USB serial (the record's), a CH32RV peer by its own address, chip and records (peer_place).
Nothing is assumed: a fact that is not there leaves its cases out, with the reason."""
import json
import os
import pathlib
import re
import subprocess
import tomllib

from harness import records

REPO = pathlib.Path(__file__).resolve().parents[2]
SYSFS = pathlib.Path("/sys/bus/usb/devices")
BOARD_IDENTIFY = pathlib.Path("/run/board-identify/by-id")

# Which series run the USB device and host cases is coverage.toml's (usb-device, usb-peer-host); these are the parts
# of a host series without the host half or without USBFS (CH32RVUsbHost/src/internal/CH32RVUsbHostPort.h).
USB_DEVICE_ONLY_PARTS = ("CH32X035F8U6", "CH32X035F7P6", "CH32X035D8U6", "CH32X033F8P6")
USB_HOST_NO_PARTS = USB_DEVICE_ONLY_PARTS + ("CH32V203F6P6", "CH32V203G6U6")
UIAPDUINO_BOARD = "uiapduino:pro-micro-ch32v003-v1.4"
WEACT_X035_BOARD = "weact:CH32X035-CoreBoard-V1.0"
WEACT_V00X_BOARD = "weact:CH32V00xFxUx-CoreBoard-V1.0"   # WeAct CH32V003F4U6 / CH32V006F8U6 CoreBoard
# Boards whose own USB is the software USB (CH32RVSoftUsbDevice) on PD3 / PD4, plugged into the PC.
SOFTUSB_BOARDS = (UIAPDUINO_BOARD, WEACT_V00X_BOARD)
SOFTUSB_CASES = ("softusb", "softusb-upload", "softusb-hid", "softusb-mouse", "softusb-gamepad", "softusb-consumer", "softusb-system",
                 "softusb-custom")
# Product boards whose series a generic board also covers (the record's board): their pads are the board's
# (UIAPduino's PD3 / PD4 are its USB), so the bench runs only the flashing and the board's own cases there; the
# generic peripheral cases are the generic boards' (v003f4p6 for V003) - the user, 2026-11-19. Not for a series with
# no official board, whose product board is all the bench has (V407 / V467: VCC-GND's YD-WCHV4x7; M030: the motor
# board, which keeps its pads by its gpio-drive defect instead): those run every case as any board does.
PRODUCT_BOARD_CASES = {UIAPDUINO_BOARD: ("runtime", "hid") + SOFTUSB_CASES,
                       # The WeAct CH32V00x CoreBoards (the V006 one on 10-1): their software USB; the generic V003 / V006
                       # boards run the rest.
                       WEACT_V00X_BOARD: ("runtime",) + SOFTUSB_CASES,
                       # The WeAct X035 F8U6 (x035f8u6-abcd): the core's upload path through the board's own USB - the
                       # generic X035 boards run the rest (the user, 2026-11-27).
                       WEACT_X035_BOARD: ("runtime", "usb", "usb-upload")}
USB_CASES = ("usb", "usb-classes", "usb-media", "usb-ss-iso")
PEER_DEVICE_CASES = ("usb-peer", "usb-peer-classes", "usb-peer-media", "usb-peer-net", "usb-peer-fs", "usb-peer-firmware", "usb-peer-firmware-loader", "usb-peer-input",
                     "usb-peer-power")
PEER_HOST_CASES = ("usb-peer-host", "usb-peer-host-classes", "usb-peer-host-input", "usb-peer-host-storage",
                   "usb-peer-host-fs", "usb-peer-host-power", "usb-peer-host-net", "usb-peer-host-media")
# The USB peer a port of the record's usb names (to): an ESP32-S3 (full speed) or ESP32-P4 (its OTG HS port, high speed) on its
# own port to this host, an RP2040 (a Raspberry Pi Pico) on the same OEP probe as the DUT, or another CH32RV board
# (its own address, the controller of it the cable reaches). The P4 runs the S3's sketches (EspUsbHost / EspUsbDevice)
# under their p4 profile.
PEER_KINDS = {"esp32-s3": "s3", "esp32-p4": "p4", "rp2040": "pico", "ch32rv": "ch32rv"}
ESP_PEERS = ("esp32-s3", "esp32-p4")
# Cases written for the RP2040 first (TEST_PLAN.ja.md, the USB peer split); the S3's sketches follow.
S3_LACKS = {case: "skip: the ESP32-S3 peer has no sketch for this case (the RP2040 peer covers it)"
            for case in ("usb-peer-host-storage", "usb-peer-host-fs")}
# host_input/peer_s3 needs six IN endpoints (two HID, two CDC with their notifications): the P4's high-speed
# controller has seven, the S3 four.
S3_LACKS["usb-peer-host-input"] = ("skip: the ESP32-S3 has four IN endpoints, the input device needs six "
                                   "(the ESP32-P4 or the RP2040 peer covers it)")
P4_LACKS = {case: "skip: the ESP32-P4 peer has no sketch for this case (the RP2040 peer covers it)"
            for case in ("usb-peer-host-storage", "usb-peer-host-fs")}
# Host cases the RP2040 cannot be the device for: Adafruit TinyUSB has no CDC-NCM class (TinyUSB's own NCM device
# is not wired into its Arduino library).
PICO_DEVICE_LACKS = {"usb-peer-host-net": "skip: the RP2040 peer has no CDC-NCM device (Adafruit TinyUSB has no NCM "
                                          "class)",
                     "usb-peer-host-media": "skip: the RP2040 peer has no USB audio device sketch (Adafruit TinyUSB has "
                                            "no audio class)"}
# Device cases the RP2040 cannot be the host for: its host controller driver has no isochronous transfers.
PICO_HOST_LACKS = {"usb-peer-media": "skip: the RP2040's USB host has no isochronous transfers (the speaker, "
                                     "microphone and camera streams)",
                   "usb-peer-power": "skip: the RP2040's USB host has no suspend (only a CH32RV peer suspends the DUT)"}
# Device cases an ESP32-S3 / P4 cannot be the host for: EspUsbHost has no suspend.
ESP_HOST_LACKS = {"usb-peer-power": "skip: EspUsbHost has no suspend (only a CH32RV peer suspends the DUT)"}
# What a CH32RV peer cannot be the other side of yet (its sketches, tests/sketch_support/usb_peer/*/peer_ch32rv): the
# libraries' gaps, not the bench's. Device cases need it as the host (CH32RVUsbHost), host cases as the device
# (CH32RVUsbDevice).
CH32RV_PEER_LACKS = {
}
# Device cases a CH32RV peer cannot be the host for on its SuperSpeed port: the link never enters U3 there
# (CH32RVUsbHcdUsbss.cpp), so suspend() fails.
CH32RV_SS_HOST_LACKS = {"usb-peer-power": "skip: a CH32RV peer's SuperSpeed host has no suspend (the H417's link never "
                                          "enters U3)"}
# The same for the DUT as the host on its own SuperSpeed port.
SS_HOST_LACKS = {"usb-peer-host-power": "skip: the DUT's SuperSpeed host has no suspend (the H417's link never enters "
                                        "U3)"}
# The speed a controller of the record's usb runs at (USB 2.0: 1 full, 2 high; 3 SuperSpeed), as CH32RVUsbHost numbers it.
USB_PORT_SPEEDS = {"full_speed": 1, "usbd": 1, "high_speed": 2, "high_speed_2": 2, "super_speed": 3}
# The record's usb ports a CH32RV peer can be the host on (CH32RVUsbHost's CH32RV_USB_HOST_PORT_*).
USB_HOST_CONTROLLERS = ("full_speed", "high_speed", "high_speed_2", "super_speed")
# Cases that need nothing but the chip and the probe (each test skips what its lines do not allow).
ALWAYS = ("runtime", "uart", "uart-dma", "uart-sync", "software-serial", "pioc", "flash", "preferences", "synckit", "logic", "logicout", "gpio", "spi", "softspi", "wire", "softwire", "periph",
          "signals", "system", "console-dmdata", "console-sdi",
          "analog", "selfcheck", "selfbus", "selfsys", "selfapi", "selfexti", "memory")
# A defect's `lose` names a feature; these are the cases that test it.
# "gpio-drive": the board's pads must not be driven by a test at all (a motor stage's gate drivers on CH32M030's
# PMSM board): every case that makes a pad of its choosing an output; selfcheck keeps its clock, transmit and
# reference checks and skips the ones that drive pads (it reads the record itself).
FEATURE_CASES = {"i2c": ("wire",), "spi": ("spi",), "usb": USB_CASES + PEER_DEVICE_CASES + PEER_HOST_CASES,
                 "uart": ("uart", "uart-dma", "uart-sync"), "sd": ("sd",), "pd": ("pd",), "eth": ("eth", "eth-libs", "eth-http", "eth-update", "eth-update-loader", "eth-ota", "eth-ota-loader"),
                 "gpio-drive": ("gpio", "logic", "logicout", "spi", "softspi", "wire", "softwire", "periph", "signals", "analog",
                                "software-serial", "pioc")}


class PlaceError(ValueError):
    pass


def probe_url(parsed):
    """The probe's own address (no port), with the route the place named."""
    return f"oep://{parsed['unit']}" + (f"?via={parsed['via']}" if parsed.get("via") else "")


def parse(address):
    """{'kind': 'oep', 'unit', 'port', 'target'} or {'kind': 'wchlink', 'serial'}."""
    m = re.fullmatch(r"oep://([0-9A-Fa-f]{12,32})/([A-Za-z][A-Za-z0-9-]{0,15})(?:/([A-Za-z0-9.-]+))?(?:\?via=(\S+))?",
                     address)
    if m:
        # via: a probe reached only by a route the host cannot find on its own (an ESP32 behind a CH340: tty:<path>)
        return dict(kind="oep", unit=m.group(1).lower(), port=m.group(2), target=(m.group(3) or "").lower() or None,
                    via=m.group(4))
    m = re.fullmatch(r"wchlink://([0-9A-Za-z]{8,32})", address)
    if m:
        return dict(kind="wchlink", serial=m.group(1).upper())
    raise PlaceError(f"{address!r}: an address is oep://<unit>/<port>[/<target>][?via=<route>] or wchlink://<serial> "
                     "(a probe without a port has no target)")


def usb_device(serial, sysfs=SYSFS):
    """The USB device whose serial is `serial` (case-insensitive): (topology, vid, pid, serial)."""
    hits = []
    for dev in sysfs.glob("*"):
        try:
            got = (dev / "serial").read_text().strip()
        except OSError:
            continue
        if got.lower() == serial.lower() and (dev / "idVendor").exists():
            hits.append((dev.name, (dev / "idVendor").read_text().strip(), (dev / "idProduct").read_text().strip(), got))
    if len(hits) != 1:
        raise PlaceError(f"USB serial {serial}: {'not connected' if not hits else 'on several devices: ' + str(hits)}")
    return hits[0]


def usb_device_of_tty(path, sysfs=SYSFS):
    """The USB device a serial port is on (a probe reached by via=tty:<path>, behind a USB-UART bridge without a serial
    of its own): (topology, vid, pid, serial)."""
    name = pathlib.Path(os.path.realpath(path)).name
    dev = pathlib.Path(os.path.realpath(pathlib.Path("/sys/class/tty") / name / "device"))
    for up in (dev, *dev.parents):
        if (up / "idVendor").exists():
            serial = (up / "serial").read_text().strip() if (up / "serial").exists() else ""
            return (up.name, (up / "idVendor").read_text().strip(), (up / "idProduct").read_text().strip(), serial)
    raise PlaceError(f"{path}: no USB device under it")


def tty_of(topology, interface=None, sysfs=SYSFS):
    """The tty of a USB device (one of its interfaces), by its stable /dev/serial/by-id path when there is one."""
    found = []
    for tty in sorted(sysfs.glob(f"{topology}:*/tty*/*")) + sorted(sysfs.glob(f"{topology}:*/tty/*")):
        if interface is not None and not tty.parent.parent.name.endswith(f".{interface}"):
            continue
        found.append(tty.name)
    by_id = pathlib.Path("/dev/serial/by-id")
    for name in found:
        for link in sorted(by_id.glob("*")) if by_id.exists() else []:
            if link.resolve().name == name:
                return str(link)
    return f"/dev/{found[0]}" if found else None


def menu_f_cpu(text, board, chosen=None):
    """build.f_cpu as arduino-cli makes it for the board with these menu values ({menu: value}; a menu not named
    takes its first entry): the board's build properties, each menu's entry over them in boards.txt's order, then the
    {build.*} references expanded - CH32H41x's CPU Core takes F_CPU from the CPU Clock entry's V5F or HCLK number
    (build.clock_v5f_hz / clock_hclk_hz). None where nothing sets it."""
    chosen = chosen or {}
    props, menus = {}, {}
    for key, value in re.findall(rf"^{re.escape(board)}\.([^=\n]+)=([^\n]*)$", text, re.M):
        if key.startswith("build."):
            props[key] = value
            continue
        m = re.fullmatch(r"menu\.([a-z0-9_]+)\.([^.]+)\.(build\.[^\n]+)", key)
        if m:
            entries = menus.setdefault(m.group(1), {})
            entries.setdefault(m.group(2), {})[m.group(3)] = value
    for menu, entries in menus.items():
        props.update(entries.get(chosen.get(menu), next(iter(entries.values()))))
    value = props.get("build.f_cpu")
    for _ in range(8):
        if value is None or "{" not in value:
            break
        value = re.sub(r"\{(build\.[^}]+)\}", lambda m: props.get(m.group(1), m.group(0)), value)
    m = re.fullmatch(r"(\d+)L?", value or "")
    return int(m.group(1)) if m else None


def boards(path=REPO / "boards.txt"):
    """{part: (board id, the first clock entry's f_cpu)} from boards.txt's Part Number menus (part): every menu at its first entry
    (menu_f_cpu)."""
    text = path.read_text(encoding="utf-8")
    first_clock = {}
    out = {}
    for board, part in re.findall(r"^([A-Za-z0-9_]+)\.menu\.part\.([A-Z0-9]+)=", text, re.M):
        if board not in first_clock:
            first_clock[board] = menu_f_cpu(text, board)
        out.setdefault(part, (board, first_clock[board]))
    return out


def part_ram(part, path=REPO / "boards.txt"):
    """The part's RAM in bytes (its part entry's upload.maximum_data_size in boards.txt), or None where the entry
    has none (a RAM split menu sets it: V30x, V407, V317)."""
    m = re.search(rf"^[A-Za-z0-9_]+\.menu\.part\.{re.escape(part)}\.upload\.maximum_data_size=(\d+)$",
                  path.read_text(encoding="utf-8"), re.M)
    return int(m.group(1)) if m else None


# The option byte menus a bench build names, so no case leans on what the chip was left with (an earlier sketch's
# menu, ch32rv): the core sets them at boot. The reset pin as NRST - the probe's reset line, system's reset
# reasons and a recovery need it -, and the watchdog started by wdtEnable(), as system's watchdog expects (a chip
# left running it from power-on would reset every case). A board without the menu (a dedicated reset pin, the
# UIAPduino) gets neither.
BENCH_MENUS = (("resetpin", "reset"), ("wdtautostart", "off"))


def bench_menus(board, path=REPO / "boards.txt"):
    text = path.read_text(encoding="utf-8")
    return [f"{menu}={value}" for menu, value in BENCH_MENUS
            if re.search(rf"^{re.escape(board)}\.menu\.{menu}\.{value}=", text, re.M)]


# Pads selfcheck's gpio never drives: the debug pads (a driven SWDIO / SWIO ends the session), NRST and the BOOT
# straps, the crystals' pads, and USB's D+ / D- and CC (a cable or a peer on them). From device-data's pinout.csv.
GPIO_KEEP_OFF_PERIPHERALS = {"SDI", "SYS", "OSC", "OSC32"}
GPIO_KEEP_OFF_ROLES = re.compile(r"(?:^|_)D[MP]$|^CC[12]$")   # DM, DP, FS_DM (V307's OTG), CC1 ...


def gpio_keep_off(part, path=REPO / ".tools/ch32-device-data/index/pinout.csv"):
    """Sorted pad names ("PA13") of `part` that selfcheck's gpio leaves alone; None without device-data."""
    import csv
    if not path.exists():
        return None
    out = set()
    with path.open(encoding="utf-8") as f:
        for r in csv.DictReader(f):
            if r["part_number"] != part or r["kind"] != "gpio" or not r["port"]:
                continue
            if r["peripheral"] in GPIO_KEEP_OFF_PERIPHERALS or GPIO_KEEP_OFF_ROLES.search(r["role"]):
                out.add(f"P{r['port']}{r['gpio']}")
    return sorted(out)


def debug_pads(part, path=REPO / ".tools/ch32-device-data/index/pinout.csv"):
    """Sorted pad names ("PA14") of `part`'s debug interface (SWIO / SWDIO / SWCLK): the core leaves them to the
    debugger (it never turns SWD off), so a pin there is no GPIO even when the probe writes over one wire and
    labels the other pad plain. [] without device-data."""
    import csv
    if not path.exists():
        return []
    with path.open(encoding="utf-8") as f:
        return sorted({f"P{r['port']}{r['gpio']}" for r in csv.DictReader(f)
                       if r["part_number"] == part and r["kind"] == "gpio" and r["port"] and r["peripheral"] == "SDI"})


def gpio_pads(part, path=REPO / ".tools/ch32-device-data/index/pinout.csv"):
    """The part's GPIO pads ("PA0"), in port and bit order, but those gpio_keep_off names; [] without device-data."""
    import csv
    if not path.exists():
        return []
    off = set(gpio_keep_off(part) or [])
    pads = set()
    with path.open(encoding="utf-8") as f:
        for r in csv.DictReader(f):
            if r["part_number"] == part and r["kind"] == "gpio" and r["port"]:
                pads.add((r["port"], int(r["gpio"])))
    return [f"P{p}{b}" for p, b in sorted(pads) if f"P{p}{b}" not in off]


def ethernet_clock(fqbn, path=REPO / "boards.txt"):
    """(fqbn, f_cpu) for the eth case: the board's first CPU Clock entry labelled for Ethernet (V208 / V203RB's
    10M MAC runs only at HCLK 60 or 120 MHz; at another clock ETH.begin() is a build error), or None where the
    board has none (its Ethernet takes the default clock)."""
    board = fqbn.split(":")[2]
    text = path.read_text(encoding="utf-8")
    m = re.search(rf"^{re.escape(board)}\.menu\.clock\.(\w+)=[^\n]*Ethernet(?: on \w+)?, no USB", text, re.M)
    if not m:
        return None
    hz = re.search(rf"^{re.escape(board)}\.menu\.clock\.{m.group(1)}\.build\.f_cpu=(\d+)L?$", text, re.M)
    return f"{fqbn},clock={m.group(1)}", int(hz.group(1))


def has_menu(fqbn, menu, value, path=REPO / "boards.txt"):
    """Whether the fqbn's board has the menu entry in boards.txt."""
    board = fqbn.split(":")[2]
    return re.search(rf"^{re.escape(board)}\.menu\.{re.escape(menu)}\.{re.escape(value)}=",
                     path.read_text(encoding="utf-8"), re.M) is not None


def with_options(fqbn, f_cpu, options, path=REPO / "boards.txt"):
    """The fqbn with CH32_TEST_OPTIONS's menu values ("clock=48,opt=os") in place of the defaults, and the f_cpu
    a chosen entry sets (CPU Clock, CPU Core). An option boards.txt does not have for the board is an error."""
    if not options.strip():
        return fqbn, f_cpu
    text = path.read_text(encoding="utf-8")
    board = fqbn.split(":")[2]
    head, _, rest = fqbn.partition(f"{board}:")
    pairs = dict(p.split("=", 1) for p in rest.split(",") if p) if rest else {}
    for item in options.split(","):
        menu, _, value = item.strip().partition("=")
        if not re.search(rf"^{re.escape(board)}\.menu\.{re.escape(menu)}\.{re.escape(value)}=", text, re.M):
            raise PlaceError(f"options (the record's or CH32_TEST_OPTIONS): {board} has no {menu}={value} in boards.txt")
        pairs[menu] = value
    f_cpu = menu_f_cpu(text, board, pairs) or f_cpu
    return f"{head}{board}:" + ",".join(f"{k}={v}" for k, v in pairs.items()), f_cpu


def fqbn_of(part):
    found = boards().get(part)
    if not found:
        raise PlaceError(f"{part}: no board in boards.txt names it (part)")
    board, f_cpu = found
    if not f_cpu:
        raise PlaceError(f"{board}: no clock menu in boards.txt")
    return ",".join([f"ch32-riscv-ug:ch32rv:{board}:part={part}"] + bench_menus(board)), f_cpu


def series_needs():
    """{case: [coverage items]} from tests/coverage.toml, and the series capabilities, for 'has the peripheral'."""
    from harness.series import series_capabilities
    items = tomllib.loads((REPO / "tests/coverage.toml").read_text())["item"]
    return items, {s: set(c) for s, c in series_capabilities().items()}


def _item_tests(item):
    test = item.get("test", [])
    return [test] if isinstance(test, str) else list(test)


def series_has(case, series, items=None, caps=None, part=None):
    """Whether the series has what the case tests (coverage.toml's needs / any_of / also / not_on); a case no item
    names is taken as every series'. also / not_on name a series or a part (`part`: the one at hand)."""
    if items is None:
        items, caps = series_needs()
    mine = [i for i in items if any(t.partition("::")[0] == case for t in _item_tests(i))]
    if not mine:
        return True
    have = caps.get(series, set())
    for item in mine:
        names = {series, (part or "").upper()} - {""}
        if names & set(item.get("not_on", [])) or names & set(item.get("missing", [])):
            continue                   # missing: the core has no driver to run yet
        if names & set(item.get("also", [])):
            return True
        need, any_of = set(item.get("needs", [])), set(item.get("any_of", []))
        if need <= have and (not any_of or any_of & have):
            return True
    return False


def series_of(part, caps):
    found = [s for s in caps if part.upper().startswith(s.upper())]
    return max(found, key=len) if found else None


def static_reason(case, part, items=None, caps=None):
    """Why `part` cannot run `case`, from the configuration alone (coverage.toml, the variants), or None: the
    collection-time half of choose_cases (tests/hw, harness/pytest_bench.py)."""
    if items is None:
        items, caps = series_needs()
    series = series_of(part, caps)
    if series is None:
        return f"{part}: no series in the variants"
    from harness.series import part_capabilities
    whole = caps
    caps = dict(caps, **{series: part_capabilities(series, part, whole)})
    if series_has(case, series, items, caps, part):
        return None
    return f"{part} has no {case}" if series_has(case, series, items, whole, part) else f"{series} has no {case}"


LINE_CASES = ("gpio", "logicout", "spi", "softspi", "wire", "softwire", "periph", "signals", "system", "software-serial", "pioc")


def choose_cases(place, items=None, caps=None):
    """{case: 'run' | 'skip: <why>'} for the place."""
    if items is None:
        items, caps = series_needs()
    part, core, oep = place["chip"], place["record"], place["kind"] == "oep"
    series = series_of(part, caps)
    from harness.series import part_capabilities
    whole = caps
    caps = dict(caps, **{series: part_capabilities(series, part, whole)}) if series else caps
    out = {}
    for case in ALWAYS:
        out[case] = ("run" if series_has(case, series, items, caps) else
                     f"skip: {part} has no {case}" if series_has(case, series, items, whole) else
                     f"skip: {series} has no {case}")
    # The cases that drive and read the pads take oep_host: an OEP probe's lines, which a WCH-Link has none of.
    for case in LINE_CASES:
        if not oep and out.get(case) == "run":
            out[case] = f"skip: the {case} case drives and reads the pads from an OEP probe's lines"
    for case in ("uart", "uart-dma", "uart-sync"):
        if oep and out.get(case) == "run":
            lacking = [line for line in ("rx", "tx") if place["lines"].get(line) is None]
            if lacking:
                out[case] = "skip: the probe labels no " + " / ".join(f"{place.get('port_name') or '<port>'}.{l}" for l in lacking)
    # uart-dma takes the probe's UART and logic capture: a WCH-Link has neither.
    if not oep and out.get("uart-dma") == "run":
        out["uart-dma"] = "skip: the uart-dma case needs an OEP probe's UART and lines"
    if not oep and out.get("uart-sync") == "run":
        out["uart-sync"] = "skip: the uart-sync case needs an OEP probe's spi-target and lines"
    # A console the probe cannot carry (ch32rv capabilities: SDI is a WCH-LinkE's only).
    for case in [c for c in out if c.startswith("console-") and out[c] == "run"]:
        can = place.get("probe_capabilities", {}).get("monitor " + case.removeprefix("console-"))
        if can and not can["supported"]:
            out[case] = f"skip: the probe: {can['reason']}"
    parts = core.get("parts", {})
    out["sd"] = "run" if "sd" in parts else "skip: no sd in the record's parts"
    out["eth"] = ("run" if "eth" in parts and series_has("eth", series, items, caps, part)
                  else "skip: no eth in the record's parts" if "eth" not in parts else f"skip: {series} has no Ethernet")
    out["eth-libs"] = out["eth-http"] = out["eth-update"] = out["eth-update-loader"] = out["eth-ota"] = out["eth-ota-loader"] = out["eth"]
    out["pd"] = ("run" if "pd" in core and series_has("pd", series, items, caps)
                 else "skip: no pd in the record" if "pd" not in core else f"skip: {series} has no USB PD")
    # The record's usb, single or per controller: the port each kind of case runs on (records.usb_ports).
    ports = records.usb_ports(core.get("usb"))
    # The port this place runs each kind on: resolve()'s choice (a second port to the host or to a peer is a place of
    # its own, run_hardware's <target>-<port>), else the record's first.
    usb = ports.get(place.get("usb_host_controller")) or next((e for e in ports.values() if e.get("to") == "host"), {})
    peer_usb = (ports.get(place.get("usb_peer_controller")) or
                next((e for e in ports.values() if e.get("to") in PEER_KINDS), {}))
    device = series_has("usb", series, items, caps)
    host = series_has("usb-peer-host", series, items, caps) and part not in USB_HOST_NO_PARTS
    # usb-upload: the IDE's upload through the running sketch's USB (ch32rv-app:// and its serial port), on the series
    # whose application reaches the factory USB ISP (coverage.toml's usb-upload).
    out["usb-upload"] = ("run" if usb.get("to") == "host" and device and series_has("usb-upload", series, items, caps, part)
                         else "skip: no port of the record's usb is {to: host}" if usb.get("to") != "host"
                         else f"skip: {part} has no upload through its application's USB")
    for case in USB_CASES:
        # A case of one controller (usb-ss-iso: USBSS) on the series that have it (coverage.toml's needs).
        own = series_has(case, series, items, caps, part)
        out[case] = ("run" if usb.get("to") == "host" and device and own else
                     f"skip: {part} has no USB controller" if not device else
                     f"skip: {series} has no controller for {case}" if not own else
                     "skip: no port of the record's usb is {to: host}")
    peer = bool(peer_usb)
    not_peer = "skip: no port of the record's usb is {to: esp32-s3}, {to: esp32-p4}, {to: rp2040} or {to: ch32rv}"
    dut_port = place.get("usb_peer_controller") or next((p for p, e in ports.items() if e is peer_usb), None)
    ch32rv = peer_usb.get("to") == "ch32rv"
    # A CH32RV peer is the host of the device cases: its part and the controller the cable reaches must have one
    # (place["usb_peer_chip"], resolved from its own address; left out, as in choose_cases' own tests, it is not asked).
    peer_host = None
    if ch32rv:
        peer_part = place.get("usb_peer_chip")
        if peer_usb.get("controller") not in USB_HOST_CONTROLLERS:
            peer_host = f"skip: the CH32RV peer's {peer_usb.get('controller')} is no USB host"
        elif peer_part and (peer_part in USB_HOST_NO_PARTS or
                            not series_has("usb-peer-host", series_of(peer_part, whole), items, whole)):
            peer_host = f"skip: the CH32RV peer {peer_part} has no USB host CH32RVUsbHost drives"
    for case in PEER_DEVICE_CASES:
        lacks = (PICO_HOST_LACKS.get(case) if peer_usb.get("to") == "rp2040" else
                 ESP_HOST_LACKS.get(case) if peer_usb.get("to") in ESP_PEERS else
                 peer_host or CH32RV_PEER_LACKS.get(case) or
                 (CH32RV_SS_HOST_LACKS.get(case) if peer_usb.get("controller") == "super_speed" else None)
                 if ch32rv else None)
        out[case] = ("run" if peer and device and not lacks else
                     f"skip: {part} has no USB controller" if not device else
                     lacks if peer else not_peer)
    if out["usb-peer-firmware-loader"] == "run" and not has_menu(place.get("fqbn") or fqbn_of(part)[0], "update", "on"):
        out["usb-peer-firmware-loader"] = "skip: the board has no Tools > Remote Update"
    for case in PEER_HOST_CASES:
        lacks = ({"esp32-s3": S3_LACKS, "esp32-p4": P4_LACKS, "rp2040": PICO_DEVICE_LACKS}.get(peer_usb.get("to"), {}).get(case) or
                 (CH32RV_PEER_LACKS.get(case) if ch32rv else None) or
                 (SS_HOST_LACKS.get(case) if dut_port == "super_speed" else None))
        out[case] = ("run" if peer and host and not lacks else
                     f"skip: {part} has no USB host CH32RVUsbHost drives" if not host else
                     lacks if lacks else not_peer)
    out["power"] = ("run" if oep and core.get("supply", {}).get("from") == "probe"
                    else "skip: the record's supply is not {from: probe}" if oep else "skip: not on an OEP port")
    out["hid"] = ("run" if core.get("board") == UIAPDUINO_BOARD and oep and place["lines"].get("nrst") is not None
                  else "skip: not a UIAPduino board with an nrst line")
    # CH32RVSoftUsbDevice: the board's own USB (PD3 / PD4) to the PC, flashed over SWIO.
    for case in SOFTUSB_CASES:
        out[case] = ("run" if core.get("board") in SOFTUSB_BOARDS and oep
                     else "skip: not a software-USB board (UIAPduino, WeAct CH32V00x) on an OEP port")
    for defect in core.get("defects", []):
        for feature in defect.get("lose", []):
            for case in FEATURE_CASES.get(feature, ()):
                if out.get(case) == "run":
                    out[case] = f"skip: defect {defect.get('id')} ({feature})"
    if core.get("peer_only"):
        from harness.bench import PEER_CASES
        for case, state in out.items():
            if state == "run" and case not in PEER_CASES:
                out[case] = "skip: the record's peer_only: this board runs the cases that need its USB peer"
    own = PRODUCT_BOARD_CASES.get(core.get("board"))
    if own is not None:
        for case, state in out.items():
            if state == "run" and case not in own:
                out[case] = (f"skip: a product board ({core.get('board')}) runs the flashing and its own cases "
                             f"({', '.join(own)}); the generic boards run the rest")
    return out


def probe_facts(address, parsed):
    """What the probe holds: labels, records, its own description (lock-free, no session)."""
    from oep_client import link, settings
    from harness.provenance import oep_snapshot
    host = link.open_host(probe_url(parsed), keep_session=False)
    try:
        labels = settings.labels(host)
        ports = settings.ports_named(labels)
        if parsed["port"].lower() not in {p.lower() for p in ports}:
            raise PlaceError(f"{address}: the probe has no port {parsed['port']} (its ports: {', '.join(ports) or 'none'})")
        port = next(p for p in ports if p.lower() == parsed["port"].lower())
        port_rec, core_rec, warnings = records.read(host, port)
        lines = {}
        pads = {}
        for channel, text in labels:
            got = settings.parse_label(text)
            if not got or got[0].lower() != port.lower():
                continue
            _, line, pad = got
            if line:
                lines[line.lower()] = channel
            if pad:
                pads[pad.lower()] = channel
    finally:
        host.link.close()
    snapshot = oep_snapshot(probe_url(parsed))
    return dict(port=port, labels=labels, lines=lines, pads=pads, port_record=port_rec, record=core_rec,
                warnings=warnings, snapshot=snapshot)


def chip_info(tool, address, part, log, env):
    command = [str(tool), "--probe", address, "--non-interactive", "--json", "target", "info"]
    if part:
        command[3:3] = ["--chip", part]
    log.parent.mkdir(parents=True, exist_ok=True)
    result = subprocess.run(command, env=env, capture_output=True, text=True, timeout=120)
    log.write_text(json.dumps(command) + "\n" + result.stdout + result.stderr)
    try:
        info = json.loads(result.stdout)
    except json.JSONDecodeError:
        raise PlaceError(f"ch32rv target info gave no JSON (exit {result.returncode}): see {log}")
    if not info.get("ok"):
        raise PlaceError(f"ch32rv target info failed: {info.get('error') or info}; see {log}")
    return info.get("target") or {}


def probe_capabilities(tool, address, part, log, env):
    """{op: {supported, reason}} from ch32rv capabilities for the probe and the part (static: it does not attach),
    e.g. a WCH-Link(CH549) has no "monitor sdi"."""
    command = [str(tool), "--probe", address, "--non-interactive", "--json", "capabilities", "--chip", part]
    log.parent.mkdir(parents=True, exist_ok=True)
    result = subprocess.run(command, env=env, capture_output=True, text=True, timeout=120)
    log.write_text(json.dumps(command) + "\n" + result.stdout + result.stderr)
    try:
        info = json.loads(result.stdout)
    except json.JSONDecodeError:
        raise PlaceError(f"ch32rv capabilities gave no JSON (exit {result.returncode}): see {log}")
    if not info.get("ok"):
        raise PlaceError(f"ch32rv capabilities failed: {info.get('error') or info}; see {log}")
    return {c["op"]: dict(supported=bool(c.get("supported")), reason=c.get("reason", ""))
            for c in info.get("result", {}).get("capabilities", [])}


def usb_more_ports(record):
    """{"host": [port, ...], "peer": [...]}: a record's ports past the first of each kind - each runs that kind's cases
    as a place of its own (resolve()'s usb_port)."""
    ports = records.usb_ports((record or {}).get("usb"))
    host = [p for p, e in ports.items() if e.get("to") == "host"]
    peer = [p for p, e in ports.items() if e.get("to") in PEER_KINDS]
    return {"host": host[1:], "peer": peer[1:]}


def recorded_via_hint(address, parsed, env):
    """For an OEP address without ?via= whose unit is not a USB serial: the addresses in `env` (tests/.env's
    TEST_SERIAL_PORT_*) that reach the same unit by a route (an ESP32 behind a USB-serial bridge), as a hint."""
    if parsed.get("via"):
        return ""
    pattern = re.compile(rf"oep://{re.escape(parsed['unit'])}/\S*\?via=\S+", re.IGNORECASE)
    found = sorted({m.group(0) for value in (env or {}).values() for m in pattern.finditer(str(value))})
    return f" (the probe is reached by a route: {', '.join(found)})" if found else ""


def resolve(address, tool, env, logs, *, chip=None, record=None, usb_port=None):
    """The place of `address`: the facts above, as one dict (run_hardware.py stages it as case.json's target).
    chip: the part when the chip ID leaves several and no record names it (CH32RV_CHIP, ch32rv's own variable).
    record: the core record as oep-client's pytest plugin gives it (port_memo: OEP_PORT_MEMO_<id>[_<port>] in
    tests/.env, else the probe's memo); None reads an OEP port's from its probe, and leaves a WCH-Link's empty.
    usb_port: ("host" | "peer", port) - that port of the record's usb instead of its first of the kind."""
    parsed = parse(address)
    place = dict(address=address, kind=parsed["kind"], warnings=[])
    if parsed["kind"] == "oep":
        via = parsed.get("via") or ""
        try:
            topology, vid, pid, serial = (usb_device_of_tty(via[4:]) if via.startswith("tty:")
                                          else usb_device(parsed["unit"]))
        except PlaceError as e:
            raise PlaceError(f"{e}{recorded_via_hint(address, parsed, env)}") from None
        facts = probe_facts(address, parsed)
        place.update(name=facts["port"].lower(), port_name=facts["port"], upload_port=address,
                     probe_unit_id=parsed["unit"], lines=facts["lines"], pads=facts["pads"],
                     record=facts["record"] if record is None else dict(record), port_record=facts["port_record"], snapshot=facts["snapshot"])
        place["warnings"] += facts["warnings"]
        if record is not None and dict(record) != facts["record"]:
            place["warnings"].append(f"{address}: the core record used is oep-client's (tests/.env's OEP_PORT_MEMO_...), "
                                     "not the one on the probe")
        place["port"] = address
        recorded_part = facts["port_record"].get("part")
    else:
        topology, vid, pid, serial = usb_device(parsed["serial"])
        place.update(name="link-" + parsed["serial"].lower(), lines={}, pads={}, record=dict(record or {}), port_record={},
                     snapshot=None, port=tty_of(topology))
        recorded_part = place["record"].get("part")     # OEP_PORT_MEMO_<serial>'s, as an OEP port record's part
    place.update(usb_topology=topology, usb_vid=vid, usb_pid=pid, usb_serial=serial,
                 power_hub=topology.rsplit(".", 1)[0], power_ports=[int(topology.rsplit(".", 1)[1])])
    problems = records.check_core(place["record"])
    if problems:
        raise PlaceError(f"{address}: the core record has errors: " + "; ".join(problems))
    # The chip: ch32rv names the part, or the family with candidates; a record or CH32RV_CHIP picks one of those.
    info = chip_info(tool, address, None, logs / "info.log", env)
    part = info.get("sku")
    candidates = info.get("candidates") or []
    if not part:
        wanted = recorded_part or chip
        names = [c if isinstance(c, str) else c.get("sku") for c in candidates]
        if not wanted:
            raise PlaceError(f"{address}: the chip ID leaves {', '.join(names) or info.get('family')}: "
                             + ("write the part in the port record (tests/bench_record.py --part)" if parsed["kind"] == "oep"
                                else f"write it in tests/.env's OEP_PORT_MEMO_{parsed['serial']} as \"part\""))
        if names and wanted not in names:
            raise PlaceError(f"{address}: the part {wanted} is not one of the chip's {', '.join(names)}")
        info = chip_info(tool, address, wanted, logs / "info-part.log", env)
        part = info.get("sku") or wanted
    uid, family = info.get("uid", ""), info.get("family") or part[:8]
    place.update(chip=part, dut_uid=uid, dut_chip_id=info.get("chip_id"), family=family,
                 target_name=f"{family.lower()}-{uid.lower()}")
    expected = parsed.get("target") or place["port_record"].get("target")
    if expected and expected != place["target_name"]:
        where = "the address" if parsed.get("target") else "the port record"
        raise PlaceError(f"{address}: {where} names {expected}, the chip is {place['target_name']}: another board is on "
                         "the port (correct the record with tests/bench_record.py, or the address)")
    if not expected and parsed["kind"] == "oep":
        place["warnings"].append(f"no target in {address} or its port record: the board is not checked against one")
    # The record's options (what the board needs: 6-2's VIO18 and debug speed) first, CH32_TEST_OPTIONS over them.
    recorded = ",".join(f"{k}={v}" for k, v in (place["record"].get("options") or {}).items())
    asked = os.environ.get("CH32_TEST_OPTIONS", "")
    place["fqbn"], place["f_cpu"] = with_options(*fqbn_of(part), ",".join(o for o in (recorded, asked) if o.strip()))
    # Every USART's routes (TX, RX) from the variant: a test picks a pair among the labelled lines (periph's Serial1).
    from harness.series import serial_routes
    place["serial_routes"] = [[n, k, tx, rx] for n, routes in sorted(serial_routes(series_of(part, series_needs()[1]) or "").items())
                              for k, tx, rx in routes]
    place["dut_usb_serial"] = uid.upper()
    core = place["record"]
    # Which controller each kind of USB case opens: "auto" (the series' usual one) for the single form of usb, else
    # the port the record names for it (run_hardware passes it to the sketch).
    ports = records.usb_ports(core.get("usb"))
    host_port = next((p for p, e in ports.items() if e.get("to") == "host"), None)
    peer_port = next((p for p, e in ports.items() if e.get("to") in PEER_KINDS), None)
    if usb_port:
        kind, port = usb_port
        if kind == "host":
            host_port = port
        else:
            peer_port = port
        place["usb_variant"] = port
    if host_port:
        place["usb_host_controller"] = host_port
        place["usb_ss_only"] = bool(ports[host_port].get("ss_only"))
    peer_usb = ports.get(peer_port, {})
    if peer_port:
        place["usb_peer_controller"] = peer_port
        place["usb_peer"] = PEER_KINDS[peer_usb["to"]]
        if peer_usb.get("hub"):
            place["usb_peer_hub"] = peer_usb["hub"]   # the host cases check the peer hangs from that kind of hub
    if peer_usb.get("to") in ESP_PEERS:
        place["usb_peer_serial"] = peer_usb.get("serial")
        place["usb_peer_mac"] = peer_usb.get("mac")
    if peer_usb.get("to") == "rp2040":
        port = peer_usb["port"]
        if port.startswith("oep://"):
            place["usb_peer_address"] = port            # on another probe (a WCH-Link's DUT has none of its own)
        elif parsed["kind"] != "oep":
            raise PlaceError(f"{address}: usb.port {port!r} names a port on the DUT's own OEP probe, and this is not "
                             "one; write oep://<unit_id>/<port>")
        else:
            place["usb_peer_address"] = f"oep://{parsed['unit']}/{port}"
    if peer_usb.get("to") == "ch32rv":
        peer = peer_place(peer_usb["port"], tool, env, logs / "peer")
        if canonical(peer["address"]) == canonical(address) or peer["target_name"] == place["target_name"]:
            raise PlaceError(f"{address}: usb.port {peer_usb['port']!r} is the DUT itself; name the other board")
        place.update(usb_peer_address=peer["address"], usb_peer_ch32rv_controller=peer_usb["controller"],
                     usb_peer_chip=peer["chip"], usb_peer_fqbn=peer["fqbn"], usb_peer_board=peer["board"],
                     usb_peer_target_name=peer["target_name"])
        place["warnings"] += [f"the CH32RV peer: {w}" for w in peer["warnings"]]
        speeds = [USB_PORT_SPEEDS.get(peer_port), USB_PORT_SPEEDS.get(peer_usb["controller"])]
        if None not in speeds:
            place["usb_link_speed"] = min(speeds)   # the cable runs at the slower side's speed
    if "pd" in core:
        place.update({f"pd_{k}": v for k, v in core["pd"].items()})
        if "vbus_pin" in core["pd"]:
            place["pd_vbus_pin"] = pin_number(core["pd"]["vbus_pin"])
    if parsed["kind"] == "oep" and "nrst" in place["lines"]:
        place["nrst_channel"] = place["lines"]["nrst"]
    place["probe_capabilities"] = probe_capabilities(tool, address, part, logs / "capabilities.log", env)
    place["cases"] = choose_cases(place)
    return place


def peer_place(address, tool, env, logs, *, environ=None):
    """A CH32RV peer board from its address (usb {to: ch32rv, port}), as resolve() finds a DUT, but only what the
    peer's sketch needs: its part (ch32rv target info; the port record's part when the chip ID leaves several - a
    WCH-Link's in its OEP_PORT_MEMO_<serial>), the board its record names, and the fqbn with its record's options. Its own record's
    usb is not followed (it names the DUT back)."""
    parsed = parse(address)
    if parsed["kind"] == "oep":
        facts = probe_facts(address, parsed)
        port_record, record, warnings = facts["port_record"], facts["record"], list(facts["warnings"])
        recorded_part = port_record.get("part")
    else:
        port_record, warnings = {}, []
        record = link_records_from_env(environ).get(canonical(address), {})
        recorded_part = record.get("part")
    problems = records.check_core(record)
    if problems:
        raise PlaceError(f"{address} (the CH32RV peer): its core record has errors: " + "; ".join(problems))
    info = chip_info(tool, address, None, logs / "info.log", env)
    part = info.get("sku")
    if not part:
        names = [c if isinstance(c, str) else c.get("sku") for c in info.get("candidates") or []]
        wanted = recorded_part
        if not wanted or (names and wanted not in names):
            raise PlaceError(f"{address} (the CH32RV peer): the chip ID leaves {', '.join(names) or info.get('family')}; "
                             "write the part in its port record (tests/bench_record.py --part)")
        info = chip_info(tool, address, wanted, logs / "info-part.log", env)
        part = info.get("sku") or wanted
    family, uid = info.get("family") or part[:8], info.get("uid", "")
    target_name = f"{family.lower()}-{uid.lower()}"
    expected = parsed.get("target") or port_record.get("target")
    if expected and expected != target_name:
        raise PlaceError(f"{address} (the CH32RV peer): {expected} is recorded, the chip is {target_name}: another "
                         "board is on the port")
    options = ",".join(f"{k}={v}" for k, v in (record.get("options") or {}).items())
    fqbn, _f_cpu = with_options(*fqbn_of(part), options)
    return dict(address=address, chip=part, target_name=target_name, fqbn=fqbn, board=record.get("board"),
                warnings=warnings)


def pin_number(pad):
    """The sketch's pin number of a pad (pa7): the variants' CH32RV_PIN(port, bit)."""
    pad = pad.upper()
    return ((ord(pad[1]) - ord("A") + 2) << 5) | int(pad[2:])


def peer_tty(serial, sysfs=SYSFS, mac=None, identify=BOARD_IDENTIFY):
    """The ESP32 peer's tty, by the USB serial of its port to this host (records.py: usb.serial), or without one
    by its MAC in board-identify's names (<chip>-<mac>)."""
    if not serial:
        names = sorted(pathlib.Path(identify).glob(f"*-{mac}")) if mac else []
        if len(names) != 1:
            raise PlaceError(f"ESP32 peer {mac}: {len(names)} board-identify names end in it under {identify}")
        return str(names[0])
    topology = usb_device(serial, sysfs)[0]
    tty = tty_of(topology, sysfs=sysfs)
    if tty is None:
        raise PlaceError(f"ESP32 peer {serial}: its USB device has no tty")
    return tty


def canonical(address):
    """An address as one spelling (a WCH-Link's serial in upper case), to compare two."""
    parsed = parse(address)
    return f"wchlink://{parsed['serial']}" if parsed["kind"] == "wchlink" else address


LINK_RECORD_PREFIX = "OEP_PORT_MEMO_"


def link_records_from_env(environ=None):
    """{wchlink://<serial>: record} from OEP_PORT_MEMO_<serial> (tests/.env, single-quoted JSON; oep-client's name,
    the WCH-Link's lock name being probe:<serial>): the core record (RECORDS.ja.md §4, the same members and checks)
    of the WCH-Link wchlink://<serial>, which keeps no record of its own. OEP_PORT_MEMO_<unit>_<PORT>, an OEP port's,
    is oep-client's to read (run_hardware.py reads the one on the probe)."""
    environ = os.environ if environ is None else environ
    out = {}
    for key, text in environ.items():
        if not key.startswith(LINK_RECORD_PREFIX) or "_" in key[len(LINK_RECORD_PREFIX):]:
            continue
        serial = key[len(LINK_RECORD_PREFIX):]
        if not re.fullmatch(r"[0-9A-Za-z]{8,32}", serial):
            raise PlaceError(f"{key}: the name ends in a WCH-Link's USB serial (wchlink://<serial>)")
        try:
            record = json.loads(text)
        except json.JSONDecodeError as error:
            raise PlaceError(f"{key} is not JSON ({error}); in tests/.env, put it in single quotes")
        if not isinstance(record, dict):
            raise PlaceError(f"{key} is not a JSON object")
        # A WCH-Link has no port record either: its part (when the chip ID leaves several) is a member here.
        problems = records.check_core(record) + records.check_port({k: v for k, v in record.items() if k == "part"})
        if problems:
            raise PlaceError(f"{key}: " + "; ".join(problems))
        out[canonical(f"wchlink://{serial}")] = record
    return out


def address_from_env(path=None):
    """CH32RV_PROBE from the environment or tests/.env (the only setting the tests take)."""
    value = os.environ.get("CH32RV_PROBE")
    env_file = pathlib.Path(path) if path else REPO / "tests/.env"
    if not value and env_file.exists():
        for line in env_file.read_text().splitlines():
            m = re.fullmatch(r"\s*CH32RV_PROBE\s*=\s*(\S+)\s*", line)
            if m:
                value = m.group(1).strip("'\"")
    return value
