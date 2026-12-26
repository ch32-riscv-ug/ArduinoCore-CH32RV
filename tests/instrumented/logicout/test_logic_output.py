"""logicout (case logicout): CH32RVLogicOutput (tests/sketch_support/logicout/logicout.ino) on up to four labelled
`<port>@<pad>` lines of the one DUT port that has the most of them (bench_lines.py gpio_lines; bits 0-15).

The DUT puts a counter on them, bit k on the k-th line, at 10 kS/s: line k is a square at 10000 / 2^(k+1) Hz, half
duty. The waveforms are WireSkein's to judge (pytest-embedded-wireskein's ws_run), from one capture at 1 MS/s that
streams while the test goes through its sections (ws_capture.stream): the counter once more round and round
(startContinuous, 64 samples), the same counter with its halves refilled by the sketch (writeBuffer: a refill that
came late would put the old half out again and break the squares; underruns 0 besides), and stopped (the pins
inputs again, held low by the probe's pull-downs). Frequencies within WireSkein's 2 % (the DUT's internal
oscillator).

Then, without the probe: the samples the DMA moved in 200 ms (its own half count) at 1 MS/s and at maxRate() (F_CPU /
11) within 2 % of the rate the DUT set, and playBurst()'s rate recorded (64 samples timed by micros(): a rough figure)."""
import json
import pathlib
import sys

import pexpect
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).parent))   # bench_lines.py, ws_capture.py are staged beside the test
from bench_lines import gpio_lines
import ws_capture
from wireskein.runlog import becomes
import bench_ready   # staged beside the test (run_hardware.py)

RATE = 10_000          # the counter's samples a second
CAPTURE = 1_000_000    # the probe's stream, as signals': line 0 (5 kHz) gets 200 samples a period
HOLD_S = 0.15          # the slowest line (625 Hz) shows 90 periods
WAVE = dict(min_periods=20, within_s=0.3)


def settings(test_file):
    return json.loads(pathlib.Path(test_file).with_name("case.json").read_text())


def ask(dut, line, reply, timeout=10):
    dut.write(line)
    return dut.expect(reply + rb"\r?\n", timeout=timeout)


def chosen_lines(oep_host, case):
    """(port index, up to four lines of it in bit order): the port with the most labelled lines, or skip."""
    by_port = {}
    for line in gpio_lines(oep_host, case["target"]):
        port, bit = "ABCDEFGHIJK".index(line["pad"][1]), int(line["pad"][2:])
        if bit < 16 and port < 6:
            by_port.setdefault(port, []).append((bit, line))
    if not by_port:
        pytest.skip("the probe labels no <port>@<pad> line")
    port, lines = max(by_port.items(), key=lambda kv: len(kv[1]))
    return port, [line for _, line in sorted(lines, key=lambda bl: bl[0])[:4]]


def test_logic_output(dut, oep_host, ws_run, record_property):
    case = settings(__file__)
    m = bench_ready.ready(dut, rb" (\S+) (\d+)", timeout=15)
    assert m.group(1).decode() == case["build_id"], "the DUT runs another build"
    record_property("timer", int(m.group(2)))
    port, lines = chosen_lines(oep_host, case)
    mask = sum(1 << int(line["pad"][2:]) for line in lines)
    pads = [line["pad"] for line in lines]
    record_property("pins", " ".join(pads))
    squares = [becomes(pad, freq_hz=RATE / 2 ** (k + 1), duty=0.5, **WAVE) for k, pad in enumerate(pads)]
    stats = {}

    def command(wait, line, reply):
        ws_run.command(line)
        dut.write(line)
        for _ in range(60):
            try:
                got = dut.expect(reply + rb"\r?\n", timeout=0.05)
                ws_run.reply(got.group(0).decode())
                return got
            except pexpect.TIMEOUT:
                wait(0.05)
        raise AssertionError(f"no reply to {line!r}")

    def steps(wait):
        with ws_run.section(1, f"logic output on {' '.join(pads)}"):
            with ws_run.section(2, "counter", expect=squares):
                got = command(wait, f"lout {port} {mask:x} {RATE}", rb"LOUT (\d) (\d+)")
                assert got.group(1) == b"1", "CH32RVLogicOutput did not start"
                assert int(got.group(2)) == RATE
                wait(HOLD_S)
            with ws_run.section(2, "refilled", expect=squares):
                got = command(wait, f"loutref {port} {mask:x} {RATE}", rb"LOUTREF (\d) (\d+)")
                assert got.group(1) == b"1", "CH32RVLogicOutput did not start"
                wait(HOLD_S)
                got = command(wait, "loutstat", rb"LOUTSTAT (\d+) (\d+)")
                stats["sent"], stats["underruns"] = int(got.group(1)), int(got.group(2))
            with ws_run.section(2, "stopped", expect=[becomes(pad, level=0) for pad in pads]):
                command(wait, "loutoff", rb"LOUTOFF")
                wait(0.05)

    # Undriven before and after, the pads float: the probe's pull-downs hold them low.
    from oep_client import core
    from oep_client.fixture import Gpio
    host = oep_host.host
    gpio = Gpio(host)
    chans = [line["channel"] for line in lines]
    core.plan_apply(host, [(gpio.fn, 1, ch) for ch in chans])
    try:
        for ch in chans:
            gpio.configure(ch, Gpio.INPUT_PULLDOWN)
        # The probe's glitch filter, as signals': while the DUT has let the lines go, the edges of the command on the
        # console's UART show on V407's PA0 as pulses of under 50 ns, sampled as 1 us ones (2026-12-27: 64 in 1100
        # characters, none with the filter).
        ws_capture.stream(ws_run, oep_host, lines, rate=CAPTURE, steps=steps, glitch_filter_ns=25)
    finally:
        for ch in chans:
            gpio.configure(ch, Gpio.INPUT)
        core.plan_release(host, [gpio.fn])

    record_property("halves_sent", stats.get("sent"))
    assert stats.get("underruns") == 0, f"refilled halves came late: {stats}"
    assert stats.get("sent", 0) > 0

    # The DMA's own count of what it moved, at 1 MS/s and at the ceiling.
    paced = []
    for rate in (1_000_000, 1 << 31):          # 2^31: clamped to maxRate()
        m = ask(dut, f"pace {port} {mask:x} {rate}", rb"PACE (\d+) (\d+)", timeout=10)
        got, moved = int(m.group(1)), int(m.group(2))
        record_property(f"pace_{'max' if rate >> 30 else rate}", f"{got} set, {moved} moved a second")
        assert got > 0, "CH32RVLogicOutput did not start"
        assert abs(moved - got) <= got * 0.02, f"{got} S/s set, {moved} S/s moved"
        paced.append(got)
    m = ask(dut, f"burst {port} {mask:x}", rb"BURST (\d+)")
    record_property("burst_rate", int(m.group(1)))
    assert int(m.group(1)) > 0, "playBurst() did not finish"
