"""selfcheck (case selfcheck): what the DUT can tell about itself with nothing wired
(tests/sketch_support/selfcheck/selfcheck.ino) - so it runs on every target, a WCH-LinkE's too.

selfcheck.time_rate: millis() and micros() read twice, 5 s apart by the host's clock: millis() within 3 % (+0.1 s
for the console's latency) of the host's clock - the internal oscillator's tolerance, wide enough for it and
narrow enough to see a clock setting off by a step - and micros() within 0.2 % of millis(). With
CH32_TEST_OPTIONS (run_hardware.py) the same at another CPU Clock entry.

selfcheck.clocks: the bus clocks the build assumes (CH32RV_PCLK2_HZ, internal/ch32rv_bus_clock.h) are the ones
RCC_CFGR0 is set to, where the family has the STM32F1-shaped PPRE2 field.

selfcheck.clock_source: the oscillator the Clock Source menu asked for is the one the part runs (CH32RV.getClockSource(),
RCC_CTLR's HSERDY): with clocksrc=crystal the crystal started - run it on a board that carries its EVT's (8 MHz on V20x / V30x /
L103 / V103 / M030, 24 on V00x, 20 on X3x5, 25 on V4x7 / H41x, 32 on V208) - and HSI otherwise; RCC_CFGR0's SWS is the
PLL where the setting has one, else that oscillator. With CH32_TEST_OPTIONS=clocksrc=crystal (and clock=...) per entry.

selfcheck.serial_transmit: every HardwareSerial object sends 64 bytes at 115200 and 1000000 baud: BRR is the
rounded clock / baud of the USART's own bus (USART1 on PCLK2, the rest on PCLK1), and sending them took 10 bits a
byte at that baud within 4 % (the buffered write, the interrupt and flush() included).

selfcheck.serial_receive: every HardwareSerial object at 9600 baud receives 16 bytes the sketch sends on the
USART's own RX pad, made a GPIO output (the pad's input path, which the USART reads, stays on): all of them, in
order, with no receive error. A 0xFF byte goes first and is dropped: the sketch's bit loop runs slow on its
first pass, which garbled the first byte on V006 and X035 (a frame of ten 1 bits did not warm the LOW write). Not where the pad is kept off (below) or held by the board (a WCH-Link's TX on
USART1's RX: the pulls do not move it, and driving it would fight that output). (Half duplex, the USART hearing its own TX line, received nothing on V203 / V208 /
V307 with TX push-pull, and open drain needs an outside pull-up.) A port whose begin() refuses (no default
route, or the baud out of reach) is reported and skipped.

selfcheck.spi: 128 bytes at 500 kHz on the default SPI: the BR field is the largest divider whose clock does
not exceed 500 kHz from the instance's bus clock, and the transfer took 8 bits a byte at that clock, the
polling's gaps allowed (-2 % .. +25 %).

selfcheck.gpio: on every pad the part bonds, but those kept off (device-data's pinout.csv: the debug pads, NRST
and the BOOT straps, the crystals' pads, USB's D+ / D- and CC - harness/place.py gpio_keep_off): INPUT_PULLUP
reads 1 and INPUT_PULLDOWN 0 - a pad that reads the same with both is held by something on the board, is never
driven and is recorded as `held`; then written HIGH and LOW as an output and read back, and five pulses written
raise 5 RISING, 5 FALLING and 10 CHANGE interrupts (attachInterrupt on the output itself: the EXTI line, its port
select and the dispatch).

selfcheck.pwm: on every PWM pad (a timer channel in the variant's table) but those kept off or held and the DAC
pads (analogWrite() sets the DAC there, analog's subject), analogWrite()
at 64 and 192 of 255, at 1 kHz and 10 kHz, read back on the pad's input path for 50 ms: the rising edges within 2 %
of the periods (2 at least) and the share of samples at 1 within 4 % of the duty - every timer channel's route and
its clock (the APB2 timers keep HCLK when APB2 is halved).

selfcheck.pwm_routes: the same pads on every way the variant's pad table gives them - each remapped route (or
alternate function), the complementary outputs and every timer, analogWrite()'s first choice or not - at 64 of 255
and 10 kHz, with the same limits.

selfcheck.vref: the supply worked out from the internal reference (CH32RV.getVddMillivolts(), with the family's
offset correction) reads 2.7-5.5 V, the parts' operating range (the bench's boards run on 3.3 V, the UIAPduino on
5 V; it read 4432 mV); a family whose data gives no reference voltage (X035) records the raw value and skips.
analogReadVref()'s raw value is recorded only:
on CH32L103 it read 1545 in one run and 945 in the next (2026-11-12), the VDDA / 2 offset the correction takes out.

A board whose record has a defect losing "gpio-drive" (CH32M030's motor board: its pads drive the inverter's
gates) skips every check that drives a pad: serial_receive, spi and gpio.

Started 2026-11-12 with the user's direction: as much as can be checked without wiring, the wiring kept to
what only the outside can show (the pad, the level, the real speed against a partner)."""
import json
import pathlib
import secrets

import pytest
import sys
sys.path.insert(0, str(pathlib.Path(__file__).parent))   # bench_ready.py is staged beside the test (run_hardware.py)
import bench_ready  # noqa: E402


def settings(test_file):
    return json.loads(pathlib.Path(test_file).with_name("case.json").read_text())


def pad(pin):
    """The pad name of a sketch pin number (the variants' CH32RV_PIN(port, bit): (port + 2) << 5 | bit)."""
    return f"P{chr(ord('A') + (pin >> 5) - 2)}{pin & 31}"


def no_drive():
    """Skip a check that drives pads where the board's record forbids it (defects' lose: gpio-drive)."""
    for defect in settings(__file__)["target"].get("record", {}).get("defects", []):
        if "gpio-drive" in defect.get("lose", []):
            pytest.skip(f"the board's pads are not driven: defect {defect.get('id')}")


def keep_off():
    """The pads the run says never to drive (harness/place.py gpio_keep_off: debug, reset, straps, crystals, USB)."""
    pads = settings(__file__)["target"].get("gpio_keep_off")
    if pads is None:
        pytest.skip("ch32-device-data is not fetched: no list of the pads to keep off")
    return set(pads)


def ask(dut, line, reply, timeout=10):
    dut.write(line)
    return dut.expect(reply + rb"\r?\n", timeout=timeout)


@pytest.fixture
def ready(dut):
    case = settings(__file__)
    nonce = secrets.token_hex(4)
    m = bench_ready.ready(dut, rb" (\S+)", nonce=nonce)
    assert m.group(1).decode() == case["build_id"], "the DUT runs another build"
    f_cpu, hclk, pclk1, pclk2, cfgr0, from_reg, from_reg1 = ask(
        dut, "clocks", rb"CLOCKS (\d+) (\d+) (\d+) (\d+) ([0-9a-f]+) (\d+) (\d+)").groups()
    return dict(f_cpu=int(f_cpu), hclk=int(hclk), pclk1=int(pclk1), pclk2=int(pclk2), cfgr0=int(cfgr0, 16),
                pclk2_register=int(from_reg), pclk1_register=int(from_reg1))


def test_time_rate(dut, ready, record_property):
    """millis() and micros() against the host's clock over 5 s. The DUT reads its clock between the host's write and
    the answer, so its interval lies between the shortest and the longest those times allow: a busy host widens it."""
    import time as host_time

    def stamp():
        before = host_time.monotonic()
        m = ask(dut, "time", rb"TIME (\d+) (\d+)[ 0-9a-f]*")
        return before, host_time.monotonic(), int(m.group(1)), int(m.group(2))
    before0, after0, ms0, us0 = stamp()
    host_time.sleep(5)
    before1, after1, ms1, us1 = stamp()
    shortest, longest = (before1 - after0) * 1000, (after1 - before0) * 1000
    dut_ms = (ms1 - ms0) & 0xFFFFFFFF
    dut_us = (us1 - us0) & 0xFFFFFFFF
    record_property("time", json.dumps(dict(host_ms=[round(shortest), round(longest)], millis=dut_ms, micros=dut_us,
                                            f_cpu=ready["f_cpu"])))
    assert 0.97 * shortest - 2 <= dut_ms <= 1.03 * longest + 2, \
        f"millis() advanced {dut_ms} ms, {shortest:.0f}-{longest:.0f} ms on the host's clock (F_CPU {ready['f_cpu']})"
    assert abs(dut_us / 1000 - dut_ms) <= 0.002 * dut_ms + 2, \
        f"micros() advanced {dut_us} us while millis() advanced {dut_ms} ms"


def test_clocks(ready, record_property):
    record_property("clocks", json.dumps(ready))
    if not ready["pclk2_register"]:
        pytest.skip("n/a: the family's RCC has no PPRE2 field this test decodes")
    assert ready["pclk2_register"] == ready["pclk2"], \
        f"RCC_CFGR0 {ready['cfgr0']:#010x} gives PCLK2 {ready['pclk2_register']}, the build assumes {ready['pclk2']}"
    assert ready["pclk1_register"] == ready["pclk1"], \
        f"RCC_CFGR0 {ready['cfgr0']:#010x} gives PCLK1 {ready['pclk1_register']}, the build assumes {ready['pclk1']}"


def test_clock_source(dut, ready, record_property):
    """The oscillator the build asked for (Clock Source) is the one RCC runs."""
    asked, on_hse, use_pll, sws, hserdy = (int(x) for x in ask(
        dut, "source", rb"SOURCE (\d) (\d) (\d) (\d) (\d)").groups())
    record_property("source", json.dumps(dict(asked="hse" if asked else "hsi", on_hse=on_hse, use_pll=use_pll,
                                              sws=sws, hserdy=hserdy)))
    if asked:
        # A board with the EVT's crystal: HSI here is the fallback of a crystal that did not start.
        assert on_hse, "Clock Source = HSE, but the crystal did not start: the part runs the same entry on HSI"
        assert hserdy, "on HSE by CH32RV.getClockSource(), but RCC_CTLR's HSERDY is 0"
    else:
        assert not on_hse, "Clock Source = HSI (or no menu), but CH32RV.getClockSource() says HSE"
    # SWS: 0 HSI, 1 HSE, 2 PLL - the PLL's own source is family-specific and left to time_rate's frequency.
    want = 2 if use_pll else 1 if on_hse else 0
    assert sws == want, f"RCC_CFGR0's SWS is {sws}, the setting wants {want} (0 HSI, 1 HSE, 2 PLL)"


def test_rtc_clock(dut, ready, record_property):
    """The RTC counts what the RTC Clock menu asked: LSE (the crystal) when it was asked and started, LSI otherwise.
    The host does not know whether the board carries the crystal: with LSE asked and LSI running it records that the
    crystal did not start and skips; a series without an RTC says NONE (0)."""
    asked, clock = (int(x) for x in ask(dut, "rtcsrc", rb"RTCSRC (\d) (\d)").groups())
    record_property("rtc_clock", ["none", "lsi", "lse"][clock])
    if clock == 0:
        pytest.skip("no RTC on this series")
    if not asked:
        assert clock == 1, "RTC Clock = LSI (or no menu), but the RTC counts LSE"
    elif clock == 1:
        pytest.skip("RTC Clock = LSE, but the crystal did not start (none on this board?): the RTC counts LSI")


def test_hsi_calibration(dut, ready, record_property):
    """CH32RV.calibrateHsi() against the LSE: from three trim steps off, the trim it settles on is the nearest of its
    neighbours (each measured over 500 ms against the crystal; 300 ppm for the measurement's own spread) and within
    1 % of the right frequency. Runs where the build asked for the RTC's LSE and the system clock is HSI
    (CH32_TEST_OPTIONS=rtcclock=crystal)."""
    asked, clock = (int(x) for x in ask(dut, "rtcsrc", rb"RTCSRC (\d) (\d)").groups())
    if not asked or clock != 2:
        pytest.skip("needs the RTC on LSE (CH32_TEST_OPTIONS=rtcclock=crystal, a board with the crystal)")
    m = ask(dut, "hsical", rb"HSICAL (\d) (\d+) (-?\d+) (-?\d+) (-?\d+)", timeout=30)
    ok, trim, err, below, above = (int(x) for x in m.groups())
    record_property("hsi_calibration", json.dumps(dict(trim=trim, ppm=err, below=below, above=above)))
    if not ok:
        pytest.skip("calibrateHsi() false: the system clock is not HSI (Clock Source = HSE), or no HSITRIM (X3x5)")
    assert abs(err) < 10000, f"{err} ppm left at trim {trim}"
    assert abs(err) <= min(abs(below), abs(above)) + 300, \
        f"trim {trim} leaves {err} ppm, its neighbours {below} / {above} ppm"


def test_rtc_calibration(dut, ready, record_property):
    """(CH32_TEST_OPTIONS=rtcclock=crystal,clocksrc=crystal: both clocks crystals.) setRtcCalibration(ppm) slows the LSE RTC by that much (speeds it when negative): against micros() over 32 s each
    (CAL skips its pulses at once every 2^20 LSE periods, 32 s: a shorter window holds that moment or not),
    the RTC's rate moves from setRtcCalibration(0)'s by -ppm within 50 ppm (the RTC read to its prescaler period,
    30.5 us, and micros() to 1 us: about 1 ppm in 32 s; the system clock's own drift between the windows is the rest). 120 is CAL alone
    on the series that have it, -1000 and 1000 move the prescaler too. Calibration 0 is left at the end."""
    asked, clock = (int(x) for x in ask(dut, "rtcsrc", rb"RTCSRC (\d) (\d)").groups())
    if not asked or clock != 2:
        pytest.skip("needs the RTC on LSE (CH32_TEST_OPTIONS=rtcclock=crystal, a board with the crystal)")
    on_hse = int(ask(dut, "source", rb"SOURCE \d (\d) \d \d \d").group(1))
    if not on_hse:
        pytest.skip("needs a crystal for micros() too (clocksrc=crystal): HSI drifts by hundreds of ppm between windows")
    rates = {}
    try:
        for ppm in (0, 120, -1000, 1000):
            ok, rate = (int(x) for x in ask(dut, f"rtccal {ppm} 32000", rb"RTCCAL (\d) (-?\d+)", timeout=45).groups())
            assert ok, f"setRtcCalibration({ppm}) false with the RTC on LSE"
            rates[ppm] = rate
    finally:
        ask(dut, "rtccal 0 10", rb"RTCCAL \d -?\d+")
    record_property("rtc_calibration", json.dumps(rates))
    for ppm in (120, -1000, 1000):
        moved = rates[0] - rates[ppm]
        assert abs(moved - ppm) <= 50, f"setRtcCalibration({ppm}) moved the RTC by {moved} ppm"


def test_rtc_output(dut, ready, record_property):
    """setRtcOutput(CLOCK) puts the RTC clock / 64 on the TAMPER pad: from the LSE 512 Hz, counted on the pad itself
    (PC13, an input) for a second of micros() - the system clock's own error (HSI: up to 1-2 %) on top of it. H41x
    has no such output (false)."""
    asked, clock = (int(x) for x in ask(dut, "rtcsrc", rb"RTCSRC (\d) (\d)").groups())
    if not asked or clock != 2:
        pytest.skip("needs the RTC on LSE (CH32_TEST_OPTIONS=rtcclock=crystal, a board with the crystal)")
    ok, edges = (int(x) for x in ask(dut, "rtcout", rb"RTCOUT (\d) (-?\d+)", timeout=10).groups())
    record_property("rtc_output_edges", edges)
    if not ok:
        pytest.skip("no RTC clock output on this series (H41x)")
    if edges < 0:
        pytest.skip("the variant names no PC13 to read the TAMPER pad back on")
    assert abs(edges - 512) <= 11, f"{edges} rising edges in a second on PC13, want 512 (LSE / 64) within 2 %"


@pytest.mark.parametrize("baud", [115200, 1000000])
def test_serial_transmit(dut, ready, baud, record_property):
    count = int(ask(dut, "ports", rb"PORTS (\d+)").group(1))
    if not count:
        pytest.skip("n/a: no HardwareSerial on this board")
    n = 64
    results, wrong, closed, unreachable = {}, [], [], []
    for k in range(count):
        m = ask(dut, f"tx {k} {baud} {n}", rb"TX (\d+) (?:(CLOSED)|(\d+) (\d+) (\d+))", timeout=15)
        number = int(m.group(1))
        if m.group(2):
            clock = min(ready["pclk1"], ready["pclk2"]) if not number else \
                ready["pclk2"] if number == 1 else ready["pclk1"]
            if (clock + baud // 2) // baud < 16:
                unreachable.append(f"port {k} ({clock} Hz / 16 is below {baud} baud)")
            else:
                closed.append(f"port {k} (USART{number})")
            continue
        sent, took, brr = (int(x) for x in m.groups()[2:])
        clock = ready["pclk2"] if number == 1 else ready["pclk1"]
        want_brr = (clock + baud // 2) // baud
        ideal = n * 10 * 1e6 / baud
        results[f"USART{number}"] = dict(sent=sent, us=took, brr=brr)
        if sent != n:
            wrong.append(f"USART{number}: sent {sent} of {n}")
        if brr != want_brr:
            wrong.append(f"USART{number}: BRR {brr}, want {want_brr} ({clock} Hz / {baud})")
        if not (0.96 * ideal <= took <= 1.04 * ideal + 200):
            wrong.append(f"USART{number}: {n} bytes took {took} us, {ideal:.0f} at {baud} baud")
    record_property("ports", json.dumps(results))
    if closed:
        record_property("closed", ", ".join(closed))
    if not results and unreachable and not closed:
        pytest.skip("begin() refuses a divider below 16: " + ", ".join(unreachable))
    assert results, "no port opened"
    assert not wrong, " | ".join(wrong)


def test_serial_receive(dut, ready, record_property):
    no_drive()
    count = int(ask(dut, "ports", rb"PORTS (\d+)").group(1))
    if not count:
        pytest.skip("n/a: no HardwareSerial on this board")
    off = keep_off()
    n = 16
    results, wrong, left = {}, [], []
    for k in range(count):
        number, pin = (int(x) for x in ask(dut, f"rxpin {k}", rb"RXPIN (\d+) (-?\d+)").groups())
        if pin >= 0 and pad(pin) in off:
            left.append(f"USART{number} ({pad(pin)}: kept off)")
            continue
        m = ask(dut, f"rx {k} {n}", rb"RX (\d+) (?:(CLOSED|HELD)|(\d+) (\d+) (\d+) ([0-9a-f]{8}))", timeout=15)
        if m.group(2):
            left.append(f"USART{number} ({m.group(2).lower()})")
            continue
        received, matching, errors = (int(x) for x in m.groups()[2:5])
        first = m.group(6).decode()
        results[f"USART{number}"] = dict(received=received, matching=matching, errors=errors, first=first)
        if received != n or matching != n or errors:
            wrong.append(f"USART{number}: received {received}, {matching} in order of {n}, errors {errors:#x}, "
                         f"first bytes {first} (sent 55 70 1f 3a)")
    record_property("ports", json.dumps(results))
    if left:
        record_property("left", ", ".join(left))
    assert results, "no port could be fed: " + ", ".join(left)
    assert not wrong, " | ".join(wrong)


def test_spi(dut, ready, record_property):
    no_drive()
    m = ask(dut, "spi 500000 128", rb"SPI (\d+) (?:(NONE)|(\d+) (\d+))")
    if m.group(2):
        pytest.skip("n/a: no hardware SPI with a default route")
    number, took, br = int(m.group(1)), int(m.group(3)), int(m.group(4))
    clock = ready["pclk2"] if number == 1 else ready["pclk1"]
    want_br = next((b for b in range(8) if clock >> (b + 1) <= 500000), 7)
    sck = clock >> (want_br + 1)
    ideal = 128 * 8 * 1e6 / sck
    record_property("spi", json.dumps(dict(spi=number, us=took, br=br, sck=sck)))
    assert br == want_br, f"SPI{number}: BR {br}, want {want_br} ({clock} Hz bus, 500 kHz asked)"
    # Between bytes the CPU writes and reads DATAR: about 50 cycles a byte on V003 at 8 MHz (6 us, 2026-11-13).
    gaps = 128 * 64 * 1e6 / ready["f_cpu"]
    assert 0.98 * ideal <= took <= 1.25 * ideal + gaps, \
        f"SPI{number}: 128 bytes took {took} us, {ideal:.0f} at {sck} Hz (F_CPU {ready['f_cpu']})"


def test_gpio(dut, ready, record_property):
    no_drive()
    off = keep_off()
    pins = [int(p) for p in ask(dut, "allpins", rb"ALLPINS([ \d]*)").group(1).split()]
    pins = [p for p in pins if pad(p) not in off]
    if not pins:
        pytest.skip("no pad to drive")
    results, wrong, held = {}, [], {}
    for pin in pins:
        m = ask(dut, f"gpio {pin}", rb"GPIO -?\d+ (?:HELD (\d)|(\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+))")
        if m.group(1) is not None:
            held[pad(pin)] = int(m.group(1))     # something on the board holds it: never driven
            continue
        high, low, rise, fall, change, up, down = (int(x) for x in m.groups()[1:])
        results[pad(pin)] = [high, low, rise, fall, change]
        if (high, low) != (1, 0):
            wrong.append(f"{pad(pin)}: read {high} at HIGH, {low} at LOW")
        if (rise, fall, change) != (5, 5, 10):
            wrong.append(f"{pad(pin)}: {rise} RISING, {fall} FALLING, {change} CHANGE of 5, 5, 10")
        if (up, down) != (1, 0):
            wrong.append(f"{pad(pin)}: read {up} with INPUT_PULLUP, {down} with INPUT_PULLDOWN")
    record_property("gpio", json.dumps(results))
    record_property("held", json.dumps(held))
    record_property("kept_off", json.dumps(sorted(off)))
    assert results, "every pad is held or kept off"
    assert not wrong, " | ".join(wrong)


@pytest.mark.parametrize("hz", [1000, 10000])
def test_pwm(dut, ready, hz, record_property):
    no_drive()
    off = keep_off()
    pins = [int(p) for p in ask(dut, "allpins", rb"ALLPINS([ \d]*)").group(1).split()]
    results, wrong, held = {}, [], []
    for pin in (p for p in pins if pad(p) not in off):
        for duty in (64, 192):
            m = ask(dut, f"pwm {pin} {duty} {hz}", rb"PWM -?\d+ (?:(NONE|HELD)|(\d+) (\d+) (\d+) (\d+) (\d+))")
            if m.group(1) == b"NONE":
                break
            if m.group(1) == b"HELD":
                held.append(pad(pin))
                break
            timer, channel, edges, highs, samples = (int(x) for x in m.groups()[1:])
            want_edges = hz * 0.05
            share = highs / samples if samples else 0
            results[f"{pad(pin)}/{duty}"] = dict(tim=f"{timer}.{channel}", edges=edges, duty=round(share, 3),
                                                 samples=samples)
            if abs(edges - want_edges) > max(2, 0.02 * want_edges):
                wrong.append(f"{pad(pin)} (TIM{timer} CH{channel}) at {hz} Hz: {edges} periods in 50 ms, "
                             f"{want_edges:.0f} expected")
            if abs(share - duty / 255) > 0.04:
                wrong.append(f"{pad(pin)} (TIM{timer} CH{channel}) duty {duty}/255 at {hz} Hz: read high "
                             f"{share:.1%} of {samples} samples")
    record_property("pwm", json.dumps(results))
    if held:
        record_property("held", json.dumps(held))
    if not results:
        pytest.skip("no PWM pad to drive")
    assert not wrong, " | ".join(wrong)


def test_pwm_routes(dut, ready, record_property):
    no_drive()
    off = keep_off()
    pins = [int(p) for p in ask(dut, "allpins", rb"ALLPINS([ \d]*)").group(1).split()]
    results, wrong, held = {}, [], []
    hz, duty = 10000, 64
    want_edges = hz * 0.05
    for pin in (p for p in pins if pad(p) not in off):
        for n in range(64):
            m = ask(dut, f"pwmway {pin} {n} {duty} {hz}", rb"PWMWAY -?\d+ (?:(NONE|HELD)|((?:\d+ ){6}\d+))")
            if m.group(1) == b"NONE":
                break
            if m.group(1) == b"HELD":
                held.append(pad(pin))
                break
            timer, channel, chn, route, edges, highs, samples = (int(x) for x in m.group(2).split())
            share = highs / samples if samples else 0
            way = f"{pad(pin)} (TIM{timer} CH{channel}{'N' if chn else ''}, route {route})"
            results[way] = dict(edges=edges, duty=round(share, 3))
            if abs(edges - want_edges) > 0.02 * want_edges or abs(share - duty / 255) > 0.04:
                wrong.append(f"{way}: {edges} periods in 50 ms ({want_edges:.0f} expected), high {share:.1%}")
    record_property("pwm_routes", json.dumps(results))
    if held:
        record_property("held", json.dumps(held))
    if not results:
        pytest.skip("no PWM pad to drive")
    assert not wrong, f"{len(wrong)} of {len(results)}: " + " | ".join(wrong)


def test_vref(dut, ready, record_property):
    value, full, vdd = (int(x) for x in ask(dut, "vref", rb"VREF (-?\d+) (\d+) (\d+)").groups())
    if value < 0 or not full:
        pytest.skip("no ADC (or not at this CPU Clock)")
    if value == 0:
        pytest.skip("n/a: no internal reference in the data (CH32M030)")
    record_property("vref", json.dumps(dict(raw=value, full=full, vdd_mv=vdd)))
    if not vdd:
        pytest.skip(f"no reference voltage in the data to work VDD out (raw {value} of {full} recorded)")
    assert 2700 <= vdd <= 5500, f"VDD read as {vdd} mV from the internal reference (raw {value} of {full})"
