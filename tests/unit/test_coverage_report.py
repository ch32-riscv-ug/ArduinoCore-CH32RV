"""tests/coverage.py: the coverage report from run_hardware.py's output (result.json, bench.json, junit files)."""
import importlib.util
import json
import pathlib
import sys

import pytest

REPO = pathlib.Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("coverage_report", REPO / "tests/coverage.py")
coverage = importlib.util.module_from_spec(spec)
spec.loader.exec_module(coverage)


def run_dir(tmp_path, target, chip, cases):
    """A run directory: cases is {case: {test name: "pass" | "fail" | "skip"}}."""
    run = tmp_path / f"run-{target}"
    (run / "cases" / target).mkdir(parents=True)
    (run / "bench.json").write_text(json.dumps({"targets": {target: {"chip": chip}}}))
    (run / "result.json").write_text(json.dumps({"cases": [dict(target=target, case=c, status="PASS") for c in cases]}))
    for case, tests in cases.items():
        d = run / "cases" / target / case
        d.mkdir()
        body = {"pass": "", "fail": "<failure message='x'/>", "skip": "<skipped message='no labels'/>"}
        rows = "".join(f'<testcase classname="" name="{n}">{body[o]}</testcase>' for n, o in tests.items())
        (d / "junit.xml").write_text(f"<testsuites><testsuite>{rows}</testsuite></testsuites>")
    return run


def test_series_and_once(tmp_path):
    a = run_dir(tmp_path, "x035-oep", "CH32X035C8T6",
                {"gpio": {"test_gpio_contract": "pass"}, "sd": {"test_sd_spi": "skip", "test_sd_sdio": "skip"},
                 "periph": {"test_planned[can]": "skip"}, "signals": {"test_pwm": "fail"}})
    b = run_dir(tmp_path, "v307-linke", "CH32V307VCT6", {"sd": {"test_sd_spi": "pass"}})
    caps = {s: set(c) for s, c in coverage.series_capabilities().items()}
    rows = coverage.collect([a, b / "result.json"], list(caps))
    text = coverage.report(rows, coverage.load_items(), caps)
    header = next(line for line in text.splitlines() if line.startswith("| series |"))
    cols = [c.strip() for c in header.strip("|").split("|")]
    x035 = [c.strip() for c in next(line for line in text.splitlines() if line.startswith("| CH32X035 |")).strip("|").split("|")]
    cell = dict(zip(cols, x035))
    assert cell["gpio"] == "✓" and cell["pwm"] == "✗" and cell["sd-sdio"] == "n/a" and cell["can"] == "n/a"
    assert cell["runtime"] == ""
    v003 = dict(zip(cols, [c.strip() for c in next(line for line in text.splitlines()
                                                     if line.startswith("| CH32V003 |")).strip("|").split("|")]))
    assert v003["sd-sdio"] == "n/a"
    assert "| sd-spi | ✓ | CH32V307 (v307-linke, run-v307-linke) |" in text


def test_every_item_names_a_case_run_hardware_knows():
    import sys
    sys.path.insert(0, str(REPO / "tests"))
    from harness.bench import CASES
    for item in coverage.load_items():
        assert item["scope"] in ("series", "once"), item
        assert set(item) <= {"id", "test", "scope", "needs", "any_of", "also", "not_on", "kind", "missing"}, item
        for test in coverage.tests_of(item):   # none: not covered yet, shown as "no test"
            assert test.partition("::")[0] in CASES, item


def test_a_list_of_tests_not_on_and_no_test(tmp_path):
    a = run_dir(tmp_path, "x035s3", "CH32X035F8U6", {"usb-peer": {"test_usb_peer": "pass"}})
    caps = {s: set(c) for s, c in coverage.series_capabilities().items()}
    text = coverage.report(coverage.collect([a], list(caps)), coverage.load_items(), caps)
    header = next(line for line in text.splitlines() if line.startswith("| series |"))
    cols = [c.strip() for c in header.strip("|").split("|")]

    def row(series):
        return dict(zip(cols, [c.strip() for c in next(line for line in text.splitlines()
                                                        if line.startswith(f"| {series} |")).strip("|").split("|")]))
    x035 = row("CH32X035")
    assert x035["usb-device"] == "✓"              # the S3 as the host counts for the device driver
    assert x035["wire-slave"] == "" and x035["interrupt"] == "" and x035["dac"] == "n/a"
    assert row("CH32V103")["usb-peer-host"] == "" and row("CH32V307")["usb-peer-host"] == ""
    # An item's `missing` series shows as not implemented (V103's host was, until 2026-11-17).
    items = [dict(i, missing=["CH32V103"]) if i["id"] == "usb-peer-host" else i for i in coverage.load_items()]
    text = coverage.report(coverage.collect([a], list(caps)), items, caps)
    assert row("CH32V103")["usb-peer-host"] == "未実装"
    assert row("CH32M030")["watchdog"] == "n/a"
    assert "| console-sdi | not run |  |" in text and "| taskkit | not run |  |" in text and "| servo | not run |  |" in text


def test_latest_run_shows_and_a_better_earlier_one_follows(tmp_path):
    import os
    old = run_dir(tmp_path, "old", "CH32V307VCT6", {"gpio": {"test_gpio_contract": "pass"}})
    new = run_dir(tmp_path, "new", "CH32V307VCT6", {"gpio": {"test_gpio_contract": "fail"}})
    os.utime(old / "result.json", (1, 1))
    caps = {s: set(c) for s, c in coverage.series_capabilities().items()}
    text = coverage.report(coverage.collect([new, old], list(caps)), coverage.load_items(), caps)
    header = next(line for line in text.splitlines() if line.startswith("| series |"))
    cols = [c.strip() for c in header.strip("|").split("|")]
    v307 = dict(zip(cols, [c.strip() for c in next(line for line in text.splitlines()
                                                     if line.startswith("| CH32V307 |")).strip("|").split("|")]))
    assert v307["gpio"] == "✗ (✓ before)"


def test_na_skip_and_a_case_that_failed_before_pytest(tmp_path):
    run = run_dir(tmp_path, "v003", "CH32V003F4U6", {"system": {"test_sleep": "skip"}})
    junit = run / "cases" / "v003" / "system" / "junit.xml"
    junit.write_text(junit.read_text().replace("message='no labels'", "message='n/a: unsupported'"))
    report = json.loads((run / "result.json").read_text())
    report["cases"].append(dict(target="v003", case="uart", status="FAIL"))
    (run / "result.json").write_text(json.dumps(report))
    caps = {s: set(c) for s, c in coverage.series_capabilities().items()}
    text = coverage.report(coverage.collect([run], list(caps)), coverage.load_items(), caps)
    header = next(line for line in text.splitlines() if line.startswith("| series |"))
    cols = [c.strip() for c in header.strip("|").split("|")]
    v003 = dict(zip(cols, [c.strip() for c in next(line for line in text.splitlines()
                                                     if line.startswith("| CH32V003 |")).strip("|").split("|")]))
    assert v003["uart"] == "✗" and v003["uart-formats"] == "✗"


def test_usb_axis():
    """The port a USB case ran on: the host cases on {to: host}, usb-peer* on the peer's; other cases have none."""
    per_port = {"usb": {"full_speed": {"to": "rp2040", "port": "rp2040-h417", "hub": "hs-mtt"},
                        "super_speed": {"to": "host", "ss_only": True}}}
    assert coverage.usb_axis(per_port, "usb-ss-iso") == "super_speed -> PC (SuperSpeed wires only)"
    assert coverage.usb_axis(per_port, "usb-peer-host") == "full_speed -> Pico via hs-mtt hub"
    assert coverage.usb_axis({"usb": {"to": "esp32-s3", "mac": "0"}}, "usb-peer") == "auto -> S3"
    assert coverage.usb_axis({"usb": {"to": "esp32-s3", "mac": "0"}}, "usb") == "? (no such port in the record)"
    assert coverage.usb_axis(per_port, "signals") is None
    two = {"usb": {"full_speed": {"to": "host"}, "super_speed": {"to": "host", "ss_only": True}}}
    assert coverage.usb_axis(two, "usb") == "full_speed -> PC"                    # the record's first
    assert coverage.usb_axis(two, "usb", {"usb_host_controller": "super_speed"}) == \
        "super_speed -> PC (SuperSpeed wires only)"                               # the place's own port


def test_usb_axis_names_the_pc_link(tmp_path):
    """With the PC the row has the link the test recorded in its junit file (usb_link); a peer's row does not."""
    record = {"usb": {"to": "host"}}
    assert coverage.usb_axis(record, "usb-upload", None, "FS via hs-mtt") == "auto -> PC, FS via hs-mtt"
    assert coverage.usb_axis({"usb": {"to": "esp32-s3", "mac": "0"}}, "usb-peer", None, "FS") == "auto -> S3"
    run = run_dir(tmp_path, "x035", "CH32X035F8U6", {"usb-classes": {"test_usb_classes_contract": "pass"}})
    (run / "bench.json").write_text(json.dumps({"targets": {"x035": {"chip": "CH32X035F8U6", "record": record}}}))
    junit = run / "cases" / "x035" / "usb-classes" / "junit.xml"
    junit.write_text(junit.read_text().replace(
        "</testcase>", '<properties><property name="usb_link" value="FS via hs-mtt"/></properties></testcase>'))
    axes = {}
    coverage.collect([run], list(coverage.series_capabilities()), axes)
    assert list(axes.values()) == ["auto -> PC, FS via hs-mtt"]
    # Skipped for want of the port: no row.
    (run / "bench.json").write_text(json.dumps({"targets": {"x035": {"chip": "CH32X035F8U6", "record": {}}}}))
    (run / "result.json").write_text(json.dumps({"cases": [dict(target="x035", case="usb-classes", status="SKIP")]}))
    axes = {}
    coverage.collect([run], list(coverage.series_capabilities()), axes)
    assert axes == {}


def test_usb_link_of(tmp_path):
    """The link's speed and the hubs from the root port on, out of sysfs."""
    pytest.importorskip("usb")
    pytest.importorskip("serial")
    sys.path.insert(0, str(REPO / "tests/instrumented/usb"))
    from usb_host import link_of
    for name, speed, protocol in (("3-1", "480", "01"), ("3-1.2", "480", "02"), ("3-1.2.4", "12", "00"),
                                  ("3-1.3", "12", "00"), ("3-1.3.1", "1.5", "00"), ("3-4", "480", "00"),
                                  ("4-2", "5000", "03"), ("4-2.1", "5000", "00")):
        d = tmp_path / name
        d.mkdir()
        (d / "speed").write_text(speed + "\n")
        (d / "bDeviceProtocol").write_text(protocol + "\n")
    assert link_of("3-1.2.4", tmp_path) == "FS via hs-stt, hs-mtt"
    assert link_of("3-1.3.1", tmp_path) == "LS via hs-stt, fs"
    assert link_of("3-4", tmp_path) == "HS"
    assert link_of("4-2.1", tmp_path) == "SS via ss"
