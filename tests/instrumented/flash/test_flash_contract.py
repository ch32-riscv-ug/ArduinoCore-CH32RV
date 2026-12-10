"""flash.units / flash.kept / flash.time: ch32rv_flash.h on the DUT itself
(tests/sketch_support/flash/flash.ino). No wiring. About 16 erases of two stores
at the end of flash per run.

- flash.units: erase and write on a scratch store: one and two units, a page,
  a page from unaligned data, a write shorter than a page off its start, a
  second write into what the first left erased (where a page takes more than
  one), and the refusals (the program itself, unaligned, past FLASH, empty, a
  link address).
- flash.kept: a value saved (erase, write) is read back by setup() after a
  software reset.
- flash.chip: getFlashChipSize() is whole erase units, no less than the build
  links, and the unit just below it erases, programs and reads back.
- flash.time: erasing a unit and writing its page takes a sane time; whether millis() kept up is
  recorded (it falls behind where the CPU stops while the flash is busy: V003,
  V00x, M030, V103, L103, X035, V205)."""
import json
import pathlib
import secrets
import time

import sys
sys.path.insert(0, str(pathlib.Path(__file__).parent))   # bench_ready.py is staged beside the test (run_hardware.py)
import bench_ready  # noqa: E402


def settings(test_file):
    return json.loads(pathlib.Path(test_file).with_name("case.json").read_text())


def ask(dut, line, reply, timeout=10):
    dut.write(line)
    return dut.expect(reply + rb"\r?\n", timeout=timeout)


def test_flash_contract(dut, record_property):
    build_id = settings(__file__)["build_id"]
    nonce = secrets.token_hex(4)
    m = bench_ready.ready(dut, rb" (\S+) (\d+) (\d+) ([0-9A-F]+)", nonce=nonce)
    assert m.group(1).decode() == build_id, "the DUT runs another build"
    erase_size, write_size, erased = int(m.group(2)), int(m.group(3)), int(m.group(4), 16)
    record_property("erase_size", erase_size)
    record_property("write_size", write_size)
    assert erase_size in (64, 128, 256, 4096, 8192) and write_size in (64, 128, 256)
    assert erased in (0xFFFFFFFF, 0xE339E339)

    # flash.units
    m = ask(dut, "units", rb"UNITS (\d+) ([0-9A-F]+)", timeout=30)
    assert int(m.group(1)) == 18
    assert int(m.group(2), 16) == 0, f"failed steps (bitmap, see flash.ino): {m.group(2).decode()}"

    # flash.kept
    value = secrets.randbelow(0xFFFFFFF0) + 1
    assert ask(dut, f"save {value}", rb"SAVE (\d)").group(1) == b"1"
    dut.write("restart")
    # Lines sent while the DUT restarts are lost; ready() asks again until the new run answers.
    time.sleep(1)
    bench_ready.ready(dut, rb" \S+ \d+ \d+ [0-9A-F]+", timeout=15)
    m = ask(dut, "boot", rb"BOOT (\d) (\d+)")
    assert m.group(1) == b"1" and int(m.group(2)) == value, "the saved value did not survive the reset"

    # flash.far: the flash past the zero-wait part, where the part has one
    m = ask(dut, "far", rb"FAR (\d+) (\d+) ([0-9A-F]+)", timeout=30)
    far, steps, failed = int(m.group(1)), int(m.group(2)), int(m.group(3), 16)
    record_property("far_size", far)
    if far:
        assert steps == 8 and failed == 0, f"far steps failed (bitmap, see flash.ino): {failed:x}"

    # flash.chip: getFlashChipSize(), measured on the chip, ends where the flash does
    m = ask(dut, "chip", rb"CHIP (\d+) (\d+) ([0-9A-F]+)", timeout=30)
    size, steps, failed = int(m.group(1)), int(m.group(2)), int(m.group(3), 16)
    record_property("flash_chip_size", size)
    assert failed == 0, f"getFlashChipSize() {size}: failed steps (bitmap, see flash.ino): {failed:x}"
    assert steps == 6

    # flash.time
    m = ask(dut, "time", rb"TIME (\d+) (\d+) (\d+)", timeout=15)
    us, ms, micros = map(int, m.groups())
    record_property("rewrite_us", us)
    record_property("millis_advance", ms)
    record_property("micros_advance", micros)
    assert 300 <= us <= 60000, "erasing a unit and writing its page took an unlikely time"
