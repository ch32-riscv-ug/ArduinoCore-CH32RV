"""signals (case signals): one-line signals on a `<port>@<pad>` line the probe reaches (bench_lines.py gpio_lines). The
test picks the line: for analogWrite() and the pulse capture the first that is a PWM pad of a timer (the DUT says,
from its variant), else the first plain one. Each test skips when the port has no such line.

The waveforms are WireSkein's to judge (pytest-embedded-wireskein's ws_run). One capture of the line and two
neighbours streams while the test goes through its conditions (ws_capture.stream); each condition is a section (##)
opened as its command is sent, its expectation is the state the line becomes (becomes): before it the state it was
in, then one change with at most `irregular_max` pulses of neither, then every period right. The outer section has
only_moving (the neighbours stay still). The core's rules for a change: a duty or a Servo pulse width switches at
the period's end (0 cut periods), a PWM frequency may cut 2, tone 1, and starting or stopping an output 1 (the
default). The plugin fails the test on an NG or an unchecked item. What the DUT itself reports (interrupt counts,
the capture's readings) is compared here.

- signals.pwm: analogWrite() of 64, 128 and 192 at 1 kHz (a 1 kHz square of that duty, 2 %, 1 point), the same
  value again, 255 and 0 (the line high and low), 128 at 2 kHz and 500 Hz (analogWriteFrequency), and stopped.
- signals.servo: Servo.writeMicroseconds() of 544, 1000, 1500, 2000 and 2400 us and 2400 again (50 Hz, the pulse
  within 30 us), then detach() (low).
- signals.tone: tone() of 440 Hz, 2 kHz and 2 kHz again (50 %, 2 %, 1 point), noTone() (low), and tone() of 1 kHz
  for 30 ms (30 periods, then low).
Each waveform condition wants 20 periods after its change and the change within 300 ms of the command (the console's
path over the network moves by up to about 230 ms).
- signals.interrupt: attachInterrupt RISING, FALLING and CHANGE while the probe drives the line through 20 periods:
  20, 20 and 40 edges counted.
- signals.timer-input: CH32RVPulseCapture on the line while the probe's PWM makes 1 kHz at 25 % and 10 kHz at 50 %:
  the period and the high time within 1 % (+ one tick) of what the probe says it made.
- signals.capture-after-pwm: on a PWM pad, CH32RVPulseCapture.begin() is refused while analogWrite() drives it and
  succeeds once the sketch has stopped the PWM in any of the Arduino ways: analogWrite(pin, 0), pinMode(),
  digitalWrite(). How the core shares its timers is its own; this is what a sketch sees.
- signals.rgb-led: rgbLedWrite() of one LED, the same again, and three LEDs in one ch32rv_rgb_led_write() (one
  frame, no gap between LEDs), captured at 60 MS/s - T = T0H,
  0.35 us: 20 / T is 57 MS/s (tests/README.ja.md, 取り込みの速さ). WireSkein's rgb_led judges the bytes (GRB) and
  every T0H, T1H and bit period within WS2812B's windows (0.25-0.55, 0.65-0.95 and 0.65-1.85 us) and the latch low
  after the frame (50 us at least). On a pad of the WS2812 block (V4x7, X3x5: the DUT says, rgbhw) the frames are
  the block's and judged the same; which way it went is recorded.
- signals.rgb-led-hardware: the same on a pad of the WS2812 block - a `<port>.argb@<pad>` line first, else any
  `<port>@<pad>` line the DUT names as one - with eight LEDs in one call besides three (the DMA feeding the block
  across many bytes). Skips where no labelled line is such a pad. That interrupts stay on while the block sends is
  selfsys.rgb_led_irq's (the DUT counts them itself, no wiring).

The timer features (2026-11-17). The DUT says which ways each line has to a timer (`pad`: its variant's
CH32RV_TIMER_PADS - channel, complementary output or break input, on which route) and what its build holds (`has`:
V003's 16 KB leaves out the timer outputs, the edge capture and Ticker; those tests skip there, naming it). A test
skips, naming what it looked for, when no labelled line is such a pad.
- signals.pwm-route / signals.pwm-complementary: analogWrite() on a pad with no default PWM (CH32RV_PWM_PIN_TO_*)
  that a timer analogWrite() may take (not tone()'s / Servo's TIM4 / TIM5) reaches on another route (a remap, or another alternate function), and on a complementary
  output (CHxN alone: not inverted): 64 and 192 at 1 kHz (2 %, 1 point), stopped. The timer's `route` is recorded.
- signals.complementary: CH32RVComplementaryPwm on a CHx and the CHxN of the same channel and route at 20 kHz, half
  duty, with the dead times 500 ns and 1000 ns: both lines at 20 kHz (10 MS/s), then WireSkein's dead_time between
  them within 100 ns of what the DUT says it set (100 MS/s: T = 100 ns, the tolerance, at 10 / T - tests/README.ja.md
  取り込みの速さ). Where a third line is the timer's break input on that route, the probe holds it high, the DUT
  attaches it active low, the probe pulls it low (both outputs low within 50 ms of the section, the break latched),
  lets go, and resume() runs them again.
- signals.one-pulse: CH32RVOnePulse fired with 200 us delay and 50 us width, then 100 us and 1 ms: exactly one pulse
  each, its width within 2 % + 0.4 us (the DUT's clock; 5 MS/s).
- signals.output-compare: CH32RVOutputCompare with a 1000 us period, TOGGLE 250 us in (a 500 Hz square, half duty),
  TOGGLE moved to 600 us (the same wave, its phase moved), FORCE_ACTIVE (high), FORCE_INACTIVE (low), end (low).
- signals.edge-capture: CH32RVInputCapture at 1 MHz on a channel's pad - CH3 / CH4 or a pad off the default route
  first, when the bench has one - while the probe's PWM makes 1 kHz at 25 %: CHANGE gives the high and low times
  alternately, RISING and FALLING the period, each within 1 % + 1 tick of what the probe made (the first 8 edges).
- signals.timer-pulse-in: timerPulseIn() (CH32RVTimerInput: pulseIn() by the timer's capture, opt-in; pulseIn()
  itself stays the software loop) of HIGH and LOW on a timer channel's pad against the probe's PWM (1 kHz at 25 %,
  10 kHz at 50 %), against the DUT's own timebase measured in the test (micros() against the host's clock):
  within that rate's uncertainty + 3 us (2 ticks and the pads' edges).
- signals.ticker / signals.hw-timer: a Ticker (attach_us 500 and 100) and timerAlarm() (250 us, autoreload)
  toggling a line from their callbacks: 1 kHz, 5 kHz and 2 kHz squares (2 %, half duty within 2 points); once_us
  2000 and a one-shot alarm at 1500 us after the line was set high: one pulse of that width (2 % + 20 us). 1 MS/s:
  the tolerances are tens of microseconds."""
import json
import pathlib
import sys
import time

import pexpect
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).parent))   # bench_lines.py, ws_capture.py are staged beside the test
import bench_lines
from bench_lines import gpio_lines
import ws_capture
from wireskein.runlog import becomes, dead_time, ends, level, only_moving, phase, pulses, rgb_led, skew, trim
import bench_ready   # staged beside the test (run_hardware.py)


def settings(test_file):
    return json.loads(pathlib.Path(test_file).with_name("case.json").read_text())


def ask(dut, line, reply, timeout=10):
    dut.write(line)
    return dut.expect(reply + rb"\r?\n", timeout=timeout)


def ready(dut, case):
    """Restart the DUT, then wait for its answer: each test starts from a fresh run, independent of what an earlier
    test left."""
    dut.write("restart")
    # Lines sent while the DUT restarts are lost; bench_ready asks again until the new run answers.
    time.sleep(0.5)
    m = bench_ready.ready(dut, rb" (\S+)", timeout=15)
    assert m.group(1).decode() == case["build_id"], "the DUT runs another build"


def labelled_lines(oep_host, case):
    """The port's `<port>@<pad>` lines, or skip."""
    lines = gpio_lines(oep_host, case["target"])
    if not lines:
        pytest.skip("the probe labels no <port>@<pad> line")
    return lines


def first_line(oep_host, case):
    return labelled_lines(oep_host, case)[0]


def timer_pad(dut, lines, channels=(1, 2, 3, 4)):
    """The first of `lines` that is a PWM pad of a timer, on one of `channels` (the DUT's variant says), or None."""
    for candidate in lines:
        m = ask(dut, f"caps {candidate['pin']}", rb"CAPS \d+ (\d+) (\d+)")
        if int(m.group(1)) and int(m.group(2)) in channels:
            return candidate
    return None


# Every waveform condition: 20 whole periods after the change at least (a change that comes late, near the
# section's end, fails), and the change within 300 ms of the command: the window opens as the host writes it, and the
# console's path (host -> probe over the network -> UART) moves by itself - a command's round trip took 8-232 ms on
# v203 and x035 alike (2026-11-17, the tone and pwm sections), a change 124 ms into the window once, so the bound is
# the path's, not the DUT's (the DUT acts within a period of reading the line). Frequencies within 2 % (the DUT's
# internal oscillator, about 1 % by part and temperature).
WAVE = dict(min_periods=20, within_s=0.3)


def sweep(dut, ws_run, oep_host, lines, title, conditions, *, rate=1_000_000, moving=1, quiet=None, gpio_taken=False,
          glitch_filter_ns=None):
    """Stream `lines` (the lines under test first, `moving` of them) while going through `conditions`: (name, command
    or None, reply pattern, expectations, hold s) each. Each is one section: the command is sent as it opens and the
    line held for `hold`; a callable command is the test's own action (the probe driving a line), with no reply. The
    reply is looked for in short tries with wait() between, so the stream keeps being read. `quiet`: the lines the
    probe's pull-ups hold (the neighbours, lines[moving:], by default). The moving lines have the probe's pull-down:
    undriven, a pad of the DUT's floats until it becomes the timer's, and V407's PA1 on the YD board picked up bursts
    every ~330 us (pwm_timer / phase_shift, 2026-11-21). `gpio_taken`: the test holds the probe's GPIO itself (it
    drives a line), and no line gets a pull. `glitch_filter_ns`: the probe's glitch filter on every line (pulses
    shorter are not seen, so not judged; WireSkein reports a time within it as unchecked). Returns the replies."""
    replies = []
    pads = [line["pad"] for line in lines[:moving]]

    def steps(wait):
        with ws_run.section(1, title, expect=[only_moving(pads)]):
            for name, command, reply, want, hold in conditions:
                with ws_run.section(2, name, expect=want):
                    if callable(command):
                        ws_run.note(name)
                        command()
                    elif command:
                        ws_run.command(command)
                        dut.write(command)
                        m = None
                        for _ in range(60):
                            try:
                                m = dut.expect(reply + rb"\r?\n", timeout=0.05)
                                break
                            except pexpect.TIMEOUT:
                                wait(0.05)
                        assert m is not None, f"{name}: no reply to {command!r}"
                        ws_run.reply(m.group(0).decode())
                        replies.append(m)
                    wait(hold)
    # The neighbours are only watched (only_moving): the probe's pull-ups hold them, or an undriven pad floats and
    # its drift reads as movement (V203 PA3 next to PA1's PWM, 2026-11-13).
    from oep_client import core
    from oep_client.fixture import Gpio
    host = oep_host.host
    gpio = Gpio(host)
    others = [line["channel"] for line in (lines[moving:] if quiet is None else quiet)]
    mine = [line["channel"] for line in lines[:moving]]
    if gpio_taken:
        others, mine = [], []
    if others + mine:
        core.plan_apply(host, [(gpio.fn, 1, ch) for ch in others + mine])
    try:
        for ch in others:
            gpio.configure(ch, Gpio.INPUT_PULLUP)
        for ch in mine:
            gpio.configure(ch, Gpio.INPUT_PULLDOWN)
        ws_capture.stream(ws_run, oep_host, lines, rate=rate, steps=steps, glitch_filter_ns=glitch_filter_ns)
    finally:
        for ch in others + mine:
            gpio.configure(ch, Gpio.INPUT)
        if others + mine:
            core.plan_release(host, [gpio.fn])
    return replies


def with_neighbours(oep_host, case, line, n=2):
    """The line under test and up to n other labelled lines, for only_moving."""
    return [line] + [p for p in gpio_lines(oep_host, case["target"]) if p["pad"] != line["pad"]][:n]


def test_pwm(dut, oep_host, ws_run):
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    line = timer_pad(dut, lines)
    if line is None:
        pytest.skip("no labelled line is a PWM pad: " + ", ".join(p["pad"] for p in lines))
    pad, pin = line["pad"], line["pin"]
    duty = lambda v, **k: [becomes(pad, freq_hz=1000, duty=v / 255, **WAVE, **k)]   # noqa: E731
    conditions = [
        ("rest", None, None, [level(pad, 0)], 0.03),
        ("value=64", f"pwm {pin} 64 1000", rb"PWM (\d)", duty(64), 0.03),               # a start: 1 cut period
        ("value=128", f"pwm {pin} 128 1000", rb"PWM (\d)", duty(128, irregular_max=0), 0.03),
        ("value=192", f"pwm {pin} 192 1000", rb"PWM (\d)", duty(192, irregular_max=0), 0.03),
        ("value=192 again", f"pwm {pin} 192 1000", rb"PWM (\d)", duty(192, irregular_max=0), 0.03),
        ("value=255", f"pwm {pin} 255 1000", rb"PWM (\d)", [becomes(pad, level=1)], 0.03),   # a plain level
        ("value=0", f"pwm {pin} 0 1000", rb"PWM (\d)", [becomes(pad, level=0)], 0.03),
        ("value=128 at 1 kHz", f"pwm {pin} 128 1000", rb"PWM (\d)", duty(128), 0.03),
        ("value=128 at 2 kHz", f"pwm {pin} 128 2000", rb"PWM (\d)",
         [becomes(pad, freq_hz=2000, duty=0.5, irregular_max=2, **WAVE)], 0.03),         # a new frequency: 2
        ("value=128 at 500 Hz", f"pwm {pin} 128 500", rb"PWM (\d)",
         [becomes(pad, freq_hz=500, duty=0.5, irregular_max=2, **WAVE)], 0.06),
        ("stopped", f"pwmoff {pin}", rb"PWMOFF", [becomes(pad, level=0)], 0.03),
    ]
    try:
        replies = sweep(dut, ws_run, oep_host, with_neighbours(oep_host, case, line), f"pwm {pad}", conditions)
        assert all(m.group(1) == b"1" for m in replies if m.group(0).startswith(b"PWM ")), \
            f"{pad}: analogWrite() found no PWM there"
    finally:
        ask(dut, f"pwmoff {pin}", rb"PWMOFF")
        ask(dut, f"input {pin}", rb"INPUT")


def test_servo(dut, oep_host, ws_run):
    case = settings(__file__)
    line = first_line(oep_host, case)
    ready(dut, case)
    pad, pin = line["pad"], line["pin"]
    # The widths come from the DUT's clock, an internal oscillator on most boards: up to 3 % of them besides the 30 us
    # (CH32V003's HSI is -1.2 / +1.6 % at 0-70 C and +-2.2 % over -40-85 C by its datasheet; v003f4p6 ran 1.3 % fast
    # on 2026-12-02, 2367 us for 2400; X035 2.8 % on 2026-11-17).
    width = lambda us, **k: [becomes(pad, period_s=0.02, high_s=us * 1e-6, high_abs_s=30e-6 + us * 1e-6 * 0.03,   # noqa: E731
                                     **WAVE, **k)]
    conditions = [("rest", None, None, [level(pad, 0)], 0.05),
                  ("us=544", f"servo {pin} 544", rb"SERVO (\d)", width(544), 0.5)]                    # a start
    conditions += [(f"us={us}", f"servo {pin} {us}", rb"SERVO (\d)", width(us, irregular_max=0), 0.5)
                   for us in (1000, 1500, 2000, 2400)]
    conditions += [("us=2400 again", f"servo {pin} 2400", rb"SERVO (\d)", width(2400, irregular_max=0), 0.5),
                   ("detach", "servooff", rb"SERVOOFF", [becomes(pad, level=0)], 0.06)]
    try:
        replies = sweep(dut, ws_run, oep_host, with_neighbours(oep_host, case, line), f"servo {pad}", conditions)
        assert all(m.group(1) == b"1" for m in replies if m.group(0).startswith(b"SERVO ")), "attach() failed"
    finally:
        ask(dut, "servooff", rb"SERVOOFF")
        ask(dut, f"input {pin}", rb"INPUT")


def test_tone(dut, oep_host, ws_run):
    case = settings(__file__)
    line = first_line(oep_host, case)
    ready(dut, case)
    pad, pin = line["pad"], line["pin"]
    note = lambda hz: [becomes(pad, freq_hz=hz, duty=0.5, duty_abs=0.01, **WAVE)]   # 1 cut period
    conditions = [("rest", None, None, [level(pad, 0)], 0.03),
                  ("hz=440", f"tone {pin} 440", rb"TONE", note(440), 0.06),
                  ("hz=2000", f"tone {pin} 2000", rb"TONE", note(2000), 0.03),
                  ("hz=2000 again", f"tone {pin} 2000", rb"TONE", note(2000), 0.03),
                  ("notone", f"notone {pin}", rb"NOTONE", [becomes(pad, level=0)], 0.03),
                  ("1 kHz for 30 ms", f"toned {pin} 1000 30", rb"TONE",
                   [pulses(pad, count=30, period_s=1e-3, period_rel=0.02), ends({pad: 0})], 0.08)]
    try:
        sweep(dut, ws_run, oep_host, with_neighbours(oep_host, case, line), f"tone {pad}", conditions)
    finally:
        ask(dut, f"notone {pin}", rb"NOTONE")
        ask(dut, f"input {pin}", rb"INPUT")


def test_interrupt(dut, oep_host, record_property):
    from oep_client import core
    from oep_client.fixture import Gpio
    case = settings(__file__)
    line = first_line(oep_host, case)
    ready(dut, case)
    host = oep_host.host
    gpio = Gpio(host)
    core.plan_apply(host, [(gpio.fn, 1, line["channel"])])
    try:
        for mode, name, want in ((1, "rising", 20), (2, "falling", 20), (3, "change", 40)):
            gpio.configure(line["channel"], Gpio.OUTPUT_LOW)
            assert ask(dut, f"irq {line['pin']} {mode}", rb"IRQ (\d)").group(1) == b"1"
            for _ in range(20):
                gpio.configure(line["channel"], Gpio.OUTPUT_HIGH)
                gpio.configure(line["channel"], Gpio.OUTPUT_LOW)
            got = int(ask(dut, "count", rb"COUNT (\d+)").group(1))
            ask(dut, f"irqoff {line['pin']}", rb"IRQOFF")
            record_property(name, got)
            assert got == want, f"{name}: {got} edges counted for {want}"
    finally:
        gpio.configure(line["channel"], Gpio.INPUT)
        core.plan_release(host, [gpio.fn])
    record_property("line", line["pad"])


def test_timer_input(dut, oep_host, record_property):
    """CH32RVTimerInput's period and high time against the probe's PWM (1 kHz 25 %, 10 kHz 50 %). The DUT's timer
    counts on its own clock (an internal oscillator: v003f4p6 ran 1.3 % fast on 2026-12-02, 0.3 % on 11-25), so the
    counts are judged against the DUT's timebase, measured as test_timer_pulse_in does (its micros() against the
    host's clock over at least 2 s): off by the rate's uncertainty times the period, plus 1 % of it for the probe's PWM
    and the latching, plus a tick."""
    from oep_client import core
    from oep_client.fixture import Pwm
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    line = timer_pad(dut, lines, channels=(1, 2))
    if line is None:
        pytest.skip("no labelled line is channel 1 or 2 of a timer: " + ", ".join(p["pad"] for p in lines))
    host = oep_host.host
    pwm = Pwm(host)
    core.plan_apply(host, pwm.assignments(line["channel"]))
    readings = []
    try:
        h0, us0, rtt0 = dut_stamp(dut)
        assert ask(dut, f"cap {line['pin']}", rb"CAP (\d)").group(1) == b"1", f"begin() refused {line['pad']}"
        for hz, duty in ((1000, 0.25), (10000, 0.5)):
            made = pwm.start(0, hz, round(duty * Pwm.FULL))
            # read() drops a period that began before the counter came round, so the first one after a change is
            # often refused (CH32RVTimerInput.h): read again until a period is there.
            got = None
            for _ in range(20):
                time.sleep(0.05)
                m = ask(dut, "capread", rb"PULSE (NONE|\d+ \d+ \d+)")
                if m.group(1) != b"NONE":
                    got = m.group(1)
                    break
            assert got is not None, f"no period read in 1 s at {made.hz:.1f} Hz"
            period, high, tick = (int(g) for g in got.split())
            record_property(f"made_{hz}", f"{made.hz:.3f} Hz {made.duty / Pwm.FULL:.4f}")
            record_property(f"read_{hz}", f"{period} {high} @ {tick}")
            readings.append((period, high, tick / made.hz, tick / made.hz * made.duty / Pwm.FULL))
        time.sleep(max(0.0, 2.0 - (time.monotonic() - h0)))
        h1, us1, rtt1 = dut_stamp(dut)
    finally:
        pwm.stop(0)
        ask(dut, "capoff", rb"CAPOFF")
        core.plan_release(host, [pwm.fn])
    span = h1 - h0
    rate = ((us1 - us0) & 0xFFFFFFFF) / 1e6 / span           # DUT seconds per host second
    rate_unc = (rtt0 + rtt1) / 2 / span
    record_property("dut_rate", f"{rate:.5f} +- {rate_unc:.5f} over {span:.2f} s")
    for period, high, want_period, want_high in readings:
        want_period, want_high = want_period * rate, want_high * rate
        allowed = want_period * (rate_unc + 0.01) + 1
        assert abs(period - want_period) <= allowed, \
            f"period {period} ticks for {want_period:.0f} +- {allowed:.0f} (the DUT's clock at {rate:.5f})"
        assert abs(high - want_high) <= allowed, \
            f"high {high} ticks for {want_high:.0f} +- {allowed:.0f} (the DUT's clock at {rate:.5f})"
    record_property("line", line["pad"])


def test_capture_after_pwm(dut, oep_host, record_property):
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    # A line whose channel 1 / 2 ways are all on the timer analogWrite() takes there: with another timer to take
    # (H417's PD4: TIM3 for analogWrite(), TIM11 CH2 too since 2026-11-23; PA5's analogWrite() on TIM8 CH1N when
    # TIM2 CH1 has another pad's PWM) the capture rightly begins there instead of being refused.
    line = None
    for candidate in lines:
        ways = {w[0] for w in pads(dut, candidate["pin"]) if w[2] == ROLE_CH and w[1] in (1, 2)}
        if not ways:
            continue
        ask(dut, f"pwm {candidate['pin']} 128 1000", rb"PWM (\d)")
        timer = int(ask(dut, f"pwmof {candidate['pin']}", rb"PWMOF (\d+)").group(1))
        ask(dut, f"pwmoff {candidate['pin']}", rb"PWMOFF")
        ask(dut, f"input {candidate['pin']}", rb"INPUT")
        if timer and ways == {timer}:
            line = candidate
            break
    if line is None:
        pytest.skip("no labelled line's capture ways (channel 1 / 2) are only the timer analogWrite() takes there: " +
                    ", ".join(p["pad"] for p in lines))
    pin = line["pin"]
    record_property("line", line["pad"])
    seen = {}
    for name, stop in (("analogWrite 0", f"pwm {pin} 0 1000"), ("pinMode", f"input {pin}"),
                       ("digitalWrite", f"level {pin} 0")):
        assert ask(dut, f"pwm {pin} 128 1000", rb"PWM (\d)").group(1) == b"1"
        held = ask(dut, f"cap {pin}", rb"CAP (\d)").group(1)
        ask(dut, "capoff", rb"CAPOFF")
        dut.write(stop)
        dut.expect(rb"(PWM \d|INPUT|LEVEL)\r?\n", timeout=10)
        back = ask(dut, f"cap {pin}", rb"CAP (\d)").group(1)
        ask(dut, "capoff", rb"CAPOFF")
        seen[name] = (held.decode(), back.decode())
        assert held == b"0", f"{line['pad']}: the capture took the timer while analogWrite() held it"
        assert back == b"1", f"{line['pad']}: CH32RVPulseCapture could not begin after {name} stopped the PWM"
    record_property("refused_then_began", json.dumps(seen))
    ask(dut, f"input {pin}", rb"INPUT")


def rgb_conditions(pad, pin, chains=(3,)):
    """test_rgb_led's conditions: one LED, the same again, and each of `chains` LEDs in one call."""
    one = "a5123c"                                  # green, red, blue of LED 0
    conditions = [("one LED", f"rgb {pin} 1", rb"RGB (\d+)", [rgb_led(pad, data=[one])], 0.02),
                  ("one LED again", f"rgb {pin} 1", rb"RGB (\d+)", [rgb_led(pad, data=[one])], 0.02)]
    # A chain is one ch32rv_rgb_led_write(): one frame, every bit judged as the single LEDs'.
    # A chain of separate rgbLedWrite() calls leaves the line low for the call between LEDs (13 us
    # on V006 at 24 MHz, 2026-11-17): not a promise of the core, not judged here.
    for n in chains:
        chain = "".join(f"a5{0x12 + i:02x}{0x3c ^ i:02x}" for i in range(n))
        conditions.append((f"{n} LEDs in one call", f"rgbbuf {pin} {n}", rb"RGB (\d+)",
                           [rgb_led(pad, data=[chain])], 0.02))
    return conditions


def rgb_hardware(dut, pin):
    return ask(dut, f"rgbhw {pin}", rb"RGBHW (\d)").group(1) == b"1"


def test_rgb_led(dut, oep_host, ws_run, record_property):
    case = settings(__file__)
    line = first_line(oep_host, case)
    ready(dut, case)
    pad, pin = line["pad"], line["pin"]
    # The CPU's frame on most pads; on a pad of the WS2812 block (V4x7, X3x5) the block's, judged the same.
    record_property("hardware", int(rgb_hardware(dut, pin)))
    try:
        sweep(dut, ws_run, oep_host, with_neighbours(oep_host, case, line), f"rgb {pad}", rgb_conditions(pad, pin),
              rate=60_000_000)
    finally:
        ask(dut, f"input {pin}", rb"INPUT")


def test_rgb_led_hardware(dut, oep_host, ws_run):
    """test_rgb_led on a pad of the WS2812 block (ARGB: the DUT says which), its frames by the block and its DMA:
    the same windows, and eight LEDs in one call besides three. The line is a plain `<port>@<pad>` one or the
    `<port>.argb@<pad>` role (an LED on it as well: the probe only reads it here)."""
    case = settings(__file__)
    candidates = gpio_lines(oep_host, case["target"])
    found, _ = bench_lines.lines(oep_host, case["target"], "argb")
    if "argb" in found:
        candidates = [found["argb"]] + [c for c in candidates if c["pad"] != found["argb"]["pad"]]
    if not candidates:
        pytest.skip("the probe labels no <port>@<pad> or <port>.argb@<pad> line")
    ready(dut, case)
    line = next((c for c in candidates if rgb_hardware(dut, c["pin"])), None)
    if line is None:
        pytest.skip("no labelled line is a pad of the WS2812 block (ch32rv_rgb_led_is_hardware()): "
                    + ", ".join(c["pad"] for c in candidates))
    pad, pin = line["pad"], line["pin"]
    lines = [line] + [p for p in gpio_lines(oep_host, case["target"]) if p["pad"] != pad][:2]
    try:
        sweep(dut, ws_run, oep_host, lines, f"rgb hardware {pad}", rgb_conditions(pad, pin, chains=(3, 8)),
              rate=60_000_000)
    finally:
        ask(dut, f"input {pin}", rb"INPUT")


# ---- the timer features (2026-11-17) ----

HAS_TIMER_OUTPUT, HAS_EDGE_CAPTURE, HAS_TICKER = 1, 2, 4
ROLE_CH, ROLE_CHN, ROLE_BKIN, ROLE_ETR = 0, 1, 2, 3


def has(dut, bit, what):
    """Skip unless the DUT's build holds `bit` of `has` (V003's 16 KB leaves some out)."""
    if not int(ask(dut, "has", rb"HAS (\d+)").group(1)) & bit:
        pytest.skip(f"{what} is not in this build of the signals sketch (V003's 16 KB)")


def pads(dut, pin, pwm=False, roles=None):
    """The pad's ways to a timer as the DUT's table lists them (the order analogWrite() tries them):
    [(timer, channel, role, route)]. pwm: only the timers analogWrite() may take (not tone()'s / Servo's TIM4 /
    TIM5, CH32RV_PWM_TIMER_MASK). roles: a mask of ROLE_* bits (the DUT's default: CHx, CHxN, BKIN)."""
    out = []
    for n in range(24):
        timer, channel, role, route, may = (int(g) for g in ask(
            dut, f"pad {pin} {n}" + (f" {roles}" if roles is not None else ""),
            rb"PAD (\d+) (\d+) (\d+) (\d+) (\d)").groups())
        if not timer:
            break
        if may or not pwm:
            out.append((timer, channel, role, route))
    return out


def default_pwm(dut, pin):
    m = ask(dut, f"caps {pin}", rb"CAPS \d+ (\d+) (\d+)")
    return int(m.group(1)), int(m.group(2))


def duty_sweep(dut, ws_run, oep_host, case, line, title):
    """analogWrite() of 64 and 192 at 1 kHz on the line, then stopped (test_pwm's conditions, fewer)."""
    pad, pin = line["pad"], line["pin"]
    duty = lambda v, **k: [becomes(pad, freq_hz=1000, duty=v / 255, **WAVE, **k)]   # noqa: E731
    conditions = [
        ("rest", None, None, [level(pad, 0)], 0.03),
        ("value=64", f"pwm {pin} 64 1000", rb"PWM (\d)", duty(64), 0.03),
        ("value=192", f"pwm {pin} 192 1000", rb"PWM (\d)", duty(192, irregular_max=0), 0.03),
        ("stopped", f"pwmoff {pin}", rb"PWMOFF", [becomes(pad, level=0)], 0.03),
    ]
    try:
        replies = sweep(dut, ws_run, oep_host, with_neighbours(oep_host, case, line), title, conditions)
        assert all(m.group(1) == b"1" for m in replies if m.group(0).startswith(b"PWM ")), \
            f"{pad}: analogWrite() found no PWM there"
    finally:
        ask(dut, f"pwmoff {pin}", rb"PWMOFF")
        ask(dut, f"input {pin}", rb"INPUT")


def test_pwm_route(dut, oep_host, ws_run, record_property):
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    for line in lines:
        ways = [w for w in pads(dut, line["pin"], pwm=True) if w[2] == ROLE_CH]
        if ways and default_pwm(dut, line["pin"]) == (0, 0):
            break
    else:
        pytest.skip("no labelled line is a timer channel's pad on another route only: " +
                    ", ".join(p["pad"] for p in lines))
    timer, channel, _, route = ways[0]
    record_property("way", f"{line['pad']} TIM{timer} CH{channel} route {route}")
    duty_sweep(dut, ws_run, oep_host, case, line, f"pwm on another route {line['pad']}")
    ask(dut, f"pwm {line['pin']} 128 1000", rb"PWM (\d)")
    record_property("route_set", int(ask(dut, f"route {timer}", rb"ROUTE (\d+)").group(1)))
    ask(dut, f"pwmoff {line['pin']}", rb"PWMOFF")


def test_pwm_sequence(dut, oep_host, ws_run, record_property):
    """CH32RVPwmSequence (2026-11-23): WS2812 bytes as one duty per 800 kHz period, moved by the timer's update DMA
    from an array - judged as a WS2812 line by WireSkein (the bytes, T0H / T1H / bit period, the reset after), on a
    labelled line that is a timer channel's pad."""
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    has(dut, HAS_TIMER_OUTPUT, "CH32RVPwmSequence")
    line = next((l for l in lines if any(w[2] == ROLE_CH for w in pads(dut, l["pin"])) and
                 ask(dut, f"pwmseqcan {l['pin']}", rb"PWMSEQCAN (\d)").group(1) == b"1"), None)
    if line is None:
        pytest.skip("no labelled line is a pad of a timer with an update DMA request: " +
                    ", ".join(p["pad"] for p in lines))
    pad, pin = line["pad"], line["pin"]
    one, chain = "ff0055", "102030a5c30f"
    conditions = [("one LED", f"pwmseq {pin} {one}", rb"PWMSEQ (\d) (\d+)", [rgb_led(pad, data=[one])], 0.02),
                  ("two LEDs", f"pwmseq {pin} {chain}", rb"PWMSEQ (\d) (\d+)", [rgb_led(pad, data=[chain])], 0.02)]
    try:
        replies = sweep(dut, ws_run, oep_host, with_neighbours(oep_host, case, line), f"pwm sequence {pad}",
                        conditions, rate=60_000_000)
        assert all(m.group(1) == b"1" for m in replies if m.group(0).startswith(b"PWMSEQ")), \
            f"{pad}: CH32RVPwmSequence did not start (no update DMA request, or its channel taken)"
        record_property("top", int(replies[-1].group(2)))
    finally:
        ask(dut, f"input {pin}", rb"INPUT")


def test_pwm_complementary(dut, oep_host, ws_run, record_property):
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    for line in lines:
        ways = [w for w in pads(dut, line["pin"], pwm=True) if w[2] in (ROLE_CH, ROLE_CHN)]
        if ways and ways[0][2] == ROLE_CHN:          # analogWrite() takes the CHxN
            break
    else:
        pytest.skip("no labelled line is a complementary output (CHxN) that analogWrite() takes first: " +
                    ", ".join(p["pad"] for p in lines))
    record_property("way", f"{line['pad']} " + " ".join(f"TIM{t} CH{c}{'N' if r else ''} route {x}"
                                                        for t, c, r, x in ways))
    duty_sweep(dut, ws_run, oep_host, case, line, f"pwm on CHxN {line['pad']}")


def complementary_pair(dut, lines):
    """(A, B, timer, channel, route, ways): A a channel's pad and B its complementary one on one timer, channel and
    route, or None."""
    ways = {line["pad"]: pads(dut, line["pin"]) for line in lines}
    for a in lines:
        for t, c, role, r in ways[a["pad"]]:
            if role != ROLE_CH:
                continue
            for b in lines:
                if b is not a and (t, c, ROLE_CHN, r) in ways[b["pad"]]:
                    return a, b, t, c, r, ways
    return None


def test_complementary(dut, oep_host, ws_run, record_property):
    from oep_client import core
    from oep_client.fixture import Gpio
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    has(dut, HAS_TIMER_OUTPUT, "CH32RVComplementaryPwm")
    found = complementary_pair(dut, lines)
    if found is None:
        pytest.skip("no two labelled lines are a CHx and its CHxN on one route: " + ", ".join(p["pad"] for p in lines))
    a, b, timer, channel, route, ways = found
    brk = next((line for line in lines if line not in (a, b) and (timer, 0, ROLE_BKIN, route) in ways[line["pad"]]),
               None)
    hi, lo, pa, pb = a["pad"], b["pad"], a["pin"], b["pin"]
    record_property("pair", f"{hi} TIM{timer} CH{channel}, {lo} CH{channel}N, route {route}, "
                            f"break {brk['pad'] if brk else 'none'}")
    both = [becomes(hi, freq_hz=20000, **WAVE), becomes(lo, freq_hz=20000, **WAVE)]
    off = [becomes(hi, level=0), becomes(lo, level=0)]
    conditions = [("rest", None, None, [level(hi, 0), level(lo, 0)], 0.01)]
    conditions += [(f"dead {ns} ns asked", f"comp {pa} {pb} 20000 128 {ns}", rb"COMP (\d) (\d+)", both, 0.01)
                   for ns in (500, 1000)]
    conditions.append(("stopped", "compoff", rb"COMPOFF", off, 0.01))
    try:
        replies = sweep(dut, ws_run, oep_host, [a, b], f"complementary {hi} {lo}", conditions, rate=10_000_000,
                        moving=2, quiet=[])
        comp = [m for m in replies if m.group(0).startswith(b"COMP ")]
        assert all(m.group(1) == b"1" for m in comp), "begin() refused the pair"
        sets = [int(m.group(2)) for m in comp]
        record_property("dead_set_ns", sets)
        # The dead time judged on its own section, against what the DUT says each request set (the field's steps);
        # the start (2 ms) left out: before it both lines rest low.
        for ns, got in zip((500, 1000), sets):
            conditions = [("rest", None, None, [level(hi, 0), level(lo, 0)], 0.005),
                          (f"dead {got} ns", f"comp {pa} {pb} 20000 128 {ns}", rb"COMP (\d) (\d+)",
                           [trim(dead_time(hi, lo, dead_min_s=(got - 100) * 1e-9, dead_max_s=(got + 100) * 1e-9),
                                 head_s=0.002)], 0.01),
                          ("stopped", "compoff", rb"COMPOFF", off, 0.005)]
            # T = the dead time's +-100 ns band; 50 MS/s is 5 / T, the least tests/README.ja.md allows. 100 MS/s
            # (10 / T) on two lines outran the host's reading under load and the probe dropped segments ([oep],
            # 2026-11-19: 25 MB/s against 4.9 MB/s read).
            sweep(dut, ws_run, oep_host, [a, b], f"dead time {got} ns {hi} {lo}", conditions, rate=50_000_000,
                  moving=2, quiet=[])
    finally:
        ask(dut, "compoff", rb"COMPOFF")
    if brk is None:
        record_property("break", "no labelled line is the timer's break input on this route")
        return
    host = oep_host.host
    gpio = Gpio(host)
    core.plan_apply(host, [(gpio.fn, 1, brk["channel"])])
    try:
        gpio.configure(brk["channel"], Gpio.OUTPUT_HIGH)
        running = [becomes(hi, freq_hz=20000, **WAVE)]
        conditions = [
            ("running", f"comp {pa} {pb} 20000 128 500", rb"COMP (\d) (\d+)", running, 0.01),
            ("break attached", f"brk {brk['pin']} 0", rb"BRK (\d)", [], 0.005),
            ("break", lambda: gpio.configure(brk["channel"], Gpio.OUTPUT_LOW), None,
             [becomes(hi, level=0, within_s=0.05), becomes(lo, level=0, within_s=0.05)], 0.01),
            ("released", lambda: gpio.configure(brk["channel"], Gpio.OUTPUT_HIGH), None,
             [level(hi, 0), level(lo, 0)], 0.005),
            ("latched", f"brkstate {brk['pin']}", rb"BRKSTATE (\d) (\d)", [level(hi, 0), level(lo, 0)], 0.005),
            ("resume", "resume", rb"RESUME (\d)", running, 0.01),
            ("stopped", "compoff", rb"COMPOFF", off, 0.005),
        ]
        replies = sweep(dut, ws_run, oep_host, [a, b], f"break {brk['pad']}", conditions, rate=10_000_000,
                        moving=2, quiet=[], gpio_taken=True)
        said = {m.group(0).split()[0].decode(): m.group(1) for m in replies if m.re.groups}
        state = next((m for m in replies if m.group(0).startswith(b"BRKSTATE")), None)
        if state is not None:
            record_property("break_pad_level_released", int(state.group(2)))
        assert said.get("BRK") == b"1", f"{brk['pad']}: attachBreak() refused it"
        assert said.get("BRKSTATE") == b"1", "the break was not latched"
        assert said.get("RESUME") == b"1", "resume() did not turn the outputs back on"
    finally:
        ask(dut, "compoff", rb"COMPOFF")
        gpio.configure(brk["channel"], Gpio.INPUT)
        core.plan_release(host, [gpio.fn])


ASYM_DEAD = (800, 300)     # ns before CHx turns on (OCxREF's rising edge), before CHxN turns on (its falling edge)


def test_asymmetric_dead_time(dut, oep_host, ws_run, record_property):
    """CH32RVComplementaryPwm::setDeadTime(rise, fall) on the first CHx / CHxN pair the probe labels: 800 ns before
    CHx turns on and 300 ns before CHxN does, then the other way round, each judged by WireSkein's dead_time with a
    limit each way (lo_to_hi: CHxN off to CHx on; hi_to_lo: CHx off to CHxN on), within 100 ns of what the DUT says it
    set (the longer the timer's dead time, the shorter its second one in that one's steps). Skips where the timer
    has no second dead time (setDeadTime() refuses unequal times: COMPA ... 0) or no pair is labelled."""
    from wireskein.runlog import becomes, dead_time, level, trim
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    has(dut, HAS_TIMER_OUTPUT, "CH32RVComplementaryPwm")
    found = complementary_pair(dut, lines)
    if found is None:
        pytest.skip("no two labelled lines are a CHx and its CHxN on one route: " + ", ".join(p["pad"] for p in lines))
    a, b, timer, channel, route, _ways = found
    hi, lo, pa, pb = a["pad"], b["pad"], a["pin"], b["pin"]
    record_property("pair", f"{hi} TIM{timer} CH{channel}, {lo} CH{channel}N, route {route}")
    off = [becomes(hi, level=0), becomes(lo, level=0)]
    m = ask(dut, f"compa {pa} {pb} 20000 128 {ASYM_DEAD[0]} {ASYM_DEAD[1]}", rb"COMPA (\d) (\d) (\d+) (\d+)")
    ask(dut, "compoff", rb"COMPOFF")
    if m.group(2) == b"0":
        pytest.skip(f"TIM{timer} has no second dead time (setDeadTime(rise, fall) refused unequal times)")
    sets = {}
    try:
        for rise, fall in (ASYM_DEAD, ASYM_DEAD[::-1]):
            command = f"compa {pa} {pb} 20000 128 {rise} {fall}"
            m = ask(dut, command, rb"COMPA (\d) (\d) (\d+) (\d+)")
            ask(dut, "compoff", rb"COMPOFF")
            longer, shorter = int(m.group(3)), int(m.group(4))
            got_rise, got_fall = (longer, shorter) if rise > fall else (shorter, longer)
            sets[f"{rise}/{fall}"] = (got_rise, got_fall)
            judge = dead_time(hi, lo, lo_to_hi_min_s=(got_rise - 100) * 1e-9, lo_to_hi_max_s=(got_rise + 100) * 1e-9,
                              hi_to_lo_min_s=(got_fall - 100) * 1e-9, hi_to_lo_max_s=(got_fall + 100) * 1e-9)
            conditions = [("rest", None, None, [level(hi, 0), level(lo, 0)], 0.005),
                          (f"rise {got_rise} ns fall {got_fall} ns", command, rb"COMPA (\d) (\d) (\d+) (\d+)",
                           [trim(judge, head_s=0.002)], 0.01),
                          ("stopped", "compoff", rb"COMPOFF", off, 0.005)]
            sweep(dut, ws_run, oep_host, [a, b], f"asymmetric dead time {rise}/{fall} ns {hi} {lo}", conditions,
                  rate=100_000_000, moving=2, quiet=[])
    finally:
        ask(dut, "compoff", rb"COMPOFF")
    record_property("dead_set_ns", json.dumps(sets))


def same_timer_pair(dut, lines):
    """(A, B, timer, route): two lines that are channels (CHx) of one timer and route, A's first way to a timer being
    that one (begin() takes the first it can), or None."""
    ways = {line["pad"]: pads(dut, line["pin"]) for line in lines}
    for a in lines:
        first = next(iter(ways[a["pad"]]), None)
        if not first or first[2] != ROLE_CH:
            continue
        t, c, _, r = first
        for b in lines:
            if b is not a and any(w[0] == t and w[2] == ROLE_CH and w[3] == r and w[1] != c for w in ways[b["pad"]]):
                return a, b, t, r
    return None


def test_pwm_timer(dut, oep_host, ws_run, record_property):
    """CH32RVPwmTimer: two channels of one timer at 20 kHz, 75 % and 25 %. Edge-aligned they rise together;
    center-aligned the 25 % one rises a quarter period after the 75 % one (both pulses centred on the same
    instant)."""
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    has(dut, HAS_TIMER_OUTPUT, "CH32RVPwmTimer")
    found = same_timer_pair(dut, lines)
    if found is None:
        pytest.skip("no two labelled lines are channels of one timer and route: " + ", ".join(p["pad"] for p in lines))
    a, b, timer, route = found
    A, B = a["pad"], b["pad"]
    record_property("pair", f"{A} {B} TIM{timer} route {route}")
    waves = [becomes(A, freq_hz=20000, duty=0.75, **WAVE), becomes(B, freq_hz=20000, duty=0.25, **WAVE)]
    off = [becomes(A, level=0), becomes(B, level=0)]
    conditions = [
        ("rest", None, None, [], 0.005),
        # the edges judged in a section of their own, after the reply: the first periods are the change's
        ("edge-aligned", f"pwmt {a['pin']} {b['pin']} 20000 0 768 256", rb"PWMT (\d)", waves, 0.01),
        ("edge-aligned, rises", None, None, [skew(A, B, delay_abs_s=0.2e-6, edge="rise")], 0.01),
        ("stopped", "pwmtoff", rb"PWMTOFF", off, 0.005),
        ("center-aligned", f"pwmt {a['pin']} {b['pin']} 20000 1 768 256", rb"PWMT (\d)", waves, 0.01),
        ("center-aligned, phase", None, None, [phase(A, B, phase_deg=90, freq_hz=20000)], 0.01),
        ("stopped again", "pwmtoff", rb"PWMTOFF", off, 0.005),
    ]
    try:
        # The probe's glitch filter, as in six_step: V407's PA1 showed three 1-sample (100 ns) pulses before the PWM
        # started, the DUT not driving it (2026-11-21, "3 pulses of neither state at the change"); a 20 kHz timer
        # output has no pulse under 25 ns to lose.
        replies = sweep(dut, ws_run, oep_host, [a, b], f"pwm timer {A} {B}", conditions, rate=10_000_000, moving=2,
                        quiet=[], glitch_filter_ns=25)
        assert all(m.group(1) == b"1" for m in replies if m.group(0).startswith(b"PWMT ")), "begin() refused"
    finally:
        ask(dut, "pwmtoff", rb"PWMTOFF")


def test_pwm_timers(dut, oep_host, ws_run, record_property):
    """CH32RVPwmTimer on every timer a labelled line reaches (begin()'s timer: TIM8 .. TIM12 too, which analogWrite()
    leaves to a pad's other ways), one line each: 20 kHz at 1/4 (a CHxN pad too), judged by WireSkein, then stopped
    (low)."""
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    has(dut, HAS_TIMER_OUTPUT, "CH32RVPwmTimer")
    chosen = {}   # timer -> (line, role)
    for line in lines:
        for timer, _channel, role, _route in pads(dut, line["pin"]):
            if role in (ROLE_CH, ROLE_CHN) and timer not in chosen:
                chosen[timer] = (line, role)
    if not chosen:
        pytest.skip("no labelled line is a timer channel's pad: " + ", ".join(p["pad"] for p in lines))
    record_property("timers", json.dumps({f"TIM{t}": f"{l['pad']}{'N' if r == ROLE_CHN else ''}"
                                          for t, (l, r) in sorted(chosen.items())}))
    refused = []
    for timer, (line, role) in sorted(chosen.items()):
        pad, pin = line["pad"], line["pin"]
        duty = 0.25   # a CHxN pad alone too: CCxNE without CCxE follows OCxREF (TIM1 / TIM8 on H417, 2026-11-23)
        conditions = [
            ("rest", None, None, [], 0.005),
            (f"TIM{timer} 20 kHz", f"pwmtt {pin} {timer} 20000 256", rb"PWMTT (\d) (\d+)",
             [becomes(pad, freq_hz=20000, duty=duty, **WAVE)], 0.01),
            ("stopped", "pwmtoff", rb"PWMTOFF", [becomes(pad, level=0)], 0.005),
        ]
        try:
            replies = sweep(dut, ws_run, oep_host, [line], f"pwm timer TIM{timer} {pad}", conditions,
                            rate=10_000_000, quiet=[], glitch_filter_ns=25)
            got = [m for m in replies if m.group(0).startswith(b"PWMTT ")]
            if not got or got[0].group(1) != b"1" or int(got[0].group(2)) != timer:
                refused.append(f"TIM{timer} on {pad}")
        finally:
            ask(dut, "pwmtoff", rb"PWMTOFF")
            ask(dut, f"input {pin}", rb"INPUT")
    assert not refused, "begin() refused: " + ", ".join(refused)


def test_phase_shift(dut, oep_host, ws_run, record_property):
    """CH32RVPhaseShift: two channels of one timer, 10 kHz squares, the second 90 degrees and then 270 degrees
    behind the first."""
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    has(dut, HAS_TIMER_OUTPUT, "CH32RVPhaseShift")
    found = same_timer_pair(dut, lines)
    if found is None:
        pytest.skip("no two labelled lines are channels of one timer and route: " + ", ".join(p["pad"] for p in lines))
    a, b, timer, route = found
    A, B = a["pad"], b["pad"]
    record_property("pair", f"{A} {B} TIM{timer} route {route}")
    # attach() restarts the outputs begin() started: a short pulse or two at the change
    squares = [becomes(A, freq_hz=10000, duty=0.5, irregular_max=3, **WAVE),
               becomes(B, freq_hz=10000, duty=0.5, irregular_max=3, **WAVE)]
    off = [becomes(A, level=0), becomes(B, level=0)]
    conditions = [("rest", None, None, [level(A, 0), level(B, 0)], 0.005)]
    for deg in (90, 270):
        conditions += [(f"{deg} degrees", f"phs {a['pin']} {b['pin']} 10000 {deg}", rb"PHS (\d)", squares, 0.01),
                       (f"{deg} degrees, phase", None, None, [phase(A, B, phase_deg=deg, freq_hz=10000)], 0.02),
                       (f"stopped after {deg}", "phsoff", rb"PHSOFF", off, 0.005)]
    try:
        replies = sweep(dut, ws_run, oep_host, [a, b], f"phase shift {A} {B}", conditions, rate=10_000_000,
                        moving=2, quiet=[], glitch_filter_ns=25)      # as pwm_timer
        assert all(m.group(1) == b"1" for m in replies if m.group(0).startswith(b"PHS ")), "begin() refused"
    finally:
        ask(dut, "phsoff", rb"PHSOFF")


def test_timer_sync(dut, oep_host, ws_run, record_property):
    """CH32RVPwmTimer.startWith(): two timers the chip joins by an internal trigger, 20 kHz 50 % each; started
    together, their rises stay together (WireSkein skew)."""
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    has(dut, HAS_TIMER_OUTPUT, "CH32RVPwmTimer.startWith")
    first = {line["pad"]: next(iter(pads(dut, line["pin"])), None) for line in lines}
    found = None
    for a in lines:
        for b in lines:
            wa, wb = first[a["pad"]], first[b["pad"]]
            if b is a or not wa or not wb or wa[2] != ROLE_CH or wb[2] != ROLE_CH or wa[0] == wb[0]:
                continue
            if int(ask(dut, f"itr {wb[0]} {wa[0]}", rb"ITR (-?\d+)").group(1)) >= 0:
                found = (a, b, wa[0], wb[0])
                break
        if found:
            break
    if found is None:
        pytest.skip("no two labelled lines are channels of two timers joined by an internal trigger")
    a, b, ta, tb = found
    A, B = a["pad"], b["pad"]
    record_property("pair", f"{A} TIM{ta} master, {B} TIM{tb} slave")
    waves = [becomes(A, freq_hz=20000, duty=0.5, irregular_max=3, **WAVE),
             becomes(B, freq_hz=20000, duty=0.5, irregular_max=3, **WAVE)]
    conditions = [
        ("rest", None, None, [], 0.005),
        ("started together", f"pwmsync {a['pin']} {b['pin']} 20000", rb"PWMSYNC (\d) (\d+) (\d+)", waves, 0.01),
        ("locked", None, None, [skew(A, B, delay_abs_s=0.2e-6, edge="rise")], 0.02),
        ("stopped", "pwmtoff", rb"PWMTOFF", [becomes(A, level=0), becomes(B, level=0)], 0.005),
    ]
    try:
        # 50 MS/s, 10 / T of the +-200 ns band: at 10 MS/s V006's 120-140 ns read as 200 ns, on the band's edge
        # (unchecked, 2026-11-21)
        replies = sweep(dut, ws_run, oep_host, [a, b], f"timer sync {A} {B}", conditions, rate=50_000_000, moving=2,
                        quiet=[])
        m = next(m for m in replies if m.group(0).startswith(b"PWMSYNC"))
        assert m.group(1) == b"1", "begin() or startWith() refused"
        assert (int(m.group(2)), int(m.group(3))) == (ta, tb), f"the DUT took TIM{m.group(2)} / TIM{m.group(3)}"
    finally:
        ask(dut, "pwmtoff", rb"PWMTOFF")


def test_timer_trigger(dut, oep_host, ws_run, record_property):
    """CH32RVPwmTimer.startOn(): the output waits, low, until the probe raises the timer's channel 1 or 2 pad, then
    runs (20 kHz 50 %)."""
    from oep_client import core
    from oep_client.fixture import Gpio
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    has(dut, HAS_TIMER_OUTPUT, "CH32RVPwmTimer.startOn")
    ways = {line["pad"]: pads(dut, line["pin"]) for line in lines}
    found = None
    for out in lines:
        w = next(iter(ways[out["pad"]]), None)
        if not w or w[2] != ROLE_CH:
            continue
        t, c, _, r = w
        trig = next((x for x in lines if x is not out and any(v[0] == t and v[1] in (1, 2) and v[1] != c and
                                                               v[2] == ROLE_CH and v[3] == r for v in ways[x["pad"]])),
                    None)
        if trig:
            found = (out, trig, t)
            break
    if found is None:
        pytest.skip("no labelled line is a timer output with another labelled line on its channel 1 or 2")
    out, trig, timer = found
    O, T = out["pad"], trig["pad"]
    record_property("lines", f"{O} out, {T} trigger, TIM{timer}")
    host = oep_host.host
    gpio = Gpio(host)
    core.plan_apply(host, [(gpio.fn, 1, trig["channel"])])
    try:
        gpio.configure(trig["channel"], Gpio.OUTPUT_LOW)
        conditions = [
            ("armed", f"pwmtrig {out['pin']} {trig['pin']} 20000", rb"PWMTRIG (\d)", [becomes(O, level=0)], 0.02),
            ("waiting", None, None, [level(O, 0)], 0.01),
            ("trigger", lambda: gpio.configure(trig["channel"], Gpio.OUTPUT_HIGH), None,
             # within the path's 0.3 s (WAVE): the probe raising the line is the host's action
             [becomes(O, freq_hz=20000, duty=0.5, **WAVE)], 0.01),
            ("stopped", "pwmtoff", rb"PWMTOFF", [becomes(O, level=0)], 0.005),
        ]
        replies = sweep(dut, ws_run, oep_host, [out, trig], f"timer trigger {O} by {T}", conditions,
                        rate=10_000_000, moving=2, quiet=[], gpio_taken=True)
        assert next(m for m in replies if m.group(0).startswith(b"PWMTRIG")).group(1) == b"1", "startOn() refused"
    finally:
        ask(dut, "pwmtoff", rb"PWMTOFF")
        gpio.configure(trig["channel"], Gpio.INPUT)
        core.plan_release(host, [gpio.fn])


def test_soft_pwm(dut, oep_host, ws_run, record_property):
    """SoftPWM (the library's API, one timer's interrupt): 64 / 255 and 191 / 255 on two plain lines, 60 Hz."""
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    has(dut, HAS_TICKER, "SoftPWM")
    if len(lines) < 2:
        pytest.skip("SoftPWM wants two <port>@<pad> lines")
    a, b = lines[0], lines[1]
    A, B = a["pad"], b["pad"]
    record_property("lines", f"{A} {B}")
    slow = dict(min_periods=10, within_s=0.3, duty_abs=0.01)
    conditions = [
        ("rest", None, None, [], 0.01),
        ("25 % and 75 %", f"spwm {a['pin']} 64 {b['pin']} 191", rb"SPWM (\d)",
         [becomes(A, freq_hz=60, duty=64 / 256, **slow), becomes(B, freq_hz=60, duty=191 / 256, **slow)], 0.6),
        ("stopped", "spwmoff", rb"SPWMOFF", [becomes(A, level=0), becomes(B, level=0)], 0.05),
    ]
    try:
        replies = sweep(dut, ws_run, oep_host, [a, b], f"soft pwm {A} {B}", conditions, rate=1_000_000, moving=2,
                        quiet=[])
        assert next(m for m in replies if m.group(0).startswith(b"SPWM ")).group(1) == b"1", "no free timer"
    finally:
        ask(dut, "spwmoff", rb"SPWMOFF")


def test_six_step(dut, oep_host, ws_run, record_property):
    """CH32RVSixStep on six labelled lines (CH1..CH3 and CH1N..CH3N of one advanced timer and route): in each step
    the PWM high side and the low side that is on as the table says, the third phase low."""
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    has(dut, HAS_TIMER_OUTPUT, "CH32RVSixStep")
    ways = {line["pad"]: pads(dut, line["pin"]) for line in lines}
    found = None
    for route_of in {(w[0], w[3]) for v in ways.values() for w in v if w[2] == ROLE_CH}:
        t, r = route_of
        hi = [next((line for line in lines if (t, c, ROLE_CH, r) in ways[line["pad"]]), None) for c in (1, 2, 3)]
        lo = [next((line for line in lines if (t, c, ROLE_CHN, r) in ways[line["pad"]]), None) for c in (1, 2, 3)]
        if all(hi) and all(lo):
            found = (hi, lo, t, r)
            break
    if found is None:
        pytest.skip("no six labelled lines are CH1..CH3 and CH1N..CH3N of one timer and route")
    hi, lo, timer, route = found
    record_property("bridge", f"TIM{timer} route {route}: " + " ".join(f"{h['pad']}/{l['pad']}" for h, l in zip(hi, lo)))
    pins = " ".join(f"{h['pin']} {l['pin']}" for h, l in zip(hi, lo))
    order = [x for pair in zip(hi, lo) for x in pair]
    pwm_of = [0, 0, 1, 1, 2, 2]
    low_of = [1, 2, 2, 0, 0, 1]
    conditions = [("begun, all off", f"six {pins} 20000 128", rb"SIX (\d)", [level(x["pad"], 0) for x in order], 0.005)]
    for n in range(6):
        want = []
        for k in range(3):
            if pwm_of[n] == k:
                want += [becomes(hi[k]["pad"], freq_hz=20000, duty=0.5, **WAVE), becomes(lo[k]["pad"], level=0)]
            elif low_of[n] == k:
                want += [becomes(hi[k]["pad"], level=0), becomes(lo[k]["pad"], level=1)]
            else:
                want += [becomes(hi[k]["pad"], level=0), becomes(lo[k]["pad"], level=0)]
        conditions.append((f"step {n}", f"sixstep {n}", rb"SIXSTEP (\d)", want, 0.01))
    conditions.append(("stopped", "sixoff", rb"SIXOFF", [becomes(x["pad"], level=0) for x in order], 0.005))
    try:
        # The probe's glitch filter: H417's six lines carried spikes under 20 ns that the DUT did not drive (PA7 at
        # begin()'s all off, PE13; a 10 MS/s sample caught some) - the 20 kHz steps are 25 us, and 50 MS/s over six
        # lines overran the probe's stream ([wireskein] 2026-11-21: filter at the capture, not in the verdict). 25 ns:
        # the only width a P4 / P4X has (oep-probe-arduino implementation-limits; 50 was refused, configure 0x13).
        replies = sweep(dut, ws_run, oep_host, order, f"six step TIM{timer}", conditions, rate=10_000_000, moving=6,
                        quiet=[], glitch_filter_ns=25)
        # SIXOFF carries no result
        assert all(m.group(1) == b"1" for m in replies if m.re.groups), "the DUT refused a command"
    finally:
        ask(dut, "sixoff", rb"SIXOFF")


def channel_line(dut, lines, prefer=None):
    """(line, its channel ways): the first labelled line that is a timer channel's pad, preferring one for which
    prefer(line, ways) is true; (None, None) when there is none."""
    plain = None
    for line in lines:
        ways = [w for w in pads(dut, line["pin"]) if w[2] == ROLE_CH]
        if not ways:
            continue
        if prefer is None or prefer(line, ways):
            return line, ways
        plain = plain or (line, ways)
    return plain or (None, None)


def test_one_pulse(dut, oep_host, ws_run):
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    has(dut, HAS_TIMER_OUTPUT, "CH32RVOnePulse")
    line, _ = channel_line(dut, lines)
    if line is None:
        pytest.skip("no labelled line is a timer channel's pad: " + ", ".join(p["pad"] for p in lines))
    pad, pin = line["pad"], line["pin"]
    one = lambda us: [pulses(pad, count=1, width_min_s=us * 0.98e-6 - 0.4e-6,   # noqa: E731
                             width_max_s=us * 1.02e-6 + 0.4e-6)]
    conditions = [("rest", None, None, [level(pad, 0)], 0.01),
                  ("50 us after 200 us", f"shot {pin} 200 50", rb"SHOT (\d)", one(50), 0.01),
                  ("1 ms after 100 us", f"shot {pin} 100 1000", rb"SHOT (\d)", one(1000), 0.01),
                  ("end", "shotoff", rb"SHOTOFF", [level(pad, 0)], 0.005)]
    try:
        replies = sweep(dut, ws_run, oep_host, with_neighbours(oep_host, case, line), f"one pulse {pad}", conditions,
                        rate=5_000_000)
        assert all(m.group(1) == b"1" for m in replies if m.group(0).startswith(b"SHOT ")), "fire() refused"
    finally:
        ask(dut, "shotoff", rb"SHOTOFF")
        ask(dut, f"input {pin}", rb"INPUT")


def test_output_compare(dut, oep_host, ws_run):
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    has(dut, HAS_TIMER_OUTPUT, "CH32RVOutputCompare")
    line, _ = channel_line(dut, lines)
    if line is None:
        pytest.skip("no labelled line is a timer channel's pad: " + ", ".join(p["pad"] for p in lines))
    pad, pin = line["pad"], line["pin"]
    square = lambda **k: [becomes(pad, freq_hz=500, duty=0.5, **WAVE, **k)]   # noqa: E731
    conditions = [("rest", None, None, [level(pad, 0)], 0.01),
                  ("toggle at 250 us", f"oc {pin} 1000 250 3", rb"OC (\d)", square(), 0.05),
                  ("toggle at 600 us", f"oc {pin} 1000 600 3", rb"OC (\d)", square(), 0.05),
                  ("force active", f"oc {pin} 1000 600 5", rb"OC (\d)", [becomes(pad, level=1)], 0.01),
                  ("force inactive", f"oc {pin} 1000 600 4", rb"OC (\d)", [becomes(pad, level=0)], 0.01),
                  ("end", "ocoff", rb"OCOFF", [level(pad, 0)], 0.005)]
    try:
        replies = sweep(dut, ws_run, oep_host, with_neighbours(oep_host, case, line), f"output compare {pad}",
                        conditions)
        assert all(m.group(1) == b"1" for m in replies if m.group(0).startswith(b"OC ")), "begin() / set() refused"
    finally:
        ask(dut, "ocoff", rb"OCOFF")
        ask(dut, f"input {pin}", rb"INPUT")


def probe_pwm(oep_host, line):
    from oep_client import core
    from oep_client.fixture import Pwm
    host = oep_host.host
    pwm = Pwm(host)
    core.plan_apply(host, pwm.assignments(line["channel"]))
    return pwm


def release_pwm(oep_host, pwm):
    from oep_client import core
    pwm.stop(0)
    core.plan_release(oep_host.host, [pwm.fn])


def test_edge_capture(dut, oep_host, record_property):
    from oep_client.fixture import Pwm
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    has(dut, HAS_EDGE_CAPTURE, "CH32RVInputCapture")
    # CH3 / CH4, or a pad off the default route, first: what CH32RVPulseCapture cannot reach.
    line, ways = channel_line(dut, lines, prefer=lambda line, ways: ways[0][1] in (3, 4)
                              or default_pwm(dut, line["pin"]) == (0, 0))
    if line is None:
        pytest.skip("no labelled line is a timer channel's pad: " + ", ".join(p["pad"] for p in lines))
    record_property("line", f"{line['pad']} " + " ".join(f"TIM{t} CH{c} route {r}" for t, c, _, r in ways))
    pin = line["pin"]
    pwm = probe_pwm(oep_host, line)
    try:
        made = pwm.start(0, 1000, round(0.25 * Pwm.FULL))
        period = 1e6 / made.hz
        high = period * made.duty / Pwm.FULL
        record_property("made", f"{made.hz:.3f} Hz {made.duty / Pwm.FULL:.4f}")
        for edge, name in ((3, "change"), (1, "rising"), (2, "falling")):
            assert ask(dut, f"icap {pin} {edge}", rb"ICAP (\d)").group(1) == b"1", f"begin() refused {line['pad']}"
            time.sleep(0.05)
            m = ask(dut, "icread", rb"EDGES (\d+) (\d+) (\d+) (-?\d+)((?: \d+)*)")
            ask(dut, "icoff", rb"ICOFF")
            n, tick, rising = int(m.group(1)), int(m.group(3)), int(m.group(4))
            gaps = [int(g) * 1e6 / tick for g in m.group(5).split()]
            record_property(f"{name}_gaps_us", gaps)
            assert n == 8, f"{name}: {n} edges queued in 50 ms of a 1 kHz signal"
            if edge == 3:
                # From a rising edge the high time comes next, from a falling one the low time.
                want = [high if (k % 2 == 0) == bool(rising) else period - high for k in range(len(gaps))]
            else:
                assert rising == (edge == 1), f"{name}: the first edge is {'rising' if rising else 'falling'}"
                want = [period] * len(gaps)
            for k, (got, w) in enumerate(zip(gaps, want)):
                assert abs(got - w) <= w * 0.01 + 1e6 / tick, f"{name}: gap {k} {got:.1f} us for {w:.1f}"
    finally:
        release_pwm(oep_host, pwm)
        ask(dut, "icoff", rb"ICOFF")


def test_pulse_counter(dut, oep_host, record_property):
    """CH32RVPulseCounter: the probe's PWM (20 kHz) on a channel 1 or 2 pad clocks the timer itself (external clock
    mode 1). Over 200 ms of the DUT's micros(), RISING and FALLING count the probe's frequency and CHANGE twice it,
    within 2 % (the DUT's clock may be HSI) and a count."""
    from oep_client.fixture import Pwm
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    has(dut, HAS_EDGE_CAPTURE, "CH32RVPulseCounter")
    line, ways = channel_line(dut, lines, prefer=lambda line, ways: ways[0][1] == 1)
    if line is None or not any(c in (1, 2) for _, c, _, _ in ways):
        pytest.skip("no labelled line is a channel 1 or 2 pad of a timer")
    record_property("line", f"{line['pad']} " + " ".join(f"TIM{t} CH{c} route {r}" for t, c, _, r in ways))
    pin = line["pin"]
    channel_one = any(c == 1 for _, c, _, _ in ways)
    pwm = probe_pwm(oep_host, line)
    try:
        made = pwm.start(0, 20000, round(0.5 * Pwm.FULL))
        record_property("made_hz", round(made.hz, 3))
        for edge, name, per in ((1, "rising", 1), (2, "falling", 1), (3, "change", 2)):
            if edge == 3 and not channel_one:
                continue
            m = ask(dut, f"pcount {pin} {edge} 200", rb"PCOUNT (\d) (\d+) (\d+)", timeout=5)
            assert m.group(1) == b"1", f"{name}: begin() refused {line['pad']}"
            n, us = int(m.group(2)), int(m.group(3))
            want = made.hz * per * us / 1e6
            record_property(f"{name}_count", n)
            assert abs(n - want) <= want * 0.02 + 1, f"{name}: {n} counts in {us} us, want {want:.0f}"
    finally:
        release_pwm(oep_host, pwm)


def test_pulse_counter_etr(dut, oep_host, record_property):
    """CH32RVPulseCounter on a timer's ETR (external clock mode 2): a labelled line that is a timer's ETR pad and no
    timer's channel 1 or 2 pad, the probe's PWM (20 kHz) on it. Over 200 ms of the DUT's micros(), RISING and FALLING
    count the probe's frequency within 2 % and a count."""
    from oep_client.fixture import Pwm
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    has(dut, HAS_EDGE_CAPTURE, "CH32RVPulseCounter")
    line = etr = None
    for candidate in lines:
        etr = pads(dut, candidate["pin"], roles=1 << ROLE_ETR)
        if etr and not any(w[2] == ROLE_CH and w[1] in (1, 2) for w in pads(dut, candidate["pin"])):
            line = candidate
            break
    if line is None:
        pytest.skip("no labelled line is a timer's ETR pad and no timer's channel 1 or 2 pad")
    record_property("line", f"{line['pad']} " + " ".join(f"TIM{t} ETR route {r}" for t, _, _, r in etr))
    pin = line["pin"]
    pwm = probe_pwm(oep_host, line)
    try:
        made = pwm.start(0, 20000, round(0.5 * Pwm.FULL))
        record_property("made_hz", round(made.hz, 3))
        for edge, name in ((1, "rising"), (2, "falling")):
            m = ask(dut, f"pcount {pin} {edge} 200", rb"PCOUNT (\d) (\d+) (\d+)", timeout=5)
            assert m.group(1) == b"1", f"{name}: begin() refused {line['pad']}"
            n, us = int(m.group(2)), int(m.group(3))
            want = made.hz * us / 1e6
            record_property(f"{name}_count", n)
            assert abs(n - want) <= want * 0.02 + 1, f"{name}: {n} counts in {us} us, want {want:.0f}"
        assert ask(dut, f"pcount {pin} 3 10", rb"PCOUNT (\d) \d+ \d+").group(1) == b"0", "CHANGE begun on an ETR pad"
    finally:
        release_pwm(oep_host, pwm)


PULSE_IN_LOOP_US = 3.0      # a turn of pulseIn()'s loop at each of the two edges (2026-11-20: within 1 us on X035,
                            # V205 and H417 where the DUT's rate was known)
PULSE_IN_READINGS = 5      # of each width, the median judged: an interrupt at an edge moves one reading by its length (V003's
                           # 1 ms tick: 6 us, 15 us with a monitor on SerialDMSeq; at 1 kHz up to 3 % of the readings)
PULSE_IN_SPAN_S = 6.0       # the DUT's rate over 6 s: its uncertainty (half the console round trips over it) about 0.8 % (2026-11-20)


def dut_stamp(dut):
    """(host time at the reply's midpoint, DUT micros(), the round trip in s)."""
    sent = time.monotonic()
    us = int(ask(dut, "now", rb"NOW (\d+)").group(1))
    back = time.monotonic()
    return (sent + back) / 2, us, back - sent


def test_timer_pulse_in(dut, oep_host, record_property):
    """timerPulseIn() (the opt-in capture; pulseIn() itself stays the software loop) against the probe's PWM.

    The DUT counts on its own clock (an internal oscillator: X035 ran 2.8 % fast, 2026-11-17), so the widths are
    judged against the DUT's timebase, measured here: its micros() against the host's clock over the test (at least
    2 s), each reading taken at the midpoint of its console round trip. What a width may be off by: the rate's
    uncertainty (half the two round trips over the span) times the width, plus 2 ticks (each edge latched to 1 us),
    plus 1 us for the pad's edges against the probe's."""
    from oep_client.fixture import Pwm
    case = settings(__file__)
    lines = labelled_lines(oep_host, case)
    ready(dut, case)
    line, ways = channel_line(dut, lines)
    if line is None:
        pytest.skip("no labelled line is a timer channel's pad: " + ", ".join(p["pad"] for p in lines))
    record_property("line", f"{line['pad']} " + " ".join(f"TIM{t} CH{c} route {r}" for t, c, _, r in ways))
    pwm = probe_pwm(oep_host, line)
    got = []
    try:
        h0, us0, rtt0 = dut_stamp(dut)
        for hz, duty in ((1000, 0.25), (10000, 0.5)):
            made = pwm.start(0, hz, round(duty * Pwm.FULL))
            high = 1e6 / made.hz * made.duty / Pwm.FULL
            for state, want in ((1, high), (0, 1e6 / made.hz - high)):
                width = int(ask(dut, f"tpulsein {line['pin']} {state} 100000", rb"TPULSEIN (\d+)").group(1))
                got.append((hz, state, want, width, made.hz))
        time.sleep(max(0.0, 2.0 - (time.monotonic() - h0)))
        h1, us1, rtt1 = dut_stamp(dut)
    finally:
        release_pwm(oep_host, pwm)
    span = h1 - h0
    rate = ((us1 - us0) & 0xFFFFFFFF) / 1e6 / span           # DUT seconds per host second
    rate_unc = (rtt0 + rtt1) / 2 / span
    record_property("dut_rate", f"{rate:.5f} +- {rate_unc:.5f} over {span:.2f} s")
    for hz, state, want, width, made_hz in got:
        expect = want * rate
        allowed = expect * rate_unc + 3.0
        record_property(f"{hz}_{state}", f"{width} us for {expect:.1f} (+- {allowed:.1f}; {want:.1f} on the probe's clock)")
        assert abs(width - expect) <= allowed, \
            f"timerPulseIn({state}) on {line['pad']}: {width} us for {expect:.1f} +- {allowed:.1f} " \
            f"({want:.1f} us at {made_hz:.1f} Hz on the probe's clock, the DUT's clock at {rate:.5f})"


def test_pulse_in(dut, oep_host, record_property):
    """pulseIn() and pulseInLong() (the software loop on micros(); no timer) against the probe's PWM on the first
    labelled line: the high and the low widths at 1 kHz 25 % (250 / 750 us) and 50 Hz 50 % (10 ms), each call's
    timeout 100 ms, and 0 for a timeout (the line held low, a high pulse looked for with a 20 ms timeout). Judged
    against the DUT's timebase as timerPulseIn() is (its micros() against the host's clock, over PULSE_IN_SPAN_S): off by the rate's
    uncertainty times the width, plus 2 ticks for the two micros() readings, plus PULSE_IN_LOOP_US for the loop's
    turn at each edge (a digitalRead() and a micros() between the edge and its reading). The median of
    PULSE_IN_READINGS is judged, the readings are in the report."""
    from oep_client.fixture import Pwm
    case = settings(__file__)
    line = first_line(oep_host, case)
    ready(dut, case)
    record_property("line", line["pad"])
    pwm = probe_pwm(oep_host, line)
    got = []
    try:
        h0, us0, rtt0 = dut_stamp(dut)
        for hz, duty in ((1000, 0.25), (50, 0.5)):
            made = pwm.start(0, hz, round(duty * Pwm.FULL))
            high = 1e6 / made.hz * made.duty / Pwm.FULL
            for state, want in ((1, high), (0, 1e6 / made.hz - high)):
                for long_ in (0, 1):
                    widths = [int(ask(dut, f"pulsein {line['pin']} {state} 100000 {long_}", rb"PULSEIN (\d+)").group(1))
                              for _ in range(PULSE_IN_READINGS)]
                    got.append((hz, state, long_, want, widths, made.hz))
        pwm.start(0, 1000, 0)
        timeouts = [int(ask(dut, f"pulsein {line['pin']} 1 20000 {long_}", rb"PULSEIN (\d+)").group(1))
                    for long_ in (0, 1)]
        time.sleep(max(0.0, PULSE_IN_SPAN_S - (time.monotonic() - h0)))
        h1, us1, rtt1 = dut_stamp(dut)
    finally:
        release_pwm(oep_host, pwm)
    span = h1 - h0
    rate = ((us1 - us0) & 0xFFFFFFFF) / 1e6 / span
    rate_unc = (rtt0 + rtt1) / 2 / span
    record_property("dut_rate", f"{rate:.5f} +- {rate_unc:.5f} over {span:.2f} s")
    record_property("timeouts", json.dumps(timeouts))
    wrong = [f"{'pulseInLong' if long_ else 'pulseIn'}(HIGH) with nothing on the line gave {t}, not 0"
             for long_, t in enumerate(timeouts) if t != 0]
    for hz, state, long_, want, widths, made_hz in got:
        name = "pulseInLong" if long_ else "pulseIn"
        width = sorted(widths)[len(widths) // 2]
        expect = want * rate
        allowed = expect * rate_unc + 2.0 + PULSE_IN_LOOP_US
        record_property(f"{name}_{hz}_{state}", f"{width} us for {expect:.1f} (+- {allowed:.1f}) of {widths}")
        if abs(width - expect) > allowed:
            wrong.append(f"{name}({state}) on {line['pad']}: {width} us (the median of {widths}) for {expect:.1f} +- {allowed:.1f} "
                         f"({want:.1f} us at {made_hz:.1f} Hz on the probe's clock)")
    assert not wrong, " | ".join(wrong)


def test_ticker(dut, oep_host, ws_run):
    case = settings(__file__)
    line = first_line(oep_host, case)
    ready(dut, case)
    has(dut, HAS_TICKER, "Ticker")
    pad, pin = line["pad"], line["pin"]
    toggle = lambda hz, **k: [becomes(pad, freq_hz=hz, duty=0.5, duty_abs=0.02, **WAVE, **k)]   # noqa: E731
    once = lambda us: [pulses(pad, count=1, width_min_s=us * 0.98e-6 - 20e-6,   # noqa: E731
                              width_max_s=us * 1.02e-6 + 20e-6)]
    conditions = [("rest", f"level {pin} 0", rb"LEVEL", [], 0.01),
                  ("attach_us 500", f"tick {pin} 500 0", rb"TICK (\d)", toggle(1000), 0.04),
                  ("attach_us 100", f"tick {pin} 100 0", rb"TICK (\d)", toggle(5000, irregular_max=2), 0.02),
                  ("detach", "tickoff", rb"TICKOFF", [], 0.005),
                  ("low", f"level {pin} 0", rb"LEVEL", [ends({pad: 0})], 0.005),
                  ("once_us 2000", f"tick {pin} 2000 1", rb"TICK (\d)", once(2000), 0.02)]
    try:
        replies = sweep(dut, ws_run, oep_host, with_neighbours(oep_host, case, line), f"ticker {pad}", conditions)
        assert all(m.group(1) == b"1" for m in replies if m.group(0).startswith(b"TICK ")), "no timer for the Ticker"
    finally:
        ask(dut, "tickoff", rb"TICKOFF")
        ask(dut, f"input {pin}", rb"INPUT")


def test_hw_timer(dut, oep_host, ws_run, record_property):
    case = settings(__file__)
    line = first_line(oep_host, case)
    ready(dut, case)
    has(dut, HAS_TICKER, "the timer API")
    pad, pin = line["pad"], line["pin"]
    conditions = [("rest", f"level {pin} 0", rb"LEVEL", [], 0.01),
                  ("alarm every 250 us", f"htimer {pin} 250 0", rb"HTIMER (\d) (\d+)",
                   [becomes(pad, freq_hz=2000, duty=0.5, duty_abs=0.02, **WAVE)], 0.03),
                  ("end", "htimeroff", rb"HTIMEROFF", [], 0.005),
                  ("low", f"level {pin} 0", rb"LEVEL", [ends({pad: 0})], 0.005),
                  ("one alarm at 1500 us", f"htimer {pin} 1500 1", rb"HTIMER (\d) (\d+)",
                   [pulses(pad, count=1, width_min_s=1500 * 0.98e-6 - 20e-6, width_max_s=1500 * 1.02e-6 + 20e-6)],
                   0.02)]
    try:
        replies = sweep(dut, ws_run, oep_host, with_neighbours(oep_host, case, line), f"timer API {pad}", conditions)
        said = [m for m in replies if m.group(0).startswith(b"HTIMER ")]
        assert all(m.group(1) == b"1" for m in said), "timerBegin() found no free timer"
        record_property("frequency", [int(m.group(2)) for m in said])
        assert all(int(m.group(2)) == 1000000 for m in said), "timerBegin(1000000) counts at another rate"
    finally:
        ask(dut, "htimeroff", rb"HTIMEROFF")
        ask(dut, f"input {pin}", rb"INPUT")
