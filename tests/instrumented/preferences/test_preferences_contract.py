"""preferences (case preferences): libraries/Preferences on the chip, with no wiring
(tests/sketch_support/preferences/preferences.ino). About 90 writes of the set of values per run, spread over the area.

preferences.order: PREFERENCES_AREA(size, a_prefs) puts the area before the CH32RV_FLASH_STOREs, which stay at the end
of the flash.
preferences.types: every type put and read back, what is refused, the namespaces apart, an unchanged put that writes
nothing.
preferences.random: random puts and removes of 8 keys against a copy in RAM, all read back after each; the stores beside
the area untouched; how long a put and a get take (recorded).
preferences.kept: a value put is there after a software reset, and still after more puts to another namespace.

The power cut at any step of a write, a flash that refuses it, the area made larger or smaller:
tests/unit/test_preferences.py, on the host."""
import json
import pathlib
import secrets
import sys
import time

import pytest
sys.path.insert(0, str(pathlib.Path(__file__).parent))   # bench_ready.py is staged beside the test (run_hardware.py)
import bench_ready  # noqa: E402


def settings(test_file):
    return json.loads(pathlib.Path(test_file).with_name("case.json").read_text())


def ask(dut, line, reply, timeout=10):
    dut.write(line)
    return dut.expect(reply + rb"\r?\n", timeout=timeout)


@pytest.fixture
def ready(dut, record_property):
    m = bench_ready.ready(dut, rb" (\S+) (\d+) (\d+)", nonce=secrets.token_hex(4))
    assert m.group(1).decode() == settings(__file__)["build_id"], "the DUT runs another build"
    record_property("area", int(m.group(2)))
    record_property("unit", int(m.group(3)))


def test_order(dut, ready):
    assert ask(dut, "order", rb"ORDER (\d)").group(1) == b"1", "the area is not where its name puts it"


def test_types(dut, ready):
    m = ask(dut, "types", rb"TYPES (\d+) ([0-9A-F]+)", timeout=30)
    assert int(m.group(1)) == 18
    assert int(m.group(2), 16) == 0, f"failed steps (bitmap, see preferences.ino): {m.group(2).decode()}"


def test_kept_and_random(dut, ready, record_property):
    value = secrets.randbelow(0xFFFFFFF0) + 1
    assert ask(dut, f"save {value}", rb"SAVE (\d)").group(1) == b"1"
    m = ask(dut, f"rand 50 {secrets.randbelow(1 << 31)}", rb"RAND" + rb" (\d+)" * 5, timeout=60)
    puts, wrong, average, longest, get = (int(x) for x in m.groups())
    record_property("random", json.dumps(dict(puts=puts, wrong=wrong, put_us=average, put_longest_us=longest, get_longest_us=get)))
    assert wrong == 0, f"{wrong} of what was read back was wrong"
    dut.write("restart")
    # Lines sent while the DUT restarts are lost; ready() asks again until the new run answers.
    time.sleep(1)
    bench_ready.ready(dut, rb" \S+ \d+ \d+", timeout=15)
    m = ask(dut, "boot", rb"BOOT (\d) (\d+)")
    assert m.group(1) == b"1" and int(m.group(2)) == value, "the value did not survive the reset"
