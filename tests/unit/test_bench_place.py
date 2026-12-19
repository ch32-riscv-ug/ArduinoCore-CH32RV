"""A bench target from its address alone (tests/harness/place.py, records.py): what is refused before any hardware
operation, and which cases a place gets. No probe is opened: sysfs is a temporary tree and the chip is a stub."""
import json
import pathlib
import sys

import pytest

REPO = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tests"))
from harness import place, records  # noqa: E402


def sysfs(tmp_path, devices):
    root = tmp_path / "usb"
    for name, (vid, pid, serial) in devices.items():
        d = root / name
        d.mkdir(parents=True, exist_ok=True)
        (d / "idVendor").write_text(vid + "\n")
        (d / "idProduct").write_text(pid + "\n")
        (d / "serial").write_text(serial + "\n")
    return root


def test_addresses():
    assert place.parse("oep://30EDA0E31108/x035") == dict(kind="oep", unit="30eda0e31108", port="x035", target=None,
                                                         via=None)
    tty = place.parse("oep://0070070d9394/v003f4u6-uia?via=tty:/run/board-identify/by-id/esp32-d0wd-v3-0070070d9394")
    assert tty["port"] == "v003f4u6-uia" and tty["via"] == "tty:/run/board-identify/by-id/esp32-d0wd-v3-0070070d9394"
    assert place.probe_url(tty) == "oep://0070070d9394?via=tty:/run/board-identify/by-id/esp32-d0wd-v3-0070070d9394"
    assert place.parse("oep://30eda0e31108/x035c8t6-s3/ch32x035-1FF9")["target"] == "ch32x035-1ff9"
    assert place.parse("wchlink://fb868f068059") == dict(kind="wchlink", serial="FB868F068059")
    for bad in ("oep://30eda0e31108", "/dev/ttyACM0", "oep://x/x035", "usb", "wchlink://"):
        with pytest.raises(place.PlaceError):
            place.parse(bad)


def test_the_probe_is_found_by_its_serial_only(tmp_path):
    root = sysfs(tmp_path, {"3-1.4.2": ("1209", "4f45", "30eda0e31108"), "3-3.3.4": ("1a86", "8010", "FB868F068059")})
    assert place.usb_device("30EDA0E31108", root) == ("3-1.4.2", "1209", "4f45", "30eda0e31108")
    with pytest.raises(place.PlaceError, match="not connected"):
        place.usb_device("30eda0e31109", root)
    root2 = sysfs(tmp_path / "b", {"1-1": ("1209", "4f45", "abc"), "1-2": ("1209", "4f45", "ABC")})
    with pytest.raises(place.PlaceError, match="several"):
        place.usb_device("abc", root2)


def test_an_address_without_its_route_is_pointed_at_the_recorded_one():
    env = {"TEST_SERIAL_PORT_V003F4U6_UIA": "oep://0070070d9394/v003f4u6-uia?via=tty:/run/x/esp32-0070070d9394",
           "OTHER": "oep://30eda0e31108/x035"}
    hint = place.recorded_via_hint("oep://0070070D9394/v003f4u6-uia",
                                   place.parse("oep://0070070D9394/v003f4u6-uia"), env)
    assert hint == " (the probe is reached by a route: oep://0070070d9394/v003f4u6-uia?via=tty:/run/x/esp32-0070070d9394)"
    assert place.recorded_via_hint("oep://30eda0e31108/x035", place.parse("oep://30eda0e31108/x035"), env) == ""
    routed = "oep://0070070d9394/v003f4u6-uia?via=tty:/dev/ttyUSB7"
    assert place.recorded_via_hint(routed, place.parse(routed), env) == ""


def test_fqbn_and_clock_come_from_boards_txt():
    assert place.fqbn_of("CH32X035C8T6") == (
        "ch32-riscv-ug:ch32rv:CH32X035:part=CH32X035C8T6,resetpin=reset,wdtautostart=off", 48000000)
    assert place.fqbn_of("CH32V307VCT6")[0] == "ch32-riscv-ug:ch32rv:CH32V307:part=CH32V307VCT6,wdtautostart=off"
    with pytest.raises(place.PlaceError):
        place.fqbn_of("CH32X999Z9")


def fake_resolve(monkeypatch, tmp_path, *, info, record=None, port_record=None, address="oep://30eda0e31108/x035c8t6-s3",
                 memo=None, capabilities=None):
    root = sysfs(tmp_path, {"3-1.4.2": ("1209", "4f45", "30eda0e31108")})
    monkeypatch.setattr(place, "SYSFS", root)
    monkeypatch.setattr(place, "usb_device", lambda serial, sysfs=root: ("3-1.4.2", "1209", "4f45", serial))
    monkeypatch.setattr(place, "probe_facts", lambda a, p: dict(port="x035", labels=[], lines={"nrst": 32}, pads={},
                        port_record=port_record or {}, record=record or {}, warnings=[], snapshot={}))
    calls = []

    def chip(tool, address, part, log, env):
        calls.append(part)
        got = dict(info)
        if part and not got.get("sku"):
            got["sku"] = part
        return got
    monkeypatch.setattr(place, "chip_info", chip)
    monkeypatch.setattr(place, "tty_of", lambda topology, interface=None, sysfs=None: "/dev/ttyACM0")
    monkeypatch.setattr(place, "probe_capabilities", lambda tool, a, part, log, env: dict(capabilities or {}))
    return place.resolve(address, "ch32rv", None, tmp_path / "logs", record=memo), calls


X035 = dict(sku="CH32X035C8T6", family="CH32X035", uid="1ff9abcd880ebc48", chip_id="0x03510601")


def test_a_place_from_the_chip_and_the_records(monkeypatch, tmp_path):
    p, _ = fake_resolve(monkeypatch, tmp_path, info=X035, port_record={"target": "ch32x035-1ff9abcd880ebc48"},
                        record={"usb": {"to": "host"}, "defects": [{"id": "d", "lose": ["i2c"]}]})
    assert p["fqbn"] == "ch32-riscv-ug:ch32rv:CH32X035:part=CH32X035C8T6,resetpin=reset,wdtautostart=off" and p["f_cpu"] == 48000000
    assert p["power_hub"] == "3-1.4" and p["power_ports"] == [2]   # only the probe's own port
    assert p["dut_usb_serial"] == "1FF9ABCD880EBC48" and p["nrst_channel"] == 32
    assert p["cases"]["usb"] == "run" and p["cases"]["usb-peer"].startswith("skip")
    assert p["cases"]["wire"] == "skip: defect d (i2c)"
    assert p["cases"]["sd"].startswith("skip") and p["cases"]["power"].startswith("skip")


def test_another_board_on_the_port_is_refused(monkeypatch, tmp_path):
    with pytest.raises(place.PlaceError, match="another board"):
        fake_resolve(monkeypatch, tmp_path, info=X035, port_record={"target": "ch32x035-0123456789abcdef"})
    with pytest.raises(place.PlaceError, match="the address names"):
        fake_resolve(monkeypatch, tmp_path, info=X035, address="oep://30eda0e31108/x035c8t6-s3/ch32x035-0123456789abcdef")


def test_an_ambiguous_chip_takes_the_recorded_part_only_if_it_is_a_candidate(monkeypatch, tmp_path):
    v103 = dict(family="CH32V103", uid="1035abcd7869bc67", candidates=["CH32V103C8T6", "CH32V103R8T6"])
    with pytest.raises(place.PlaceError, match="leaves CH32V103C8T6, CH32V103R8T6"):
        fake_resolve(monkeypatch, tmp_path, info=v103)
    p, calls = fake_resolve(monkeypatch, tmp_path / "b", info=v103, port_record={"part": "CH32V103C8T6"})
    assert p["chip"] == "CH32V103C8T6" and calls == [None, "CH32V103C8T6"]
    with pytest.raises(place.PlaceError, match="not one of"):
        fake_resolve(monkeypatch, tmp_path / "c", info=v103, port_record={"part": "CH32V103R6T6"})
    # A WCH-Link has no port record: the part is in its tests/.env record (OEP_PORT_MEMO_<serial>).
    link = "wchlink://434A124C5596"
    with pytest.raises(place.PlaceError, match="OEP_PORT_MEMO_434A124C5596 as \"part\""):
        fake_resolve(monkeypatch, tmp_path / "d", info=v103, address=link)
    p, calls = fake_resolve(monkeypatch, tmp_path / "e", info=v103, address=link, memo={"part": "CH32V103R8T6"})
    assert p["chip"] == "CH32V103R8T6" and calls == [None, "CH32V103R8T6"]
    got = place.link_records_from_env({"OEP_PORT_MEMO_434A124C5596": '{"part": "CH32V103R8T6"}'})
    assert got == {"wchlink://434A124C5596": {"part": "CH32V103R8T6"}}
    with pytest.raises(place.PlaceError, match="part: the part number"):
        place.link_records_from_env({"OEP_PORT_MEMO_434A124C5596": '{"part": "v103"}'})


def test_a_peer_only_board_runs_the_peer_cases_alone():
    """peer_only (RECORDS 4.10): a second board of a series kept for its USB peer runs usb-peer* only."""
    from harness.bench import PEER_CASES
    items, caps = place.series_needs()
    c8 = dict(chip="CH32X035C8T6", kind="oep", lines={"tx": 1, "rx": 2},
              record={"usb": {"to": "esp32-s3", "serial": "58FA041040"}, "peer_only": True})
    cases = place.choose_cases(c8, items, caps)
    assert cases["usb-peer-host-media"] == "run" and cases["usb-peer"] == "run"
    assert all(case in PEER_CASES for case, state in cases.items() if state == "run")
    assert cases["gpio"] == cases["uart"] == "skip: the record's peer_only: this board runs the cases that need its USB peer"
    everything = place.choose_cases(dict(c8, record={"usb": c8["record"]["usb"]}), items, caps)
    assert everything["gpio"] == "run"
    assert records.check_core({"peer_only": True}) == [] and records.check_core({"peer_only": "yes"}) == ["peer_only: true or false"]


def test_a_bad_record_stops_before_the_chip_is_touched(monkeypatch, tmp_path):
    with pytest.raises(place.PlaceError, match="serial .* or, for a bridge without one, mac"):
        fake_resolve(monkeypatch, tmp_path, info=X035, record={"usb": {"to": "esp32-s3"}})


def test_peer_cases_and_usb_host_parts():
    items, caps = place.series_needs()
    f8 = dict(chip="CH32X035F8U6", kind="oep", lines={}, record={"usb": {"to": "esp32-s3", "serial": "58FA041040"}})
    cases = place.choose_cases(f8, items, caps)
    assert cases["usb-peer-fs"] == "run" and cases["usb-peer-host"] == "skip: CH32X035F8U6 has no USB host CH32RVUsbHost drives"
    c8 = dict(f8, chip="CH32X035C8T6")
    assert place.choose_cases(c8, items, caps)["usb-peer-host"] == "run"
    v307 = dict(chip="CH32V307VCT6", kind="wchlink", lines={}, record={})
    cases = place.choose_cases(v307, items, caps)
    assert cases["usb"] == "skip: no port of the record's usb is {to: host}" and cases["power"] == "skip: not on an OEP port"
    for case in place.LINE_CASES:
        if case == "pioc":                 # V307 has no PIOC: that skip comes first
            assert cases[case] == "skip: CH32V307 has no pioc"
        else:
            assert cases[case].startswith(f"skip: the {case} case drives"), "a WCH-Link has no OEP lines"
        assert place.choose_cases(f8, items, caps)[case] == "run"
    s3 = {"usb": {"to": "esp32-s3", "serial": "x"}}
    assert place.choose_cases(dict(v307, record=s3), items, caps)["usb-peer-host"] == "run"
    for chip in ("CH32V103R8T6",):   # the older USB: device and host
        cases = place.choose_cases(dict(v307, chip=chip, record=s3), items, caps)
        assert cases["usb-peer"] == cases["usb-peer-host"] == "run", chip
    for chip in ("CH32V407WEU6", "CH32X315MCU6"):   # the second-generation USBHS: a host too
        cases = place.choose_cases(dict(v307, chip=chip, record=s3), items, caps)
        assert cases["usb-peer"] == cases["usb-peer-host"] == "run", chip
    assert place.choose_cases(dict(v307, chip="CH32V003F4U6", record=s3), items, caps)["usb-peer"] == \
        "skip: CH32V003F4U6 has no USB controller"


def test_usb_per_controller():
    """usb per controller (a part wired on several): host cases on the one to the host, peer cases on the peer's."""
    items, caps = place.series_needs()
    h417 = dict(chip="CH32H417QEU6", kind="oep", lines={},
                record={"usb": {"full_speed": {"to": "rp2040", "port": "rp2040-h417"},
                                "super_speed": {"to": "host", "ss_only": True}}})
    cases = place.choose_cases(h417, items, caps)
    assert cases["usb"] == "run" and cases["usb-peer"] == "run"
    assert cases["usb-ss-iso"] == "run"                                  # USBSS: the SuperSpeed isochronous bursts
    assert cases["usb-peer-media"].startswith("skip: the RP2040")
    v307 = dict(chip="CH32V307VCT6", kind="wchlink", lines={}, record={"usb": {"to": "host"}})
    cases = place.choose_cases(v307, items, caps)
    assert cases["usb-media"] == "run" and cases["usb-ss-iso"] == "skip: CH32V307 has no controller for usb-ss-iso"
    assert records.check_core(h417["record"]) == []
    assert records.check_core({"usb": {"qq": {"to": "host"}}})          # an unknown controller
    assert records.check_core({"usb": {"full_speed": {"to": "nope"}}})
    assert records.check_core({"usb": {"fs": {"to": "host"}}})           # the core's names, not short ones           # each entry is checked as the single form
    assert records.usb_ports({"to": "host"}) == {"auto": {"to": "host"}}
    assert records.usb_ports(h417["record"]["usb"])["super_speed"] == {"to": "host", "ss_only": True}


def test_an_rp2040_peer_on_the_same_probe(monkeypatch, tmp_path):
    p, _ = fake_resolve(monkeypatch, tmp_path, info=X035, record={"usb": {"to": "rp2040", "port": "pico"}})
    assert p["usb_peer"] == "pico" and p["usb_peer_address"] == "oep://30eda0e31108/pico"
    assert p["cases"]["usb-peer"] == "run" and p["cases"]["usb-peer-host"] == "run"
    # The RP2040's host has no isochronous transfers.
    assert p["cases"]["usb-peer-media"].startswith("skip: the RP2040's USB host has no isochronous")
    with pytest.raises(place.PlaceError, match="usb.port"):
        fake_resolve(monkeypatch, tmp_path / "b", info=X035, record={"usb": {"to": "rp2040"}})


def test_a_hub_between_the_dut_and_its_peer(monkeypatch, tmp_path):
    # V407's USBHS1 to a Pico through a multi-TT hub (split transactions): the host cases check the path.
    assert records.check_core({"usb": {"high_speed": {"to": "rp2040", "port": "pico", "hub": "hs-mtt"}}}) == []
    p, _ = fake_resolve(monkeypatch, tmp_path, info=X035, record={"usb": {"to": "rp2040", "port": "pico", "hub": "fs"}})
    assert p["usb_peer_hub"] == "fs" and p["cases"]["usb-peer-host"] == "run"
    assert records.check_core({"usb": {"to": "rp2040", "port": "pico", "hub": "usb3"}})   # not a kind of hub
    assert records.check_core({"usb": {"to": "host", "hub": "fs"}})                     # a peer's entry only


def test_an_rp2040_peer_on_another_probe(monkeypatch, tmp_path):
    # A WCH-Link's DUT (V203RB) with a Pico whose SWD is on an OEP probe elsewhere.
    pico = {"usb": {"to": "rp2040", "port": "oep://80f1b2d835d6/rp2040-v203rb"}}
    p, _ = fake_resolve(monkeypatch, tmp_path, info=V203RB, address="wchlink://BC5F4B9807F7", memo=pico)
    assert p["usb_peer"] == "pico" and p["usb_peer_address"] == "oep://80f1b2d835d6/rp2040-v203rb"
    assert p["cases"]["usb-peer"] == "run"
    with pytest.raises(place.PlaceError, match="not one; write oep://"):
        fake_resolve(monkeypatch, tmp_path / "b", info=V203RB, address="wchlink://BC5F4B9807F7",
                     memo={"usb": {"to": "rp2040", "port": "rp2040-v203rb"}})
    s3, _ = fake_resolve(monkeypatch, tmp_path / "c", info=X035, record={"usb": {"to": "esp32-s3", "serial": "x"}})
    assert s3["usb_peer"] == "s3" and s3["cases"]["usb-peer-media"] == "run"


def test_an_esp32_p4_peer_on_the_usbhs():
    items, caps = place.series_needs()
    p4 = {"usb": {"to": "esp32-p4", "serial": "30:ED:A0:E3:14:F5"}}
    errors = []
    records._usb(p4["usb"], errors)
    assert errors == []
    v407 = dict(chip="CH32V407WEU6", kind="wchlink", lines={}, record=p4)
    cases = place.choose_cases(v407, items, caps)
    # Every device case runs (the P4's host has isochronous transfers) but the suspend one (EspUsbHost has no
    # suspend), and the host cases the P4 has sketches for.
    assert all(cases[c] == "run" for c in place.PEER_DEVICE_CASES if c not in place.ESP_HOST_LACKS)
    assert cases["usb-peer-power"] == place.ESP_HOST_LACKS["usb-peer-power"]
    assert cases["usb-peer-host"] == cases["usb-peer-host-classes"] == cases["usb-peer-host-input"] == "run"
    assert cases["usb-peer-host-storage"] == place.P4_LACKS["usb-peer-host-storage"]


def test_an_esp32_peer_found_by_mac(tmp_path):
    # A CH340 bridge has no USB serial: the record carries the MAC, and board-identify's name finds the tty.
    errors = []
    records._usb({"to": "esp32-s3", "mac": "7cdfa1fc77d0"}, errors)
    assert errors == []
    records._usb({"to": "esp32-s3"}, errors)
    assert errors and "mac" in errors[0]
    (tmp_path / "esp32-s3-7cdfa1fc77d0").touch()
    (tmp_path / "esp32-s3-d0cf1358fd94").touch()
    assert place.peer_tty(None, mac="7cdfa1fc77d0", identify=tmp_path) == str(tmp_path / "esp32-s3-7cdfa1fc77d0")
    with pytest.raises(place.PlaceError, match="0 board-identify names"):
        place.peer_tty(None, mac="000000000000", identify=tmp_path)


def test_record_checks():
    assert records.check_core({"board": "wch:CH32X035C8T-R0", "supply": {"from": "probe"},
                               "parts": {"sd": {"bus": "sd1", "clk": "pa5", "cmd": "pa7", "dat0": "pa6"},
                                         "eth": {"to": "lan"}},
                               "someone.else": {"kept": True}}) == []
    assert records.check_core({"board": "wch:CH32F&V208W-R0"}) == []   # WCH's own name, & and all
    errors = records.check_core({"board": "CH32X035", "parts": {"sd": {"bus": "spi", "sck": "PA5"}},
                                 "pd": {"vbus_pin": "pa1"}})
    assert any(e.startswith("board") for e in errors)
    assert any("lacks miso, mosi, cs" in e for e in errors) and any("PA5" in e for e in errors)
    assert any("go together" in e for e in errors)
    assert records.check_port({"target": "ch32x035-1ff9abcd880ebc48", "part": "CH32X035C8T6"}) == []
    assert records.check_port({"target": "CH32X035 1FF9"}) != []
    assert records.port_record_name("X035") == "oep.probe.memo/port/x035"
    assert records.core_record_name("X035") == "io.github.ch32-riscv-ug.arduino/port/x035"
    assert len(records.core_record_name("a" * 16)) <= 64


class FakeMemo:
    max_object = 2048

    def __init__(self, store):
        self.store = store

    def read(self, name):
        if name not in self.store:
            from oep_client import host as h, message as m
            raise h.Rejected(m.Result(0, m.REJECTED, m.NO_RESOURCE))
        return self.store[name]

    def write(self, name, data):
        self.store[name] = data

    def delete(self, name):
        del self.store[name]


def test_update_keeps_other_members_and_writes_only_changes(monkeypatch):
    pytest.importorskip("oep_client.memo")
    from oep_client import memo
    store = {"io.github.ch32-riscv-ug.arduino/port/x035": json.dumps({"board": "wch:A-1", "other.tool": 1}).encode()}
    monkeypatch.setattr(memo, "Memo", lambda host: FakeMemo(store))
    written = records.update(None, "X035", core_changes={"supply": {"from": "probe"}})
    after = json.loads(store["io.github.ch32-riscv-ug.arduino/port/x035"])
    assert after == {"board": "wch:A-1", "other.tool": 1, "supply": {"from": "probe"}} and len(written) == 1
    assert records.update(None, "x035", core_changes={"supply": {"from": "probe"}}) == {}
    with pytest.raises(ValueError, match="usb.to"):
        records.update(None, "x035", core_changes={"usb": {"to": "pc"}})
    records.update(None, "x035", port_changes={"target": "ch32x035-1ff9"})
    assert json.loads(store["oep.probe.memo/port/x035"]) == {"target": "ch32x035-1ff9"}
    # Emptying a record is refused, not done by deleting it (v208 / m030's records were found gone, 2026-11-12).
    with pytest.raises(ValueError, match="empty"):
        records.update(None, "x035", port_changes={"target": None})
    assert json.loads(store["oep.probe.memo/port/x035"]) == {"target": "ch32x035-1ff9"}


def test_a_part_without_a_peripheral_and_a_port_without_its_lines():
    from harness import series
    assert series.part_absent()["CH32M030"]["CH32M030G8R7"] == {"SPI1"}
    assert "USART1" not in series.part_capabilities("CH32X035", "CH32X035F8U6")
    items, caps = place.series_needs()
    g8 = dict(chip="CH32M030G8R7", kind="oep", port_name="m030", lines={"rx": 30, "swio": 31}, record={})
    cases = place.choose_cases(g8, items, caps)
    assert cases["spi"] == "skip: CH32M030G8R7 has no spi" and cases["softspi"] == "run"
    assert cases["uart"] == "skip: the probe labels no m030.tx"
    c8 = dict(g8, chip="CH32M030C8T7", lines={"rx": 30, "tx": 29})
    cases = place.choose_cases(c8, items, caps)
    assert cases["spi"] == "run" and cases["uart"] == "run"
    link = dict(g8, kind="wchlink", lines={})
    assert place.choose_cases(link, items, caps)["uart"] == "run"   # a WCH-Link's own UART bridge


def test_serial_routes_come_from_the_variant():
    from harness import series
    routes = series.serial_routes("CH32X035")
    assert (0, "PA2", "PA3") in routes[2] and (0, "PB10", "PB11") in routes[1]
    assert series.serial_routes("CH32NOPE") == {}


V203RB = dict(sku="CH32V203RBT6", family="CH32V20x", uid="88bf46b13f897019", chip_id="0x2034052c")
NO_SDI = {"monitor sdi": dict(supported=False, reason="SDI print forwarding is WCH-LinkE only"),
          "monitor dmdata": dict(supported=True, reason="any probe")}


def test_a_console_the_probe_cannot_carry_is_skipped(monkeypatch, tmp_path):
    p, _ = fake_resolve(monkeypatch, tmp_path, info=V203RB, address="wchlink://BC5F4B9807F7", capabilities=NO_SDI)
    assert p["cases"]["console-sdi"] == "skip: the probe: SDI print forwarding is WCH-LinkE only"
    assert p["cases"]["console-dmdata"] == "run"   # no row: left as it was


def test_a_wch_link_takes_its_record_from_the_environment(monkeypatch, tmp_path):
    eth = {"parts": {"eth": {"to": "lan"}}}
    p, _ = fake_resolve(monkeypatch, tmp_path, info=V203RB, address="wchlink://BC5F4B9807F7", memo=eth)
    assert p["record"] == eth and p["cases"]["eth"] == "run"
    p, _ = fake_resolve(monkeypatch, tmp_path / "b", info=V203RB, address="wchlink://BC5F4B9807F7")
    assert p["cases"]["eth"] == "skip: no eth in the record's parts"
    with pytest.raises(place.PlaceError, match="core record has errors"):
        fake_resolve(monkeypatch, tmp_path / "d", info=V203RB, address="wchlink://BC5F4B9807F7",
                     memo={"usb": {"to": "esp32-s3"}})


def test_an_oep_ports_record_from_oep_client_wins_with_a_warning(monkeypatch, tmp_path):
    eth = {"parts": {"eth": {"to": "lan"}}}
    p, _ = fake_resolve(monkeypatch, tmp_path, info=X035, memo=eth)
    assert p["record"] == eth and any("OEP_PORT_MEMO" in w for w in p["warnings"])
    p, _ = fake_resolve(monkeypatch, tmp_path / "b", info=X035, record=eth, memo=eth)
    assert p["record"] == eth and not any("OEP_PORT_MEMO" in w for w in p["warnings"])
    p, _ = fake_resolve(monkeypatch, tmp_path / "c", info=X035, record=eth)
    assert p["record"] == eth


def test_a_link_record_is_named_by_the_links_serial():
    eth = '{"parts": {"eth": {"to": "lan"}}}'
    assert place.link_records_from_env({"CH32RV_PROBE": "wchlink://x"}) == {}
    # An OEP port's (<unit>_<PORT>) is oep-client's.
    assert place.link_records_from_env({"OEP_PORT_MEMO_30EDA0E31108_X035C8T6_S3": "[1]"}) == {}
    got = place.link_records_from_env({"OEP_PORT_MEMO_bc5f4b9807f7": eth, "OEP_PORT_MEMO_49808F06CE30": eth})
    assert set(got) == {"wchlink://BC5F4B9807F7", "wchlink://49808F06CE30"}
    assert got[place.canonical("wchlink://bc5f4b9807f7")] == {"parts": {"eth": {"to": "lan"}}}
    for key, bad, why in (("OEP_PORT_MEMO_BC5F4B9807F7", "[1]", "not a JSON object"),
                          ("OEP_PORT_MEMO_BC5F4B9807F7", '{"parts": {"eth": {"to": "lan"}}', "single quotes"),
                          ("OEP_PORT_MEMO_BC5F4B9807F7", '{"parts": {"eth": {}}}', "OEP_PORT_MEMO_BC5F4B9807F7: "),
                          ("OEP_PORT_MEMO_x", eth, "USB serial")):
        with pytest.raises(place.PlaceError, match=why):
            place.link_records_from_env({key: bad})


def test_the_records_options_go_into_the_fqbn_under_ch32_test_options(monkeypatch, tmp_path):
    monkeypatch.delenv("CH32_TEST_OPTIONS", raising=False)
    p, _ = fake_resolve(monkeypatch, tmp_path, info=X035, record={"options": {"wdtautostart": "off", "opt": "os"}})
    assert p["fqbn"].endswith(",wdtautostart=off,opt=os")
    monkeypatch.setenv("CH32_TEST_OPTIONS", "wdtautostart=on")
    p, _ = fake_resolve(monkeypatch, tmp_path / "b", info=X035, record={"options": {"wdtautostart": "off"}})
    assert p["fqbn"].endswith(",wdtautostart=on"), "CH32_TEST_OPTIONS wins"
    with pytest.raises(place.PlaceError, match="has no wdtautostart=slow"):
        fake_resolve(monkeypatch, tmp_path / "c", info=X035, record={"options": {"wdtautostart": "slow"}})
    assert records.check_core({"options": {"vio18": "3v3", "wdtautostart": "off"}}) == []
    assert any(e.startswith("options:") for e in records.check_core({"options": {"vio18": 3}}))


def test_the_records_spi_names_its_cs():
    assert records.check_core({"spi": {"cs": "pa0"}}) == []
    assert records.check_core({"spi": {}})                            # cs is the member's point
    assert records.check_core({"spi": {"cs": "PA0"}})                 # a pad in lower case
    assert records.check_core({"spi": {"cs": "pa0", "sck": "pa5"}})   # only cs


def test_the_records_link_uart_names_dut_pads():
    assert records.check_core({"link_uart": {"tx": "pa9", "rx": "pa10"}}) == []
    assert records.check_core({"link_uart": {"tx": "pb6"}}) == []      # the DUT's TX alone (M030's motor board)
    assert records.check_core({"link_uart": {}}) == []                 # none (X315)
    assert records.check_core({"link_uart": {"tx": "PA9"}})            # a pad in lower case
    assert records.check_core({"link_uart": {"cts": "pa11"}})          # tx and rx only


def test_a_product_board_runs_flashing_and_its_own_cases():
    """A product board (UIAPduino) runs runtime and hid alone: its pads are the board's (the user, 2026-11-19)."""
    items, caps = place.series_needs()
    uiap = dict(chip="CH32V003F4U6", kind="oep", lines={"nrst": 1, "rx": 2, "tx": 3},
                record={"board": place.UIAPDUINO_BOARD, "supply": {"from": "probe"}})
    cases = place.choose_cases(uiap, items, caps)
    running = sorted(c for c, s in cases.items() if s == "run")
    assert running == ["hid", "runtime", "softusb", "softusb-consumer", "softusb-custom", "softusb-gamepad", "softusb-hid",
                       "softusb-mouse", "softusb-system", "softusb-upload"], running
    assert cases["gpio"].startswith("skip: a product board")


def test_the_weact_v00x_board_runs_its_software_usb():
    """The WeAct CH32V00x CoreBoard (V006 on 10-1): flashing and the software-USB cases; the generic boards the rest."""
    items, caps = place.series_needs()
    weact = dict(chip="CH32V006F8U6", kind="oep", lines={},
                 record={"board": place.WEACT_V00X_BOARD, "supply": {"from": "usb"}})
    cases = place.choose_cases(weact, items, caps)
    running = sorted(c for c, s in cases.items() if s == "run")
    assert running == sorted(("runtime",) + place.SOFTUSB_CASES), running


def test_a_second_port_of_a_kind_is_a_place_of_its_own():
    """Two ports to the host (or to peers): the first is the place's, the rest run_hardware's <target>-<port>; a place
    that chose a port opens that port's entry."""
    items, caps = place.series_needs()
    two = {"usb": {"full_speed": {"to": "host"}, "super_speed": {"to": "host", "ss_only": True},
                   "high_speed": {"to": "esp32-p4", "serial": "0"}}}
    assert place.usb_more_ports(two) == {"host": ["super_speed"], "peer": []}
    assert place.usb_more_ports({"usb": {"to": "host"}}) == {"host": [], "peer": []}
    h417 = dict(chip="CH32H417QEU6", kind="oep", lines={}, record=two)
    first = place.choose_cases(dict(h417), items, caps)
    assert not [c for c in first if c.startswith("usb@")]                 # no longer skipped as a second port
    assert first["usb"] == "run"
    second = place.choose_cases(dict(h417, usb_host_controller="super_speed"), items, caps)
    assert second["usb"] == "run" and second["usb-ss-iso"] == "run"
