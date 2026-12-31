"""selfapi (case selfapi): the core's utility APIs with no wiring (tests/sketch_support/selfapi/selfapi.ino), beside
selfcheck, selfbus and selfsys - so they run on a WCH-LinkE's targets too.

selfapi.crc: ch32rv_crc32() / CH32RV.crc32() give CRC-32/MPEG-2 - the check value 0x0376E6E7 for "123456789",
0x199AC3CA for the bytes 1..128 (EVT CRC_Calculation's 32 words, 0x01020304 ... 0x7D7E7F80, as bytes), the same over
the 128 bytes in pieces of 1, 2, 3, 5, 7, ... (a running CRC through the block's seed word and the table), and what
this file computes for bytes 2..127 (an unaligned start, a tail of 2) - on the CRC block where the series has one
(the sketch says which), in software elsewhere.

selfapi.rng: 64 ch32rv_random() words and 8 ch32rv_fill_random() runs of 7 bytes: no word repeats, none is 0 or
0xFFFFFFFF, the 2048 bits are 1 within 50 % +- 5 % (4.5 sigma) and every bit position is 1 in 12-52 of the 64 words.
Statistical sanity only - a stuck or constant source fails; randomness itself is not measured. The sketch says
whether the hardware generator answered (V30x, V4x7, H41x) or the software mix (not cryptographic).

selfapi.rng-words / rng-boots (V30x, V4x7, H41x; n/a elsewhere): no two of 2048 words of ch32rv_rng_read() are alike,
nor the first words of 32 restarts (chance: 0.0005 and 0.0000001). The generator with one of its two enable bits gives
some 2000 different raw words, and right after it is turned on the same ones every time.

selfapi.millivolts: on up to four ADC1 pads (not kept off, not held) driven 1 and then 0 as an output,
analogReadMilliVolts()'s path (the reading against the Vrefint measured just before it) gives at least 80 % and at
most 110 % + 50 mV of the supply at 1 and at most 10 % of it at 0 - the supply being CH32RV.getVddMillivolts(),
or 3300 mV where the family has no reference in the data (M030). A wide band: the mV's accuracy is the manual
test's (an outside voltage source), not this one's. H41x's VIO18 pads (1.2 V on the board) are left out.

selfapi.adc-four (CH32X305 / X315; n/a elsewhere): the four ADCs, a pad each, driven by this chip - four
CH32RVAdcStreams at once, follow() at delays of 0 and 4 ADC clocks (free-running) and on a timer, CH32RVAdcInjected's
follow() and alternate(front), and setScanOutput()'s count on PA10..PA12.

selfapi.priorities: two timers' update interrupts, the slow one's handler 300 us long, the fast one every 100 us:
with the slow one a preemption level less urgent (CH32RV_IRQ_PRIORITY(1)), at least 80 % of its handlers are
interrupted by the fast one (nesting); at the same level, and with the slow one more urgent, none is. At least 15
slow handlers ran in each 50 ms (one every 2 ms). n/a where the sketch found fewer than two free timers.

selfapi.cores-hsem / cores-ipc / cores-v3f-serial (CH32H41x; n/a elsewhere): with CPU Core = V5F one image holds
both cores' code and the V3F runs the sketch's functions (CH32RV.startV3F()). HSEM: what one core holds the other
can neither take nor release, released it can, the holder cannot take it twice, hsemTake(20 ms) gives up after 20-40
ms, and 20000 additions by each core under one channel lose none. IPC: 1000 round trips V5F -> V3F -> V5F all come
back, each handler in its own core's IPC interrupt (mcause 0x80000011 on core 0, 0x80000010 on core 1), at most 50 us
a round trip, and one message taken by polling. A USART begun on the V3F: its interrupt allocated to the V3F
(PFIC_IALLOCR), 64 bytes out at 115200 within selfcheck's band, 16 bytes in at 9600 from its own RX pad. With CPU
Core = V3F: the HSEM on one core, the IPC refusing (no other core).

A board whose record loses gpio-drive (CH32M030's motor board) skips millivolts and cores-v3f-serial."""
import itertools
import json
import pathlib
import secrets

import pytest
import sys
sys.path.insert(0, str(pathlib.Path(__file__).parent))   # bench_ready.py is staged beside the test (run_hardware.py)
import bench_ready  # noqa: E402

POLY = 0x04C11DB7


def mpeg2(data, crc=0xFFFFFFFF):
    for b in data:
        crc ^= b << 24
        for _ in range(8):
            crc = ((crc << 1) ^ POLY) & 0xFFFFFFFF if crc & 0x80000000 else (crc << 1) & 0xFFFFFFFF
    return crc


def settings(test_file):
    return json.loads(pathlib.Path(test_file).with_name("case.json").read_text())


def pad(pin):
    return f"P{chr(ord('A') + (pin >> 5) - 2)}{pin & 31}"


def ask(dut, line, reply, timeout=10):
    dut.write(line)
    return dut.expect(reply + rb"\r?\n", timeout=timeout)


@pytest.fixture
def ready(dut):
    case = settings(__file__)
    nonce = secrets.token_hex(4)
    m = bench_ready.ready(dut, rb" (\S+)", nonce=nonce)
    assert m.group(1).decode() == case["build_id"], "the DUT runs another build"
    return case["target"]


def test_crc(dut, ready, record_property):
    block, check, evt, pieces, unaligned = ask(
        dut, "crc", rb"CRC (\d) ([0-9a-f]{8}) ([0-9a-f]{8}) ([0-9a-f]{8}) ([0-9a-f]{8})").groups()
    got = dict(block=int(block), check=check.decode(), evt=evt.decode(), pieces=pieces.decode(),
               unaligned=unaligned.decode())
    record_property("crc", json.dumps(got))
    want = dict(check="0376e6e7", evt="199ac3ca", pieces="199ac3ca", unaligned=f"{mpeg2(bytes(range(2, 128))):08x}")
    assert mpeg2(b"123456789") == 0x0376E6E7 and mpeg2(bytes(range(1, 129))) == 0x199AC3CA
    wrong = [f"{k} {got[k]}, {v} expected" for k, v in want.items() if got[k] != v]
    assert not wrong, ("on the CRC block: " if got["block"] else "in software: ") + " | ".join(wrong)


def test_opamp(dut, ready, record_property):
    """CH32RVOpamp: OPA1 open loop, its + and - pads driven as GPIOs, on the first pads of each role that are not
    among the board's pads to keep off. The output (analogRead) is over 3/4 of full scale with + high and - low,
    under 1/4 the other way. Where beginPga() is there (the op-amp has a PGA), its lowest gain (4 or 8) the same way."""
    for d in ready.get("record", {}).get("defects", []):
        if "gpio-drive" in d.get("lose", []):
            pytest.skip(f"the board's pads are not driven: defect {d.get('id')}")
    m = ask(dut, "opapads", rb"OPAPADS((?: \d:\d+)*| NONE)")
    if m.group(1) == b" NONE":
        pytest.skip("the variant names no op-amp pads")
    keep = set(ready.get("gpio_keep_off") or [])
    roles = {0: [], 1: [], 2: []}
    for item in m.group(1).split():
        role, pin = (int(v) for v in item.split(b":"))
        if pad(pin) not in keep:
            roles[role].append(pin)
    if not all(roles.values()):
        pytest.skip(f"every op-amp pad of a role is among the board's pads to keep off: {sorted(keep)}")
    plus, minus, out = roles[0][0], roles[1][0], roles[2][0]
    full = 1023                         # analogRead()'s default 10 bits
    found = dict(plus=pad(plus), minus=pad(minus), out=pad(out))
    m = ask(dut, f"opa {plus} {minus} {out}", rb"OPA (\d) (\d+) (\d+)")
    ok, hi, lo = (int(v) for v in m.groups())
    found.update(hi=hi, lo=lo)
    if not ok:
        record_property("opa", json.dumps(found))
        pytest.skip("CH32RVOpamp.begin() false: this family's selection registers are not set yet")
    for gain in (4, 8):                 # the lowest gain each family has
        pga = [int(v) for v in ask(dut, f"opa {plus} g{gain} {out}", rb"OPA (\d) (\d+) (\d+)").groups()]
        if pga[0]:
            found.update(pga_gain=gain, pga_hi=pga[1], pga_lo=pga[2])
            break
    record_property("opa", json.dumps(found))
    assert hi > full * 3 // 4 and lo < full // 4, f"output {hi} with + high, {lo} with - high (full scale {full})"
    if pga[0]:
        assert pga[1] > full * 3 // 4 and pga[2] < full // 4, f"PGA x{gain}: {pga[1]} with + high, {pga[2]} with + low"


def test_comparator(dut, ready, record_property):
    """CH32RVComparator: CMP1 on its first + and - pads off the board's keep-off list, driven as GPIOs. read() is 1
    with + high and - low, 0 the other way; with an output pad (the first off the list, where there is one) read()
    is that pad's level and attachInterrupt(CHANGE) on it sees the two edges. Where there is an inner reference
    (H41x), + against it (half the supply) the same way."""
    for d in ready.get("record", {}).get("defects", []):
        if "gpio-drive" in d.get("lose", []):
            pytest.skip(f"the board's pads are not driven: defect {d.get('id')}")
    m = ask(dut, "cmppads", rb"CMPPADS((?: \d:\d+)*| NONE)")
    if m.group(1) == b" NONE":
        pytest.skip("the variant names no comparator pads")
    keep = set(ready.get("gpio_keep_off") or [])
    roles = {0: [], 1: [], 2: []}
    for item in m.group(1).split():
        role, pin = (int(v) for v in item.split(b":"))
        if pad(pin) not in keep:
            roles[role].append(pin)
    if not roles[0] or not roles[1]:
        pytest.skip(f"every comparator + or - pad is among the board's pads to keep off: {sorted(keep)}")
    plus, minus = roles[0][0], roles[1][0]
    out = next((p for p in roles[2] if p not in (plus, minus)), -1)
    m = ask(dut, f"cmp {plus} {minus} {out}", rb"CMP (\d) (-?\d+) (-?\d+) (\d+)")
    ok, hi, lo, edges = (int(v) for v in m.groups())
    record_property("cmp", json.dumps(dict(plus=pad(plus), minus=pad(minus), out=pad(out) if out >= 0 else None,
                                           hi=hi, lo=lo, edges=edges)))
    assert ok, "CH32RVComparator.begin() failed"
    if hi < 0:
        pytest.skip("no output pad off the keep-off list and no status bit: read() cannot see the result")
    assert (hi, lo) == (1, 0), f"read() {hi} with + high, {lo} with + low"
    if out >= 0:
        assert edges >= 2, f"{edges} edges on the output pad"
    # - from the inner reference (REFERENCE = -3, half the supply), where the chip has one.
    m = ask(dut, f"cmp {plus} -3 -1", rb"CMP (\d) (-?\d+) (-?\d+) (\d+)")
    ok, hi, lo, _ = (int(v) for v in m.groups())
    if ok and hi >= 0:
        assert (hi, lo) == (1, 0), f"against the reference: read() {hi} with + high, {lo} with + low"
    # setOutputTarget(): the output into each timer capture channel the chip wires CMP1 to (+ high every 400 us,
    # rising edges captured at 1 us a count), then a timer's break input where there is one (MOE falls, BIF).
    targets = ask(dut, "cmptargets", rb"CMPTARGETS((?: \d+\.\d+)*)").group(1).decode().split()
    seen, wrong = {}, []
    b = None
    for t in targets:
        m = ask(dut, f"cmptim {plus} {minus} {t}", rb"CMPTIM (NONE|(\d) (\d+) (\d) (\d)((?: \d+)*))")
        b = dut.expect(rb"CMPBRK (NONE|(\d) (\d+) (\d) (\d) (\d))\r?\n", timeout=10)
        ok, timer, ch, got = (int(m.group(k)) for k in range(2, 6))
        gaps = [int(v) for v in m.group(6).split()]
        seen[f"TIM{timer}_CH{ch}"] = dict(captures=got, gaps=gaps)
        if not ok:
            wrong.append(f"setOutputTarget({timer}, {ch}) refused")
        elif got < 5 or not all(350 <= g <= 450 for g in gaps):
            wrong.append(f"TIM{timer} CH{ch}: {got} of 6 rising edges captured, {gaps} us apart (400 expected)")
    record_property("cmp_targets", json.dumps(seen))
    # setWakeupEdge(): the comparators' EXTI line called back on the edges asked for (five cycles of + high / - low:
    # 5 rising, 5 falling, 10 changes), where a comparator wakes the chip.
    m = ask(dut, f"cmpwake {plus} {minus}", rb"CMPWAKE((?: \d:\d+){3}| NONE)")
    if m.group(1) != b" NONE":
        got = [tuple(int(v) for v in t.split(b":")) for t in m.group(1).split()]
        record_property("cmp_wake", json.dumps(dict(zip(("rising", "falling", "change"), got))))
        for name, (ok, n), want in zip(("RISING", "FALLING", "CHANGE"), got, (5, 5, 10)):
            if not ok:
                wrong.append(f"setWakeupEdge({name}) refused")
            elif n != want:
                wrong.append(f"setWakeupEdge({name}): {n} callbacks on the EXTI line ({want} expected)")
    assert not wrong, " | ".join(wrong)
    if b is not None and b.group(1) != b"NONE":
        ok, timer, before, after, bif = (int(b.group(k)) for k in range(2, 7))
        record_property("cmp_break", json.dumps(dict(timer=timer, moe_before=before, moe_after=after, bif=bif)))
        assert ok and (before, after, bif) == (1, 0, 1), \
            f"TIM{timer} break: MOE {before} -> {after}, BIF {bif} (1 -> 0, 1 expected)"


@pytest.mark.parametrize("bitrate", [125000, 500000, 1000000])
def test_can_loopback(dut, ready, bitrate, record_property):
    """Arduino_CAN in silent loopback (no transceiver, no bus): 20 frames, standard and extended identifiers in turn
    and 0 .. 8 data bytes, each read back whole, and no error counted."""
    m = ask(dut, f"canlb {bitrate}", rb"CANLB (NONE|(\d) (\d+) (\d+) (\d+))", timeout=15)
    if m.group(1) == b"NONE":
        pytest.skip("no CAN on this series")
    begun, right, tec, rec = (int(m.group(k)) for k in range(2, 6))
    record_property("can", json.dumps(dict(right=right, tec=tec, rec=rec)))
    assert begun, f"CAN.begin({bitrate}) failed"
    assert (right, tec, rec) == (20, 0, 0), f"{right} of 20 frames back, tx errors {tec}, rx errors {rec}"


def test_rng(dut, ready, record_property):
    words, fills, hw = [], [], None
    for _ in range(8):
        m = ask(dut, "rng", rb"RNG (\d)((?: [0-9a-f]{8}){8}) ([0-9a-f]{14})")
        hw = int(m.group(1))
        words += [int(w, 16) for w in m.group(2).split()]
        fills.append(m.group(3).decode())
    ones = sum(bin(w).count("1") for w in words)
    per_bit = [sum((w >> b) & 1 for w in words) for b in range(32)]
    record_property("rng", json.dumps(dict(hardware=bool(hw), ones=ones, bits=len(words) * 32, per_bit=per_bit,
                                           first=f"{words[0]:08x}", fills=fills[:2])))
    wrong = []
    if len(set(words)) != len(words):
        wrong.append(f"{len(words) - len(set(words))} repeated words")
    if any(w in (0, 0xFFFFFFFF) for w in words):
        wrong.append("a word of all 0 or all 1")
    if abs(ones / (len(words) * 32) - 0.5) > 0.05:
        wrong.append(f"{ones} of {len(words) * 32} bits are 1")
    bad = [b for b, n in enumerate(per_bit) if not 12 <= n <= 52]
    if bad:
        wrong.append(f"bit positions {bad} are 1 in {[per_bit[b] for b in bad]} of 64 words")
    if len(set(fills)) != len(fills):
        wrong.append("ch32rv_fill_random() repeated itself")
    assert not wrong, ("hardware generator: " if hw else "software mix: ") + " | ".join(wrong)


def test_rng_words(dut, ready):
    m = ask(dut, "rngmany", rb"RNGMANY (\w+)", timeout=15)
    if m.group(1) == b"NONE":
        pytest.skip("no random number generator on this series")
    assert m.group(1) == b"0", f"of 2048 words, equal to another: {m.group(1).decode()}"


def test_rng_boots(dut, ready):
    m = ask(dut, "rngboots", rb"RNG(?:MANY|BOOTS) (\w+)", timeout=20)
    if m.group(1) == b"NONE":
        pytest.skip("no random number generator on this series")
    dut.expect(rb"STARTUP \w+", timeout=10)
    assert m.group(1) == b"0", f"of the first words of 32 restarts, equal to another: {m.group(1).decode()}"


# CH32H41x's high-speed pads run on VIO18 (1.2 V on the evaluation board): driven 1 they read that, not the supply.
VIO18_PADS = {f"P{p}{b}" for p, bits in (("A", range(13, 16)), ("B", (0, 1, 10, 11, 12, 13, 14)),
                                        ("C", (0, 1, 2, 3, 6, 7, 8, 9, 10, 11, 12)),
                                        ("D", (0, 1, 2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 13, 14, 15)),
                                        ("E", (0, 1, 7, 8, 9, 10, 11, 12, 13, 14, 15)),
                                        ("F", (0, 1, 2, 3, 4, 5, 11, 12, 13, 14))) for b in bits}


def adc_free_pads(dut, ready):
    """The pads with an ADC channel that this chip may drive: [(pin, channel, high mV, low mV, supply mV)] as `mv`
    reads each at 1 and 0, one at a time, and the ones something on the board holds."""
    for d in ready.get("record", {}).get("defects", []):
        if "gpio-drive" in d.get("lose", []):
            pytest.skip(f"the board's pads are not driven: defect {d.get('id')}")
    off = ready.get("gpio_keep_off")
    if off is None:
        pytest.skip("ch32-device-data is not fetched: no list of the pads to keep off")
    h41x = ready.get("chip", "").startswith("CH32H41")
    left = []

    def pads():
        for pin in [int(p) for p in ask(dut, "adcpins", rb"ADCPINS([ \d]*)").group(1).split()]:
            if pad(pin) in set(off) or (h41x and pad(pin) in VIO18_PADS):
                continue
            m = ask(dut, f"mv {pin}", rb"MV -?\d+ (?:(HELD|NONE)|(\d+) (\d+) (\d+) (\d+))")
            if m.group(1):
                left.append(f"{pad(pin)} {m.group(1).decode().lower()}")
                continue
            yield (pin, *(int(x) for x in m.groups()[1:]))
    return pads(), left


def adc_lost(ready):
    """The channels the board's record loses (X035's errata lot), as "adc:<channel>"."""
    return {f for d in ready.get("record", {}).get("defects", []) for f in d.get("lose", [])}


def test_millivolts(dut, ready, record_property):
    pads, left = adc_free_pads(dut, ready)
    lost = adc_lost(ready)
    results, wrong = {}, []
    for pin, channel, high, low, vdd in pads:
        supply = vdd or 3300
        results[pad(pin)] = dict(ch=channel, high_mv=high, low_mv=low, vdd_mv=vdd)
        if f"adc:{channel}" not in lost and (not 0.8 * supply <= high <= 1.1 * supply + 50 or low > 0.1 * supply):
            wrong.append(f"{pad(pin)}: {high} mV at 1, {low} mV at 0, the supply {supply} mV")
        if len(results) == 4:
            break
    record_property("millivolts", json.dumps(results))
    record_property("left", json.dumps(left))
    if not results:
        pytest.skip("no ADC pad is free" + (": " + ", ".join(left) if left else ""))
    assert not wrong, " | ".join(wrong)


def test_adc_fastest(dut, ready, record_property):
    """CH32RVAdcStream on two pads at the fastest step (a rate no ADC reaches), the chip itself driving one 1 and the
    other 0. The converter goes from one level to the other at every conversion, so what the shortest sample time
    leaves behind shows: every value within 12 % of full scale of its level (L103 in its low-power mode was over 15 %
    off). No line from outside: at 30 ns a wire's far end
    has not settled."""
    if ready.get("chip", "").startswith(("CH32V003", "CH32V002", "CH32V004")):
        pytest.skip("16 KB: CH32RVAdcStream does not fit beside the rest of the sketch")
    pads, left = adc_free_pads(dut, ready)
    lost = adc_lost(ready)
    free = [pin for pin, channel, *_ in pads if f"adc:{channel}" not in lost]
    if len(free) < 2:
        pytest.skip("fewer than two ADC pads are free" + (": " + ", ".join(left) if left else ""))
    for found in itertools.combinations(free, 2):
        m = ask(dut, f"fast {found[0]} {found[1]}", rb"FAST (\d) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)")
        if m.group(1) == b"1":          # 0: a pad not on the ADC that streams (X305 / X315's second)
            break
    else:
        pytest.fail(f"CH32RVAdcStream takes no two of {', '.join(pad(p) for p in free)}")
    _, rate, step, rounds, high, low, full = (int(x) for x in m.groups())
    record_property("adc_fastest", json.dumps(dict(pads=[pad(p) for p in found], rate=rate, step=step, rounds=rounds,
                                                   high_min=high, low_max=low, full=full)))
    assert rounds, "the stream filled no buffer"
    assert high >= 0.88 * full and low <= 0.12 * full, \
        f"{pad(found[0])} at 1 read down to {high}, {pad(found[1])} at 0 up to {low}, of {full}, at {rate} rounds/s"


def four_pads(dut, ready):
    """CH32X305 / X315: a free pad of each of the four ADCs, by `adcpins`' order."""
    if not ready.get("chip", "").startswith(("CH32X305", "CH32X315")):
        pytest.skip("n/a: X305 and X315 only (four ADCs with pads of their own)")
    pads, left = adc_free_pads(dut, ready)
    found = {}
    for pin, *_ in pads:
        found.setdefault(X315_ADC.get(pad(pin), 1), pin)
        if len(found) == 4:
            return [found[k] for k in (1, 2, 3, 4)]
    pytest.skip(f"ADC{sorted({1, 2, 3, 4} - set(found))} have no free pad" + (": " + ", ".join(left) if left else ""))


# CH32X315RM table 12-2: ADC2, ADC3 and ADC4's pads; the rest are ADC1's
X315_ADC = {**dict.fromkeys("PB6 PB7 PC8 PC9 PC10 PC11 PC12 PC13 PC14 PC15 PB8 PB9".split(), 2),
            **dict.fromkeys("PB10 PB11 PD8 PD9 PD10 PD11 PD12 PD13 PA8 PA9 PD4 PD5".split(), 3),
            **dict.fromkeys("PD14 PD15 PC0 PC1 PC2 PC3 PC4 PC5 PC6 PC7 PA0 PA1".split(), 4)}


def test_adc_four_streams(dut, ready, record_property):
    """A CH32RVAdcStream on each of the four ADCs at once - 200, 500 and 1000 kS/s and one on a timer at 20 kHz -
    with their pads driven 0, 1, 0, 1 by this chip: each buffer holds its own pad's level, none is overrun."""
    pads = four_pads(dut, ready)
    m = ask(dut, "four free " + " ".join(map(str, pads)), rb"FOUR (\d+)" + rb" (\d+)" * 8)
    ok, *rest = (int(x) for x in m.groups())
    record_property("four_streams", json.dumps(dict(pads=[pad(p) for p in pads], bad=rest[:4], overruns=rest[4:])))
    assert ok, "a stream did not begin or filled no buffer"
    assert rest == [0] * 8, f"samples of the wrong level {rest[:4]}, overruns {rest[4:]}"


@pytest.mark.parametrize("clocks", (0, 4))
def test_adc_four_follow(dut, ready, record_property, clocks):
    """follow(): the pads toggled together while the four ADCs convert free-running at 16 ADC clocks a sample. With
    no delay an edge falls into the same sample of all four; 4 clocks later each, a follower has seen the edge that
    much earlier in its own samples: 0.25, 0.5 and 0.75 of a sample less."""
    pads = four_pads(dut, ready)
    m = ask(dut, f"four follow {' '.join(map(str, pads))} {clocks} 0", rb"FOUR (\d+) (\d+)" + rb" (-?\d+)" * 7, timeout=20)
    ok, rate, *rest = (int(x) for x in m.groups())
    counts, shift, wrong = rest[0:6:2], rest[1:6:2], rest[6]
    record_property("four_follow", json.dumps(dict(clocks=clocks, rate=rate, edges=counts, shift=shift, wrong=wrong)))
    assert ok, "a stream did not begin, follow or start"
    assert wrong == 0 and min(counts) >= 500, f"edges compared {counts}, runs out of step {wrong}"
    for k, got in enumerate(shift, 1):
        assert abs(got + 1000 * k * clocks / 16) <= 60, f"follower {k}: {got / 1000} samples from the front's edge"


def test_adc_four_follow_timer(dut, ready, record_property):
    """follow() of a stream on a timer: every tick gives each ADC a round, none is missed."""
    pads = four_pads(dut, ready)
    m = ask(dut, f"four follow {' '.join(map(str, pads))} 0 1", rb"FOUR (\d+)" + rb" (\d+)" * 5)
    ok, rate, *rounds = (int(x) for x in m.groups())
    record_property("four_follow_timer", json.dumps(dict(rate=rate, rounds=rounds)))
    assert ok and rate == 100000
    assert 890 <= rounds[0] <= 1050, f"{rounds[0]} rounds in delay(10), 9 to 10 ms, at 100 kHz"
    # read one after another, 10 us a tick
    assert all(0 <= b - a <= 1 for a, b in zip(rounds, rounds[1:])), f"rounds {rounds}"


def test_adc_four_injected(dut, ready, record_property):
    """CH32RVAdcInjected on the four ADCs: with follow() one convert() gives each a round, its own pad's level in it,
    and the followers refuse a start of their own; with alternate(front) it gives each a round again, and a timer at
    8 kHz goes round 1, 2, 3, 4 - 2 kHz each."""
    pads = four_pads(dut, ready)
    m = ask(dut, "four inj " + " ".join(map(str, pads)),
            rb"FOUR (\d+)" + rb" (\d+)" * 14 + rb" ([-1-4]+) (\d+)")
    ok, *n = (int(x) for x in m.groups()[:15])
    order, ok2 = m.group(16).decode(), int(m.group(17))
    record_property("four_injected", json.dumps(dict(follow=n[:4], wrong=n[4], turns=n[5:9], rate=n[9], timer=n[10:14],
                                                     order=order)))
    assert ok and n[:4] == [1] * 4 and n[4] == 0, f"follow(): rounds {n[:4]}, values of the wrong level {n[4]}"
    assert ok2 and n[5:9] == [1] * 4, f"alternate(): one convert() gave rounds {n[5:9]}"
    assert n[9] == 8000 and order == "1234" * 3, f"turns {order} at {n[9]} Hz"
    assert all(98 <= x <= 102 for x in n[10:14]), f"rounds in 50 ms {n[10:14]}, 100 each wanted"


def test_adc_scan_output(dut, ready, record_property):
    """setScanOutput(3): PA10..PA12 count the rounds - 1 when the first has ended, 0 again after the eighth - and a
    new start begins from 0; refused without beginTimer() or beginExternal()."""
    pads = four_pads(dut, ready)
    held = {"PA10", "PA11", "PA12"} & set(ready.get("gpio_keep_off") or ())
    if held:
        pytest.skip(f"{', '.join(sorted(held))} kept off")
    m = ask(dut, f"four scan {pads[0]}", rb"FOUR (\d+) (\S+)")
    record_property("scan_output", m.group(2).decode())
    assert m.group(1) == b"1"
    assert m.group(2).decode() == "12345670123456701234" + "123"


def test_logic_two(dut, ready, record_property):
    """CH32V006 / V007 / M007: CH32RVLogicCapture and CH32RVLogicOutput take TIM3 first, so both run at once and one
    runs beside a PWM on TIM2; TIM2 where TIM3 has no prescaler for the rate."""
    if not ready.get("chip", "").startswith(("CH32V006", "CH32V007", "CH32M007")):
        pytest.skip("n/a: V006, V007 and M007 only (the streamlined timer)")
    pads, left = adc_free_pads(dut, ready)
    pin = next((p for p, *_ in pads), None)
    if pin is None:
        pytest.skip("no pad is free" + (": " + ", ".join(left) if left else ""))
    m = ask(dut, f"logic {pin}", rb"LOGIC (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)")
    output, capture, edges, beside_pwm, second, slow, last = (int(x) for x in m.groups())
    record_property("logic_two", json.dumps(dict(pad=pad(pin), output=output, capture=capture, edges=edges,
                                                 beside_pwm=beside_pwm, slow=slow, last=last)))
    assert (output, capture) == (3, 2), "output and capture running together: not on TIM3 and TIM2"
    assert 5 <= edges <= 7, f"the capture saw {edges} edges in 64 samples of 10 us, one every 100 us played"
    assert beside_pwm == 3 and not second, "with TIM2 taken: one on TIM3, no second"
    assert slow == 2 and last == 3, "500 Hz is TIM2's, and TIM3 is free again after end()"


def test_priorities(dut, ready, record_property):
    m = ask(dut, "prio", rb"PRIO (?:(NONE)|(\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+))", timeout=15)
    if m.group(1):
        pytest.skip("n/a: fewer than two free timers")
    levels, *counts = (int(x) for x in m.groups()[1:])
    names = ("slow less urgent", "same level", "slow more urgent")
    seen = {n: dict(runs=counts[2 * i], nested=counts[2 * i + 1]) for i, n in enumerate(names)}
    record_property("priorities", json.dumps(dict(levels=levels, **seen)))
    wrong = [f"{n}: {s['runs']} slow handlers in 50 ms" for n, s in seen.items() if s["runs"] < 15]
    first = seen[names[0]]
    if first["nested"] < 0.8 * first["runs"]:
        wrong.append(f"{names[0]}: {first['nested']} of {first['runs']} slow handlers interrupted (nesting)")
    wrong += [f"{n}: {seen[n]['nested']} slow handlers interrupted" for n in names[1:] if seen[n]["nested"]]
    assert not wrong, f"{levels} preemption levels: " + " | ".join(wrong)



# CH32H41x's two cores (selfapi.cores-*): the HSEM, the IPC and a USART used from the V3F, all from one image with
# CPU Core = V5F - the V3F runs functions of the same sketch (CH32RV.startV3F()), so one write puts both cores' code
# on the chip. With CPU Core = V3F the V5F stays asleep: hsem runs on one core and ipc must refuse.
def cores(dut):
    m = ask(dut, "cores", rb"CORES (V5F (\d+)|V3F|NONE)")
    mode = m.group(1).decode().split()[0]
    if mode == "NONE":
        pytest.skip("n/a: one core (CH32H41x only)")
    return mode, int(m.group(2) or 0)


def test_cores_hsem(dut, ready, record_property):
    mode, _ = cores(dut)
    if mode == "V3F":
        m = ask(dut, "hsem", rb"HSEM V3F (\d) (\d) (\d) (\d) (\d) ([0-9a-f]{8})")
        got = [int(x) for x in m.groups()[:5]]
        record_property("hsem", json.dumps(dict(mode=mode, steps=got, raw=m.group(6).decode())))
        # take, take again (this core holds it), release, release again (not held), take(20 ms) of a free one
        assert got == [1, 0, 1, 0, 1], f"one core: take/again/release/again/take gave {got}, want [1, 0, 1, 0, 1]"
        return
    m = ask(dut, "hsem", rb"HSEM V5F (?:(BUSY)|" + rb" ".join([rb"(\d+)"] * 13) + rb" ([0-9a-f]{8}))", timeout=15)
    assert not m.group(1), "the V3F was busy: startV3F() refused"
    a, b, c, d, e, f, g, h, waited, j, i, count, expected = (int(x) for x in m.groups()[1:14])
    record_property("hsem", json.dumps(dict(mode=mode, steps=[a, b, c, d, e, f, g, h, j, i], waited_ms=waited,
                                            count=count, expected=expected, raw=m.group(15).decode())))
    want = dict(v5f_take=(a, 1), v5f_again=(b, 0), v3f_take_while_held=(c, 0), v3f_release_not_its=(d, 0),
                v5f_release=(e, 1), v3f_take_after=(f, 1), v5f_try_while_v3f=(g, 0), v5f_take_20ms=(h, 0),
                v3f_release=(j, 1), v5f_take_after=(i, 1))
    wrong = [f"{k} {v[0]}, want {v[1]}" for k, v in want.items() if v[0] != v[1]]
    # take(20 ms) must have waited its time: at least 20 ms (millis() granularity 1 ms), and not run on - 40 ms is
    # twice the limit, far above the 70-280 ns a try costs (docs/dev/h417-multicore.ja.md).
    if not 20 <= waited <= 40:
        wrong.append(f"take(20 ms) of a held channel returned after {waited} ms")
    # Both cores add 1 to a plain shared word under one channel, 20000 times each: exclusion holds only if none is
    # lost (without it 25 % were, docs/dev/h417-multicore.ja.md).
    if count != expected:
        wrong.append(f"the count under the semaphore is {count}, {expected} expected")
    assert not wrong, " | ".join(wrong)


def test_cores_heap(dut, ready, record_property):
    mode, _ = cores(dut)
    if mode != "V5F":
        pytest.skip("one core runs the sketch here: the heap has no second user")
    m = ask(dut, "heap", rb"HEAP (?:(BUSY)|(\d+) (\d+) (\d+) (\d+))", timeout=10)
    assert not m.group(1), "the V3F was busy: startV3F() refused"
    v5f, v5f_bad, v3f, v3f_bad = (int(x) for x in m.groups()[1:5])
    record_property("heap", json.dumps(dict(v5f_rounds=v5f, v5f_bad=v5f_bad, v3f_rounds=v3f, v3f_bad=v3f_bad)))
    # Both cores allocate and free for a second under the core's heap lock (ch32rv_heap_lock.c). Without it the V5F
    # found corrupted blocks and the V3F stopped within 165 rounds (2026-11-19); with it none in 600,000 + 116,000.
    assert v5f_bad == 0 and v3f_bad == 0, f"corrupted blocks: V5F {v5f_bad}, V3F {v3f_bad}"
    assert v5f > 10000 and v3f > 10000, f"too few rounds to tell (V5F {v5f}, V3F {v3f}): one core stalled"


def test_cores_ipc(dut, ready, record_property):
    mode, _ = cores(dut)
    n = 1000
    if mode == "V3F":
        m = ask(dut, f"ipc {n}", rb"IPC V3F (\d) (\d) (\d)")
        got = [int(x) for x in m.groups()]
        record_property("ipc", json.dumps(dict(mode=mode, results=got)))
        assert got == [0, 0, 0], f"CPU Core = V3F (no other core): send/onReceive/receive gave {got}, want 0 0 0"
        return
    dut.write(f"ipc {n}")
    regs = []
    m = None
    while m is None:
        line = dut.expect(rb"(IPCREGS(?: [0-9a-f]{8}){5}|IPC V5F (?:(BUSY)|(\d+) (\d+) (\d+) ([0-9a-f]{8}) (\d+) "
                          rb"([0-9a-f]{8}) (\d+) (\d+) ([0-9a-f]{8}) (\d)))\r?\n", timeout=20)
        if line.group(1).startswith(b"IPCREGS"):
            regs.append(dict(zip(("ctlr", "ena", "sts", "isr", "ism"), line.group(1).decode().split()[1:])))
        else:
            m = line
    # CTLR, ENA, STS, ISR and ISM after the one-way message and after the first round trip's send: recorded for the
    # bench, not judged (the judging is on what the handlers saw).
    record_property("ipc_registers", json.dumps(regs))
    assert not m.group(2), "the V3F was busy: startV3F() refused"
    asked, ok, us = (int(x) for x in m.groups()[2:5])
    v3f_cause, v3f_core = int(m.group(6), 16), int(m.group(7))
    v5f_cause, v5f_core = int(m.group(8), 16), int(m.group(9))
    runs, polled, to_v5f = int(m.group(10)), int(m.group(11), 16), int(m.group(12))
    per = us / ok if ok else None
    record_property("ipc", json.dumps(dict(mode=mode, asked=asked, answered=ok, us=us, us_per_round_trip=per,
                                           v3f_mcause=hex(v3f_cause), v5f_mcause=hex(v5f_cause),
                                           v3f_runs=runs, polled=hex(polled), to_v5f=to_v5f)))
    wrong = []
    if not to_v5f:
        wrong.append("a message from the V3F did not reach the V5F's handler")
    if ok != asked or runs != asked:
        wrong.append(f"{ok} of {asked} round trips answered, the V3F's handler ran {runs} times")
    # The handlers run in each core's own IPC interrupt: mcause is an interrupt (bit 31) with IPC_CH1's number (17)
    # on the V3F (core 0) and IPC_CH0's (16) on the V5F (core 1) - RX_CID routes them, RM 4.4.
    if (v3f_cause, v3f_core) != (0x80000011, 0):
        wrong.append(f"the V3F's handler: mcause {v3f_cause:#x} on core {v3f_core}, want 0x80000011 on core 0")
    if (v5f_cause, v5f_core) != (0x80000010, 1):
        wrong.append(f"the V5F's handler: mcause {v5f_cause:#x} on core {v5f_core}, want 0x80000010 on core 1")
    if polled != 0x5A5A1234:
        wrong.append(f"ipcReceive() polled {polled:#x}, 0x5a5a1234 sent")
    # A round trip is two interrupt entries, a V3F handler at 100 MHz and the V5F's wait loop (2 us steps): a few
    # microseconds. 50 us leaves a factor of ten for the V5F's ISR and its pauses; above it, something waits for a
    # timeout or a poll instead of the interrupt.
    if per is not None and per > 50:
        wrong.append(f"{per:.1f} us a round trip ({us} us for {ok})")
    assert not wrong, " | ".join(wrong)


def test_cores_v3f_serial(dut, ready, record_property):
    mode, count = cores(dut)
    if mode != "V5F":
        pytest.skip("n/a: CPU Core = V3F runs the whole sketch on the V3F (the other cases cover its Serial)")
    for d in ready.get("record", {}).get("defects", []):
        if "gpio-drive" in d.get("lose", []):
            pytest.skip(f"the board's pads are not driven: defect {d.get('id')}")
    off = ready.get("gpio_keep_off")
    if off is None:
        pytest.skip("ch32-device-data is not fetched: no list of the pads to keep off")
    off = set(off)
    results, wrong, left = {}, [], []
    for k in range(count):
        number, pin = (int(x) for x in ask(dut, f"v3fport {k}", rb"V3FPORT (\d+) (-?\d+)").groups())
        if not number:
            left.append(f"port {k} (closed)")
            continue
        if pin >= 0 and pad(pin) in off:
            left.append(f"USART{number} ({pad(pin)}: kept off)")
            continue
        m = ask(dut, f"v3fser {k}", rb"V3FSER (\d+) (?:(CLOSED|BUSY)|(\d+) (\d+) (\d+) (?:(HELD)|(\d+) (\d+) "
                                    rb"([0-9a-f]+)))", timeout=15)
        assert m.group(2) != b"BUSY", "the V3F did not start or return"
        if m.group(2):
            left.append(f"USART{number} (closed)")
            continue
        sent, took, alloc = (int(x) for x in m.groups()[2:5])
        ideal = 64 * 10 * 1e6 / 115200
        entry = dict(sent=sent, us=took, ialloc=alloc)
        # selfcheck's transmit band: 64 bytes at 115200 within 4 % and 200 us of the line's time - the TXE
        # interrupt, on the V3F, keeps the line busy.
        if sent != 64 or not 0.96 * ideal <= took <= 1.04 * ideal + 200:
            wrong.append(f"USART{number}: sent {sent} of 64 in {took} us, {ideal:.0f} at 115200")
        # PFIC_IALLOCR: enabling a shared interrupt gives it to the enabling core - 0 is the V3F (RM 4.7.5.45).
        if alloc != 0:
            wrong.append(f"USART{number}: its interrupt is allocated to core {alloc}, the V3F (0) began it")
        if m.group(6):
            entry["rx"] = "held"
        else:
            received, matching, errors = int(m.group(7)), int(m.group(8)), int(m.group(9), 16)
            entry.update(received=received, matching=matching, errors=errors)
            # selfcheck's receive: all 16 bytes, in order, no error - the RXNE interrupt taken on the V3F.
            if received != 16 or matching != 16 or errors:
                wrong.append(f"USART{number}: received {received}, {matching} in order of 16, errors {errors:#x}")
        results[f"USART{number}"] = entry
    record_property("ports", json.dumps(results))
    if left:
        record_property("left", ", ".join(left))
    assert results, "no port could be used: " + ", ".join(left)
    assert any("received" in r for r in results.values()), "no port's RX pad could be driven: " + json.dumps(results)
    assert not wrong, " | ".join(wrong)


def test_ecdc(dut, ready, record_property):
    """CH32RVEcdc (H41x's encryption module) against the standards' vectors: FIPS-197 C.1 / C.2 / C.3 (AES-128 / 192 /
    256) and GB/T 32907 A.1 (SM4), each encrypted and decrypted back; AES-128 ECB over three blocks (a pair memory to
    memory, the third through the registers, nothing past it); NIST SP 800-38A F.5.1 (AES-128 CTR, 64 bytes)
    on 32-byte boundaries (memory to memory), one byte off and 16 bytes off (block by block: memory to memory would
    write 16 bytes early there; nothing around it touched), 50 bytes (three blocks and a tail, nothing written past
    it) and in place. A series without the module skips."""
    m = ask(dut, "ecdc", rb"ECDC (NONE|(\d+) (\d+)([^\r\n]*))", timeout=15)
    if m.group(1) == b"NONE":
        pytest.skip("no ECDC on this series")
    right, total, wrong = int(m.group(2)), int(m.group(3)), m.group(4).decode().split()
    record_property("ecdc", json.dumps(dict(right=right, total=total, wrong=wrong)))
    assert right == total, f"{right} of {total} vectors right; wrong: {' '.join(wrong)}"


def test_gpha(dut, ready, record_property):
    """CH32RVGpha (H41x's graphics DMA) against the CPU's own reckoning: fill() into RGB565 and ARGB8888, copy() from
    ARGB8888 into RGB565, from RGB565 into ARGB8888 (the manual's expansion: the high bits copied low) and from L8
    through a 256-colour setPalette() into RGB565, and A8 with setLayerColor() into ARGB8888, exactly;
    blend() of ARGB8888 layers by their own alpha and by a global one, each channel 3 below to 1 above the exact mix
    (the hardware rounds down a little); every pixel around each rectangle untouched. The Async forms: copyAsync() /
    blendAsync() give what copy() / blend() gave, a 160 x 120 RGB565 fillAsync() runs while the CPU counts with
    onDone() once, pause() holds it (busy, the last pixel not written, wait() and fill() false) and resume() lets it
    end, abort() stops one with no onDone(). A series without it skips."""
    m = ask(dut, "gpha", rb"GPHA (NONE|(\d+) (\d+)([^\r\n]*))", timeout=15)
    if m.group(1) == b"NONE":
        pytest.skip("no GPHA on this series")
    right, total, wrong = int(m.group(2)), int(m.group(3)), m.group(4).decode().split()
    record_property("gpha", json.dumps(dict(right=right, total=total, wrong=wrong)))
    assert right == total, f"{right} of {total} right; wrong: {' '.join(wrong)}"


def test_vector(dut, ready, record_property):
    """ch32rv_vector.h (QingKe V3V: V407 / V467): a CH32RV_VECTOR function's intrinsics run on a scalar build - vlenb 8
    (VLEN 64), vadd over 1024 words and vrev8 (Zvbb) over 64 exact, the vector add faster than the scalar loop - and
    vector loops for 50 ms under a 20 kHz timer interrupt (a scalar handler) all come out right."""
    m = ask(dut, "rvv", rb"RVV (NONE|(\d+(?: \d+){7}))", timeout=15)
    if m.group(1) == b"NONE":
        pytest.skip("no vector unit on this series")
    vlenb, added, rev, scalar_us, vector_us, loops, irqs, wrong = (int(v) for v in m.group(2).split())
    record_property("vector", json.dumps(dict(vlenb=vlenb, scalar_us=scalar_us, vector_us=vector_us, loops=loops,
                                              interrupts=irqs)))
    assert vlenb == 8, f"vlenb {vlenb}, 8 expected (VLEN 64)"
    assert added and rev, f"wrong results: {'' if added else 'vadd '}{'' if rev else 'vrev8'}"
    assert vector_us < scalar_us, f"the vector add ({vector_us} us) no faster than the scalar loop ({scalar_us} us)"
    assert irqs > 500 and loops > 10, f"{loops} loops, {irqs} interrupts in 50 ms (about 1000 interrupts expected)"
    assert wrong == 0, f"{wrong} words wrong in {loops} vector loops under the interrupt"

def test_option_data(dut, ready, record_property):
    """ch32rv_option_data() / ch32rv_option_data_set(): DATA1 written to 0x5A reads 0x5A (CH32V103: the old value until
    a reset), then goes back to what it was; USER is left as it was."""
    m = ask(dut, "optdata", rb"OPTDATA (NONE|(\d+) (\d) (\d+) (\d) (\d+) (\d+))", timeout=10)
    if m.group(1) == b"NONE":
        pytest.skip("left out of CH32V003's 16 KB selfapi build")
    was, set_, now, back, after, user = (int(m.group(k)) for k in range(2, 8))
    record_property("option_data", json.dumps(dict(was=was, now=now, after=after, user=user)))
    assert set_ and back, "ch32rv_option_data_set() refused"
    if "CH32V103" not in json.dumps(ready):
        assert now == 0x5A, f"DATA1 read {now:#x} after writing 0x5A"
    assert after == was, f"DATA1 {after:#x} after putting back {was:#x}"


def test_pmp(dut, ready, record_property):
    """ch32rv_pmp.h on a 64-byte buffer (each access through ch32rv_fault_probe): protect(READ) - a load reads, a store
    is refused; unprotect() - the store lands; protect(0) - a load is refused. Then 8-byte ranges until protect() says
    false - as many as ch32rv_pmp_free() said (3, 1 with the Stack Check guard); unprotecting the first moves the others
    down and the last still refuses; all unprotected, every word reads and free() is back."""
    m = ask(dut, "pmp", rb"PMP (NONE|(\d+) (\d) (\d) (\d) (\d) (\d) (\d) (\d) (\d+) (\d) (\d))")
    if m.group(1) == b"NONE":
        pytest.skip("n/a: no PMP on this core")
    free0, p1, r1, w1, u1, w2, p2, r2, taken, shift, all_ = (int(m.group(k)) for k in range(2, 13))
    record_property("pmp", json.dumps(dict(free=free0, taken=taken)))
    steps = dict(protect_read=p1, load=r1, store_refused=w1, unprotect=u1, store_after=w2, protect_none=p2,
                 load_refused=r2, shift=shift, all_back=all_)
    wrong = [k for k, v in steps.items() if not v]
    assert not wrong, f"wrong: {', '.join(wrong)}"
    assert taken == free0, f"{taken} ranges taken, ch32rv_pmp_free() said {free0}"


def test_adc_average(dut, ready, record_property):
    """CH32RVAdcStream's moving average (M030): settled on a 0 V pad, then the stream's conversions pointed at the
    console's TX pad (idle high, its pad untouched) and back at the 0 V one. Window 32: the average settles within 32
    counts under 4095 (a rising input stops up to window - 1 low) and falls to the 0 V pad's value (under 32);
    onAverageOutside(1000, 3000), armed at 0 V, calls back once below at once (the flag is a level), once above and
    once below again - each side once however long it stays out. Window 1024: rising stops within 1024 under 4095,
    falling reaches under 32."""
    m = ask(dut, "adcavg", rb"ADCAVG (NONE|(\d) (\d) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+))")
    if m.group(1) == b"NONE":
        pytest.skip("n/a: the ADC has no moving average (M030 only)")
    set_, armed, hi32, lo32, above, below, rate, hi1k, lo1k, at0, mid = (int(m.group(k)) for k in range(2, 13))
    record_property("adc_average", json.dumps(dict(rate=rate, w32=[hi32, lo32], w1024=[hi1k, lo1k], above=above,
                                                   below=below, armed=[at0 // 10, at0 % 10],
                                                   before_falling=[mid // 10, mid % 10])))
    assert set_ and armed, f"begin() / setMovingAverage() {set_}, onAverageOutside() {armed}"
    wrong = []
    if not 4095 - 32 < hi32 <= 4095:
        wrong.append(f"window 32: {hi32} on the high pad ({4096 - 32} .. 4095 expected)")
    if not lo32 < 32:
        wrong.append(f"window 32: {lo32} on the 0 V pad")
    if not 4095 - 1024 < hi1k <= 4095:
        wrong.append(f"window 1024: {hi1k} on the high pad ({4096 - 1024} .. 4095 expected)")
    if not lo1k < 32:
        wrong.append(f"window 1024: {lo1k} on the 0 V pad")
    if (above, below) != (1, 2):
        wrong.append(f"onAverageOutside(): {above} calls above, {below} below (1, 2 expected)")
    assert not wrong, " | ".join(wrong)


def test_dma(dut, ready, record_property):
    """CH32RVDma: begin() takes a free channel; a byte copy between shifted addresses, a word copy and a fill land
    exactly (the bytes around them untouched); copyAsync() runs while the CPU counts and calls onDone()'s callback
    once with its argument; a fill longer than CNTR's 65535 units goes in parts (where 66 KB of heap is free)."""
    m = ask(dut, "dma", rb"DMA (NONE|(\d+) (\d+) (\d) (\d) (\d) (\d) (\d+) (\d+) (\d))", timeout=15)
    assert m.group(1) != b"NONE", "begin() found no free DMA channel"
    dma, ch, odd, words, filled, async_, callbacks, turns, chunk = (int(m.group(k)) for k in range(2, 11))
    record_property("dma", json.dumps(dict(dma=dma, channel=ch, turns=turns, parts=chunk)))
    wrong = [name for name, ok in (("byte copy", odd), ("word copy", words), ("fill", filled),
                                   ("background copy", async_)) if not ok]
    assert not wrong, f"wrong data: {', '.join(wrong)} (DMA{dma} channel {ch})"
    assert callbacks == 1, f"onDone()'s callback ran {callbacks} times (100 per call with a wrong argument)"
    assert chunk != 0, "the 66001-byte fill in two parts came out wrong"


def test_dma_request(dut, ready, record_property):
    """CH32RVDma.beginRequest(): a timer's update requests at 10 kHz each move a free-running timer's count into a
    64-halfword ring. copy() is refused on that channel; startOnce() fills the ring once (two halves, onDone() once)
    with every step the update's period; startCircular() goes round for 50 ms with halvesFilled() equal to the
    onHalf() and onDone() calls and the ring's steps still the period (but one, where the write head stopped). Then
    the timer's DMA burst: startOnce() into DMAADR with DMACFGR set writes CH1CVR..CH3CVR on each update."""
    if ready.get("chip", "").startswith("CH32V003"):
        pytest.skip("the sketch leaves dmareq out on CH32V003 (16 KiB); CH32V006 runs it")
    m = ask(dut, "dmareq", rb"DMAREQ (NONE|(\d+(?: \d+){18}))", timeout=15)
    assert m.group(1) != b"NONE", "no two free timers, or the update's DMA channel is held"
    (timer, counter, dma, ch, refused, once, ended, once_halves, once_done, want, least, most, off,
     circ, halves, half_runs, done_runs, ring_off, burst) = (int(v) for v in m.group(2).split())
    record_property("dma_request", json.dumps(dict(timer=timer, counter=counter, dma=dma, channel=ch, step=want,
                                                   least=least, most=most, halves=halves)))
    assert refused, f"copy() ran on the request channel (DMA{dma} channel {ch})"
    assert once and ended, f"startOnce() {'did not end within 100 ms' if once else 'refused'}"
    assert (once_halves, once_done) == (2, 1), f"startOnce(): {once_halves} halves, {once_done} onDone() calls"
    assert off == 0, f"startOnce(): {off} of 63 steps off {want} by more than 2 (least {least}, most {most})"
    assert circ, "startCircular() refused"
    assert 10 <= halves <= 20, f"{halves} halves in 50 ms at 10 kHz and 32 per half (about 15)"
    assert halves == half_runs + done_runs and abs(half_runs - done_runs) <= 1, \
        f"halvesFilled() {halves} against {half_runs} onHalf() and {done_runs} onDone() calls"
    assert ring_off <= 1, f"{ring_off} steps of the ring off {want} (one at the write head allowed)"
    assert burst, "the timer's DMA burst (DMACFGR, 8 updates of CH1CVR..CH3CVR through DMAADR) left other values"


def test_irq_attach(dut, ready, record_property):
    """ch32rv_irq_attach(): a handler attached at run time to a vector nothing links a handler for runs once per raise
    with its argument, a vector with a linked handler is refused (it keeps its own), and after
    ch32rv_irq_detach() a raise runs nothing. Dispatched through Default_Handler (crt0's jump to
    ch32rv_irq_unhandled)."""
    m = ask(dut, "irqattach", rb"IRQATTACH (NONE|(\d+) (\d) (\d+) (\d) (\d) (\d+))")
    if m.group(1) == b"NONE":
        pytest.skip("no free vector")
    irqn, ok, runs, arg, refused, after = (int(m.group(k)) for k in range(2, 8))
    record_property("irq_attach", json.dumps(dict(irqn=irqn, runs=runs, after=after)))
    assert ok == 1, f"ch32rv_irq_attach({irqn}) refused a free vector"
    assert runs == 1 and arg == 1, f"the attached handler ran {runs} times (once expected), its argument seen {arg}"
    assert refused == 1, "a vector with a linked handler was taken"
    assert after == 1, f"the handler ran after ch32rv_irq_detach() ({after} runs in all)"


def test_vtf(dut, ready, record_property):
    """ch32rv_irq_set_fast() (VTF): a timer's update interrupt at the timer's full clock, 300 entries through the
    vector table, then 300 with the interrupt in a VTF slot: the slot is taken and is_fast() says so, the handler (the
    core's timer dispatch, the same one) runs every time, entry is no slower than through the table (the counter
    first read in the handler: the least of each run), and the slot is given back. On V103 the slot holds the target
    of the table's jump instruction."""
    m = ask(dut, "vtf", rb"VTF (NONE|(\d+) (\d) (\d) (\d+) (\d+) (\d+) (\d+) (\d))", timeout=15)
    if m.group(1) == b"NONE":
        pytest.skip("no free timer for the measurement")
    slots, ok, fast, table, vtf, n_table, n_vtf, still = (int(m.group(k)) for k in range(2, 10))
    record_property("vtf", json.dumps(dict(slots=slots, table_counts=table, vtf_counts=vtf, entries=[n_table, n_vtf])))
    assert n_table >= 300 and n_vtf >= 300, f"the handler ran {n_table} / {n_vtf} times"
    assert not still, "the slot was not given back"
    if slots == 0:
        assert (ok, fast) == (0, 0), "a series without VTF slots took one"
        return
    assert (ok, fast) == (1, 1), f"ch32rv_irq_set_fast() {ok}, is_fast() {fast}"
    assert vtf <= table, f"entry through the VTF slot took {vtf} counts, through the table {table}"
