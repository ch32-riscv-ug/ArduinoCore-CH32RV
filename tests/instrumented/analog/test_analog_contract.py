"""analog (case analog): the DAC through analogWrite() (tests/sketch_support/analog/analog.ino), no wiring.

analog.dac: on each pad the variant names as a DAC output (CH32RV_DAC1_PIN / CH32RV_DAC2_PIN), analogWrite() at
0, 1/4, 1/2, 3/4 and full scale, with the default 8-bit resolution and with analogWriteResolution(12), each read
back by analogRead() on the same pad eight times: the mean within 4 % of the ADC's full scale of the value written
(the DAC's and the ADC's offsets and gains together, on the chip's own supply), the eight readings within 1 % of
each other (a steady output). A part without a DAC skips.

The series with a DAC: V30x / V317 / V4x7 / H41x."""
import json
import pathlib
import secrets

import pytest
import sys
sys.path.insert(0, str(pathlib.Path(__file__).parent))   # bench_ready.py is staged beside the test (run_hardware.py)
import bench_ready  # noqa: E402


def settings(test_file):
    return json.loads(pathlib.Path(test_file).with_name("case.json").read_text())


def ask(dut, line, reply, timeout=10):
    dut.write(line)
    return dut.expect(reply + rb"\r?\n", timeout=timeout)


def test_dac(dut, record_property):
    case = settings(__file__)
    nonce = secrets.token_hex(4)
    m = bench_ready.ready(dut, rb" (\S+)", nonce=nonce)
    assert m.group(1).decode() == case["build_id"], "the DUT runs another build"
    pins = [int(p) for p in ask(dut, "dacpins", rb"DACPINS (-?\d+) (-?\d+)").groups() if int(p) >= 0]
    if not pins:
        pytest.skip("n/a: the part has no DAC output")
    readings, wrong = {}, []
    for pin in pins:
        for bits in (8, 12):
            top = (1 << bits) - 1
            for share in (0, 0.25, 0.5, 0.75, 1):
                value = round(top * share)
                mean, lo, hi, full = (int(x) for x in ask(dut, f"dac {pin} {value} {bits}",
                                                          rb"DAC (\d+) (\d+) (\d+) (\d+)").groups())
                want = value / top * full
                readings[f"{pin}/{bits}/{value}"] = [mean, lo, hi]
                if abs(mean - want) > 0.04 * full:
                    wrong.append(f"pin {pin} {bits}-bit {value}: read {mean} of {full}, want about {want:.0f}")
                if hi - lo > 0.01 * full:
                    wrong.append(f"pin {pin} {bits}-bit {value}: readings {lo}..{hi} do not hold steady")
    record_property("readings", json.dumps(readings))
    assert not wrong, " | ".join(wrong)


# (mode, bits, steps a second, base): a triangle of 2046 steps (10 ms), noise, and a 32-sample ramp at 1 kHz.
WAVES = [("t", 10, 200_000, 1024), ("n", 8, 100_000, 2048), ("p", 10, 32_000, 1024)]


def test_dac_waves(dut, record_property):
    """CH32RVDac on each DAC channel, read back by analogRead() on its own pad (no wiring): the converter's triangle
    (10 bits above 1024), its noise (8 bits above 2048) and a 32-sample ramp played by DMA, each for 200 reads 100 us
    apart while it runs. The lowest and highest reads within 4 % of the ADC's full scale of the wave's bottom and top
    (as test_dac judges a steady value; the reads may miss the very ends, so the band is measured inwards only), the
    reads changing more than 50 times (it moves), and the step rate within 1 % of the one asked for."""
    case = settings(__file__)
    nonce = secrets.token_hex(4)
    m = bench_ready.ready(dut, rb" (\S+)", nonce=nonce)
    assert m.group(1).decode() == case["build_id"], "the DUT runs another build"
    pins = ask(dut, "dacpins", rb"DACPINS (-?\d+) (-?\d+)").groups()
    channels = [k + 1 for k, p in enumerate(pins) if int(p) >= 0]
    if not channels:
        pytest.skip("n/a: the part has no DAC output")
    results, wrong = {}, []
    for channel in channels:
        for mode, bits, hz, base in WAVES:
            m = ask(dut, f"dacwave {channel} {mode} {bits} {hz} {base}",
                    rb"DACWAVE (\d)(?: (\d+) (\d+) (\d+) (\d+) (\d+) (\d+))?")
            name = f"DAC{channel} {mode}"
            if m.group(1) != b"1":
                wrong.append(f"{name}: refused")
                continue
            rate, lo, hi, mean, changes, full = (int(x) for x in m.groups()[1:])
            results[name] = dict(rate=rate, lo=lo, hi=hi, mean=mean, changes=changes)
            bottom, top = base / 4095 * full, (base + (1 << bits) - 1) / 4095 * full
            if lo < bottom - 0.04 * full or lo > bottom + 0.04 * full + 0.25 * (top - bottom):
                wrong.append(f"{name}: lowest read {lo}, the wave's bottom about {bottom:.0f}")
            if hi > top + 0.04 * full or hi < top - 0.04 * full - 0.25 * (top - bottom):
                wrong.append(f"{name}: highest read {hi}, the wave's top about {top:.0f}")
            if changes <= 50:
                wrong.append(f"{name}: the reads changed {changes} times in 200: not moving")
            if abs(rate - hz) > 0.01 * hz:
                wrong.append(f"{name}: {rate} steps a second, asked {hz}")
    record_property("waves", json.dumps(results))
    assert not wrong, " | ".join(wrong)


# (DAC1's value, DAC2's value, timer rate or 0 free-running)
DUAL_SIMULTANEOUS = [(1024, 3072, 0), (3072, 1024, 10_000)]
# DAC1's square: 0 and 4095 alternately, each held 1 / DUAL_SQUARE_HZ
DUAL_SQUARE_HZ = 50_000


def test_adc_dual(dut, record_property):
    """CH32RVAdcStream's dual mode, read on the DAC pads (no wiring). Simultaneous: DAC1 and DAC2 hold two values,
    ADC1 converts DAC1's pad and ADC2 DAC2's in the same rounds, free-running and on a 10 kHz timer: each side's mean
    within 4 % of full scale of its own DAC (test_dac's band) and steady within 1 % - a swapped or shifted pair would
    put the other value there; the timer's rate within 1 %. Interleaved: DAC1 plays a square (each level held
    1 / 50 kHz), both ADCs in turn on its pad: cut at mid-scale, every whole run as long as the level lasts at the
    rate sampleRate() reports, within 20 % (pairs out of time order would cut runs of 1 or 2 samples), and that rate
    1.6 .. 2.4 times one ADC's alone at the same step; beginInterleaved(Slow) the same, its rate 0.8 .. 1.2 times one
    ADC's at the shortest step (a sample every 14 ADC clocks). A series without the second ADC or the DACs skips."""
    case = settings(__file__)
    nonce = secrets.token_hex(4)
    m = bench_ready.ready(dut, rb" (\S+)", nonce=nonce)
    assert m.group(1).decode() == case["build_id"], "the DUT runs another build"
    probe = ask(dut, "adcdual s 0 0 0", rb"(ADCDUAL [^\r\n]*|UNKNOWN adcdual)")
    if probe.group(1).startswith(b"UNKNOWN"):
        pytest.skip("n/a: no dual ADC (CH32RV_ADC_DUALMOD_SHIFT) or no two DAC pads")
    results, wrong = {}, []
    for v1, v2, hz in DUAL_SIMULTANEOUS:
        name = f"simultaneous {v1}/{v2} " + (f"timer {hz}" if hz else "free")
        m = ask(dut, f"adcdual s {v1} {v2} {hz}", rb"ADCDUAL (\d)((?: \d+){7})?")
        if m.group(1) != b"1":
            wrong.append(f"{name}: refused or no data")
            continue
        rate, m1, lo1, hi1, m2, lo2, hi2 = (int(x) for x in m.group(2).split())
        results[name] = dict(rate=rate, adc1=[m1, lo1, hi1], adc2=[m2, lo2, hi2])
        full = 4095
        for side, want, mean, lo, hi in (("ADC1", v1, m1, lo1, hi1), ("ADC2", v2, m2, lo2, hi2)):
            if abs(mean - want) > 0.04 * full:
                wrong.append(f"{name}: {side} read {mean}, its DAC holds {want}")
            if hi - lo > 0.01 * full:
                wrong.append(f"{name}: {side} {lo}..{hi} does not hold steady")
        if hz and abs(rate - hz) > 0.01 * hz:
            wrong.append(f"{name}: {rate} rounds a second, asked {hz}")
    for name, arg, ratio in (("interleaved", "", (1.6, 2.4)), ("slow interleaved", " s", (0.8, 1.2))):
        m = ask(dut, f"adcdual i {DUAL_SQUARE_HZ}{arg}", rb"ADCDUAL (\d)((?: \d+){5})?")
        if m.group(1) != b"1":
            wrong.append(f"{name}: refused or no data")
            continue
        rate, runs, shortest, longest, single = (int(x) for x in m.group(2).split())
        results[name] = dict(rate=rate, runs=runs, shortest=shortest, longest=longest, single=single)
        want = rate / DUAL_SQUARE_HZ
        if runs < 3:
            wrong.append(f"{name}: {runs} whole runs in 1024 samples at {rate}/s")
        elif shortest < 0.8 * want or longest > 1.2 * want:
            wrong.append(f"{name}: runs {shortest}..{longest} samples, the level lasts {want:.1f}")
        if not single or not ratio[0] <= rate / single <= ratio[1]:
            wrong.append(f"{name}: {rate} samples a second against {single} for one ADC")
    record_property("dual", json.dumps(results))
    assert not wrong, " | ".join(wrong)


BOTH_HZ = 2_000     # the pairs swap 2000 times a second: about 10 swaps in the 256 rounds (~2.6 ms at 100 k)


def test_dac_both(dut, record_property):
    """CH32RVDac::playBoth(): DAC1 and DAC2 on one trigger from the dual holding register, swapping 500 and 3595 (two
    opposite squares) 2000 times a second, read on their pads by ADC1 and ADC2 converting simultaneously (dual mode,
    no wiring): each side spans both values (within 4 % of full scale) and the two sum to 4095 within 400 in all but
    3 of 256 rounds - a pair that changed apart would leave rounds near 1000 or 7190 until the second one changed.
    The series without two DAC pads or the dual ADC skip."""
    case = settings(__file__)
    nonce = secrets.token_hex(4)
    m = bench_ready.ready(dut, rb" (\S+)", nonce=nonce)
    assert m.group(1).decode() == case["build_id"], "the DUT runs another build"
    m = ask(dut, f"dacboth {BOTH_HZ}", rb"(DACBOTH [^\r\n]*|UNKNOWN dacboth)")
    if m.group(1).startswith(b"UNKNOWN"):
        pytest.skip("n/a: no dual ADC (CH32RV_ADC_DUALMOD_SHIFT) or no two DAC pads")
    fields = m.group(1).split()[1:]
    assert fields[0] == b"1", "playBoth() refused or the ADC took no half"
    rounds, bad, lo1, hi1, lo2, hi2 = (int(x) for x in fields[1:])
    record_property("both", json.dumps(dict(rounds=rounds, off=bad, dac1=[lo1, hi1], dac2=[lo2, hi2])))
    wrong = []
    for name, lo, hi in (("DAC1", lo1, hi1), ("DAC2", lo2, hi2)):
        if abs(lo - 500) > 0.04 * 4095 or abs(hi - 3595) > 0.04 * 4095:
            wrong.append(f"{name} spans {lo}..{hi}, want 500..3595")
    if bad > 3:
        wrong.append(f"{bad} of {rounds} rounds sum away from 4095: the two did not change together")
    assert not wrong, " | ".join(wrong)


def test_adc_injected_dual(dut, record_property):
    """CH32RVAdcInjected::simultaneous(): ADC1's injected group on DAC1's pad and ADC2's on DAC2's, started together
    (injected simultaneous mode), with the DACs holding two different values both ways round: each side reads its own
    DAC (within 4 % of full scale, steady within 1 %) - swapped or stale values would show the other one - and 8
    convert()s are 8 rounds. alternate() (the alternate trigger mode) the same, its 8 convert()s 16 rounds: each start
    converts one ADC's group in turn. The series without two DAC pads or the dual ADC skip."""
    case = settings(__file__)
    nonce = secrets.token_hex(4)
    m = bench_ready.ready(dut, rb" (\S+)", nonce=nonce)
    assert m.group(1).decode() == case["build_id"], "the DUT runs another build"
    seen, wrong = {}, []
    for how, arg, rounds_want in (("simultaneous", "", 8), ("alternate", " a", 16)):
        for v1, v2 in ((800, 3300), (3300, 800)):
            name = f"{how} {v1}/{v2}"
            m = ask(dut, f"injdual {v1} {v2}{arg}", rb"(INJDUAL [^\r\n]*|UNKNOWN injdual)")
            if m.group(1).startswith(b"UNKNOWN"):
                pytest.skip("n/a: no dual ADC (CH32RV_ADC_DUALMOD_SHIFT) or no two DAC pads")
            fields = m.group(1).split()[1:]
            assert fields[0] == b"1", f"{name}: begin() / {how}() / convert() refused"
            m1, lo1, hi1, m2, lo2, hi2, rounds = (int(x) for x in fields[1:])
            seen[name] = dict(adc1=[m1, lo1, hi1], adc2=[m2, lo2, hi2], rounds=rounds)
            for side, want, mean, lo, hi in (("ADC1", v1, m1, lo1, hi1), ("ADC2", v2, m2, lo2, hi2)):
                if abs(mean - want) > 0.04 * 4095:
                    wrong.append(f"{name}: {side} read {mean}, its DAC holds {want}")
                if hi - lo > 0.01 * 4095:
                    wrong.append(f"{name}: {side} {lo}..{hi} does not hold steady")
            if rounds != rounds_want:
                wrong.append(f"{name}: {rounds} rounds over 8 convert()s, not {rounds_want}")
    record_property("injected_dual", json.dumps(seen))
    assert not wrong, " | ".join(wrong)
