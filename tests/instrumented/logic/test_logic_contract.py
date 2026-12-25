"""logic.continuous / logic.burst: CH32RVLogicCapture on a port of the DUT's own
(tests/sketch_support/logic/logic.ino). The sketch outputs a PWM from another
timer on a pin of that port; with the capture at 1 MS/s and the PWM at 10 kHz
(250 kS/s and 2.5 kHz with the small parts' 496-sample buffer), both from
F_CPU, every period is 100 samples. No wiring."""
import json
import pathlib
import secrets
import sys
sys.path.insert(0, str(pathlib.Path(__file__).parent))   # bench_ready.py is staged beside the test (run_hardware.py)
import bench_ready  # noqa: E402


def settings(test_file):
    return json.loads(pathlib.Path(test_file).with_name("case.json").read_text())


def ask(dut, line, reply, timeout=10):
    dut.write(line)
    return dut.expect(reply + rb"\r?\n", timeout=timeout)


def test_logic_contract(dut, record_property):
    nonce = secrets.token_hex(4)
    m = bench_ready.ready(dut, rb" (\S+) (\d+) (\d+)", nonce=nonce)
    assert m.group(1).decode() == settings(__file__)["build_id"], "the DUT runs another build"
    record_property("capture_timer", int(m.group(2)))
    samples = int(m.group(3))
    rate = 1000000 if samples >= 2048 else 250000
    per_half = samples // 2 // 100        # whole periods a half can hold

    # logic.continuous, on the sketch's own choice of pin.
    m = ask(dut, f"run {rate} {rate // 100}",
            rb"LOGIC (?:NONE|FAIL \S+|(\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+))", timeout=15)
    assert m.group(1), m.group(0).decode()
    pin, port, bit, pwm_timer, got, count, lo, hi, overruns, halves, changed = (int(g) for g in m.groups())
    record_property("changed_bits", hex(changed))
    record_property("pwm_level", ask(dut, "level", rb"LEVEL [\d ]+").group(0).decode())
    record_property("pin", f"{pin} port {port} bit {bit} pwm TIM{pwm_timer}")
    assert got == rate
    assert halves == 8 and overruns == 0
    assert changed >> bit & 1, f"P{'ABCDEF'[port]}{bit} never changed: the PWM did not come out"
    assert count >= 8 * (per_half - 1), "the PWM's edges are missing"
    assert (lo, hi) == (100, 100), f"periods {lo}..{hi} samples, not 100"

    # logic.burst: as fast as the DMA goes (about F_CPU / 5) with the PWM at 100 kHz, so
    # the buffer holds several periods; they only need to be steady (the DMA's own pace)
    m = ask(dut, "burst 100000", rb"BURST (\d+) (\d+) (\d+) (\d+)", timeout=10)
    burst, count, lo, hi = (int(g) for g in m.groups())
    if count < 3 and burst:
        # A fast part's DMA (X315 at 240 MHz: 480 samples a period) fits fewer: a PWM that puts 8 periods in the
        # buffer at the rate just measured.
        m = ask(dut, f"burst {burst * 8 // samples}", rb"BURST (\d+) (\d+) (\d+) (\d+)", timeout=10)
        burst, count, lo, hi = (int(g) for g in m.groups())
    record_property("burst_rate", burst)
    assert burst > rate
    assert count >= 3 and hi - lo <= 4, f"burst periods {lo}..{hi} over {count}"


RING = rb" (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)"


def ring(dut, line, head, timeout=15):
    m = ask(dut, line, head + rb"(?:" + RING + rb"| NONE| FAIL \S+)", timeout=timeout)
    assert m.group(1) or b"NONE" in m.group(0), m.group(0).decode()
    return [int(g) for g in m.groups()] if m.group(1) else None


def test_logic_ring(dut, record_property):
    """logic.ring: startRing() / readBlock(), every edge of the PWM where its period puts it, from block to block; the
    same on CH32H41x's UHSIF at 200 MS/s, past the 2^32nd sample and with its interrupt held off for longer than a block."""
    nonce = secrets.token_hex(4)
    m = bench_ready.ready(dut, rb" (\S+) (\d+) (\d+)", nonce=nonce)
    samples = int(m.group(3))
    rate, blocks = (1000000, 8) if samples >= 2048 else (250000, 4)
    ask(dut, f"run {rate} {rate // 100}", rb"LOGIC \d+[\d ]+", timeout=15)          # picks the pin
    got, block, read, skipped, breaks, _, written = ring(dut, f"ring {rate} {rate // 100} {blocks} 1000 0", b"RING")
    record_property("ring", [got, block, read, skipped, breaks, written])
    assert got == rate and (skipped, breaks) == (0, 0)
    assert read * block > 0.98 * rate and 0 <= written - read * block < 2 * block

    clean = ring(dut, "uhsif 200000000 100000 8 22500 0", b"UHSIF", timeout=40)
    if clean is None:
        return                                                                    # no UHSIF
    got, block, read, skipped, breaks, _, written = clean
    record_property("uhsif", clean)
    assert got == 200000000 and (skipped, breaks) == (0, 0)
    assert read * block > 2 ** 32, "it did not get past the wrap of the 32-bit sample count"
    assert (written - read * block) % 2 ** 32 < 2 * block
    # Interrupts off for five blocks every 20 ms: only then blocks are missing, and the ones handed over are whole.
    got, block, read, skipped, breaks, times, _ = held = ring(dut, "uhsif 200000000 100000 8 1000 200", b"UHSIF")
    record_property("uhsif_held_off", held)
    assert times >= 40 and breaks == 0, f"{breaks} breaks inside what was handed over as whole"
    assert skipped >= times and 0.98 * got < (read + skipped) * block < 1.02 * got
