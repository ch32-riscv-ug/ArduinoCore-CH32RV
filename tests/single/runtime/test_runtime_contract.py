"""runtime.init, runtime.time-progress, runtime.print-heap, console.round-trip."""
import json
import pathlib
import secrets
import time
import sys
sys.path.insert(0, str(pathlib.Path(__file__).parent))   # bench_ready.py is staged beside the test (run_hardware.py)
import bench_ready  # noqa: E402


def test_runtime_contract(dut, record_property):
    settings = json.loads(pathlib.Path(__file__).with_name("case.json").read_text())
    nonce = secrets.token_hex(4)
    match = bench_ready.ready(dut, rb" (\S+) (\d+)", nonce=nonce)
    assert match.group(1).decode() == settings["build_id"]
    assert int(match.group(2)) >= 1
    dut.write("init")
    dut.expect_exact("INIT 13579BDF 0 2468ACE0", timeout=10)
    dut.write("print")
    dut.expect_exact("PRINT ch321234 1234ABCD -42 1101", timeout=10)
    dut.write("heap")
    dut.expect_exact("HEAP 496", timeout=10)
    # <util/atomic.h>: the interrupts' state (1 on) at each step of nested blocks; <StreamString.h> carries the answer.
    dut.write("atomic")
    dut.expect_exact("ATOMIC 1010101 5 tail 0", timeout=10)
    started = time.monotonic()
    dut.write("time")
    m = dut.expect(rb"TIME (\d+) (\d+) (\d+)\r?\n", timeout=10)
    host_elapsed = time.monotonic() - started
    elapsed_ms, elapsed_us, f_cpu = map(int, m.groups())
    assert 45 <= elapsed_ms <= 100
    assert 800 <= elapsed_us <= 2500
    assert f_cpu == settings["f_cpu"]
    assert 0.035 <= host_elapsed < 10
    record_property("elapsed_ms", elapsed_ms)
    record_property("elapsed_us", elapsed_us)
    record_property("host_elapsed_s", host_elapsed)
    # A second challenge proves that loop and the monitor still work after the checks.
    nonce2 = secrets.token_hex(4)
    dut.write(f"ready {nonce2}")
    dut.expect_exact(f"READY {nonce2} {settings['build_id']}", timeout=10)
