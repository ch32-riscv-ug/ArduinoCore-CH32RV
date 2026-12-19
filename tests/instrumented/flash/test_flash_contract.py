"""flash.units / flash.kept / flash.time: ch32rv_flash.h on the DUT itself
(tests/sketch_support/flash/flash.ino). No wiring. About 34 erases of the stores
at the end of flash per run.

- flash.units: on a scratch store, write_unit of a unit, the next one (the
  first left as it was), the first again over what it held; read_unit of it;
  erase_unit of it (the next left as it was); the refusals of all three
  (the program itself, not on a unit, past the code flash, a link address,
  RAM); write_unit of len bytes from an odd address (the rest of the page
  0xFF, the pages after erased), more than a unit refused, none erasing it;
  CH32RV_FLASH_WRITE / READ of one and a half units.
- flash.dual: CH32RV_FLASH_STORE_DUAL: nothing found in erased banks, writes
  in turn, a damaged or cut-off bank passed over, the generation wrapping,
  one and a half units.
- flash.kept: a value saved with CH32RV_FLASH_WRITE is read back by setup()
  (CH32RV_FLASH_READ) after a software reset.
- flash.chip: getFlashChipSize() is whole erase units, no less than the build
  links, and the unit just below it erases, programs and reads back.
- flash.time: one write_unit takes a sane time; whether millis() kept up is
  recorded (the CPU stops while the flash is busy on V003, V00x, M030, V103,
  L103, X035, V205)."""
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
    assert int(m.group(1)) == 22
    assert int(m.group(2), 16) == 0, f"failed steps (bitmap, see flash.ino): {m.group(2).decode()}"

    # flash.dual
    m = ask(dut, "dual", rb"DUAL (\d+) ([0-9A-F]+)", timeout=60)
    assert int(m.group(1)) == 11
    assert int(m.group(2), 16) == 0, f"failed dual steps (bitmap, see flash.ino): {m.group(2).decode()}"

    # flash.kept
    value = secrets.randbelow(0xFFFFFFF0) + 1
    assert ask(dut, f"save {value}", rb"SAVE (\d)").group(1) == b"1"
    dut.write("restart")
    # Lines sent while the DUT restarts are lost; ready() asks again until the new run answers.
    time.sleep(1)
    bench_ready.ready(dut, rb" \S+ \d+ \d+ [0-9A-F]+", timeout=15)
    m = ask(dut, "boot", rb"BOOT (\d) (\d+)")
    assert m.group(1) == b"1" and int(m.group(2)) == value, "the saved value did not survive the reset"

    # flash.far: the flash past the zero-wait part, where the part has one: a sketch's writes there, and a table
    # CH32RV_FLASH_FAR_CONST put there for the upload to write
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
    assert 300 <= us <= 60000, "one write_unit took an unlikely time"
