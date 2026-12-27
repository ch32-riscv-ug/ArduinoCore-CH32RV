"""pioc: CH32RVPioc and <ch32rv_pioc.inc> on the bench - sketch_support/pioc (pioc.ino, bench_pulses.S).

test_pioc_pulses: the DUT loads bench_pulses into the PIOC with IO0 on the first PIOC IO0 pad the probe labels as a
plain line (`<port>@<pad>`, not a debug pad; skips without one), then for n = 1, 3, 8 sends command n: the program
answers 0x5A (cmd.out), the request is down once that is taken (done() false: SB_INT_REQ falls on the host's write
of cmd.out, not its read), d1 counts the commands, and IO0 shows exactly n pulses (WireSkein `pulses`), low at the
section's start and end; then once more with onDone() (the PIOC's interrupt): the callback runs once with 0x5A.
The pulse width follows the PIOC's clock (d0 = 40 turns of a 3-cycle loop: about 1.2 to
2.5 us at 48 to 100 MHz) and is recorded, not judged."""
import contextlib
import json
import pathlib
import sys
import time

import pexpect
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).parent))   # bench_lines.py, ws_capture.py are staged beside the test
from bench_lines import port_lines
import ws_capture

RATE = 4_000_000            # pulses of a microsecond or more: 4 / us
DELAY_TURNS = 40
COUNTS = (1, 3, 8)


def _pad(number):
    return f"P{'ABCDEFGHIJK'[(number >> 5) - 2]}{number & 31}"


def _expect(dut, wait, pattern, timeout=10.0):
    end = time.monotonic() + timeout
    while True:
        try:
            return dut.expect(pattern + rb"\r?\n", timeout=0.05)
        except pexpect.TIMEOUT:
            assert time.monotonic() < end, f"no {pattern!r}"
            wait(0.05)


def _ask(dut, wait, line, reply, timeout=10.0):
    dut.write(line)
    return _expect(dut, wait, reply, timeout)


def _ask_now(dut, line, reply, timeout=5.0):
    dut.write(line)
    return dut.expect(reply + rb"\r?\n", timeout=timeout)


def test_pioc_pulses(dut, ws_run, request, record_property):
    from wireskein.runlog import ends, pulses, starts
    target = json.loads(pathlib.Path(__file__).with_name("case.json").read_text())["target"]
    if not target.get("upload_port", "").startswith("oep://"):
        pytest.skip("needs the probe's lines and logic capture (an OEP port)")
    oep_host = request.getfixturevalue("oep_host")
    m = _ask_now(dut, "ppads", rb"PPADS((?: \d+)*)")
    pads = [_pad(int(n)) for n in m.group(1).split()]
    if not pads:
        pytest.skip("the part has no PIOC (PPADS empty)")
    debug = set(target.get("debug_pads") or [])
    lines = {line["pad"].upper(): line for line in port_lines(oep_host, target)
             if line["role"] is None and line["pad"] not in debug}
    io0 = next((lines[p] for p in pads if p in lines), None)
    if io0 is None:
        pytest.skip("the probe labels none of the PIOC's IO0 pads (" + ", ".join(pads) + ") as a plain line")
    record_property("io0", io0["pad"])
    assert _ask_now(dut, f"pbegin {io0['pin']}", rb"PBEGIN (\d)").group(1) == b"1", \
        f"CH32RVPioc.begin() refused IO0 on {io0['pad']}"
    got = {}

    def steps(wait):
        low = {io0["pad"]: 0}
        with ws_run.section(1, f"pioc IO0 {io0['pad']}"):
            for n in COUNTS:
                with ws_run.section(2, f"{n} pulses", expect=[pulses(io0["pad"], count=n), starts(low), ends(low)]):
                    wait(0.01)
                    command = f"pcmd {n} {DELAY_TURNS}"
                    ws_run.command(command)
                    m = _ask(dut, wait, command, rb"PCMD (-?\d+) (\d+) (\d)")
                    ws_run.reply(m.group(0).decode())
                    got[n] = (int(m.group(1)), int(m.group(2)), int(m.group(3)))
                    wait(0.01)

    try:
        ws_capture.stream(ws_run, oep_host, [io0], rate=RATE, steps=steps)
        m = _ask_now(dut, f"pirq 2 {DELAY_TURNS}", rb"PIRQ (-?\d+) (\d+) (\d+)")
        got["irq"] = tuple(int(x) for x in m.groups())
    finally:
        _ask_now(dut, "pend", rb"PEND")
    record_property("replies", json.dumps(got))
    want = {n: (0x5A, i + 1, 0) for i, n in enumerate(COUNTS)}
    want["irq"] = (0x5A, 1, len(COUNTS) + 1)
    assert got == want, f"cmd.out and d1 per command: {got}, want {want}"


WS_RATE = 40_000_000        # 25 ns: WS2812's bands are +-150 ns
WS_FRAMES = ((30, 0), (300, 101))     # (bytes, seed): 10 LEDs, then 100 LEDs (both the word-wise fetch and 16-bit count)


def test_pioc_ws2812(dut, ws_run, request, record_property):
    """The PiocWs2812 example's program (ws2812.S, a copy beside pioc.ino): IO0 on the first PIOC pad the probe
    labels as a plain line; n bytes (byte i = i * 37 + seed) loaded into the PIOC's SRAM at 0x400 by loadSram(),
    the timing worked out from clockHz() as the example does, one command: the frame on IO0 must be WS2812's
    (WireSkein `rgb_led` with the bytes: T0H, T1H, the bit period and the bytes themselves), low at the section's
    start and end, and the program answers 0."""
    from wireskein.runlog import ends, rgb_led, starts
    target = json.loads(pathlib.Path(__file__).with_name("case.json").read_text())["target"]
    if not target.get("upload_port", "").startswith("oep://"):
        pytest.skip("needs the probe's lines and logic capture (an OEP port)")
    oep_host = request.getfixturevalue("oep_host")
    m = _ask_now(dut, "ppads", rb"PPADS((?: \d+)*)")
    pads = [_pad(int(n)) for n in m.group(1).split()]
    if not pads:
        pytest.skip("the part has no PIOC (PPADS empty)")
    debug = set(target.get("debug_pads") or [])
    lines = {line["pad"].upper(): line for line in port_lines(oep_host, target)
             if line["role"] is None and line["pad"] not in debug}
    io0 = next((lines[p] for p in pads if p in lines), None)
    if io0 is None:
        pytest.skip("the probe labels none of the PIOC's IO0 pads (" + ", ".join(pads) + ") as a plain line")
    record_property("io0", io0["pad"])
    got = {}

    def steps(wait):
        low = {io0["pad"]: 0}
        with ws_run.section(1, f"pioc ws2812 IO0 {io0['pad']}"):
            for n, seed in WS_FRAMES:
                data = "".join(f"{(i * 37 + seed) & 0xFF:02x}" for i in range(n))
                with ws_run.section(2, f"{n} bytes", expect=[rgb_led(io0["pad"], data=data), starts(low), ends(low)]):
                    wait(0.01)
                    command = f"pws {io0['pin']} {n} {seed}"
                    ws_run.command(command)
                    m = _ask(dut, wait, command, rb"PWS (\d) (\d) (-?\d+) (\d+) (\d+) (\d+) (\d+)")
                    ws_run.reply(m.group(0).decode())
                    got[n] = [int(x) for x in m.groups()]
                    wait(0.01)

    try:
        ws_capture.stream(ws_run, oep_host, [io0], rate=WS_RATE, steps=steps)
    finally:
        _ask_now(dut, "pend", rb"PEND")
    record_property("replies", json.dumps(got))
    for n, (begun, loaded, status, h0, h1, lo, us) in got.items():
        assert (begun, loaded, status) == (1, 1, 0), f"{n} bytes: begun {begun}, loaded {loaded}, cmd.out {status}"


UART_RATE = 4_000_000       # 4 MS/s: 35 samples a bit at 115200, 4 at 1 Mbaud
UART_SENDS = ((40, 3, 9600), (60, 7, 115200), (60, 11, 1_000_000))   # (bytes, seed, baud)


def test_pioc_uart_tx(dut, ws_run, request, record_property):
    """The PiocUartTx example's program (uart_tx.S, a copy beside pioc.ino): IO0 on the first PIOC pad the probe
    labels as a plain line, begun once (before the capture) and left running; n bytes (byte i = i * 37 + seed), 24 at
    a time through the shared registers as the example sends them, the bit time worked out from clockHz() likewise, at 9600, 115200 and 1 Mbaud: WireSkein's `uart` at the rate the PIOC really
    makes (its clock over the bit's cycles, the sketch reports both) finds exactly those bytes, 8N1, no framing
    error, the line high at the section's start and end; the program answers 0."""
    from wireskein.runlog import ends, starts, uart
    target = json.loads(pathlib.Path(__file__).with_name("case.json").read_text())["target"]
    if not target.get("upload_port", "").startswith("oep://"):
        pytest.skip("needs the probe's lines and logic capture (an OEP port)")
    oep_host = request.getfixturevalue("oep_host")
    m = _ask_now(dut, "ppads", rb"PPADS((?: \d+)*)")
    pads = [_pad(int(n)) for n in m.group(1).split()]
    if not pads:
        pytest.skip("the part has no PIOC (PPADS empty)")
    debug = set(target.get("debug_pads") or [])
    lines = {line["pad"].upper(): line for line in port_lines(oep_host, target)
             if line["role"] is None and line["pad"] not in debug}
    io0 = next((lines[p] for p in pads if p in lines), None)
    if io0 is None:
        pytest.skip("the probe labels none of the PIOC's IO0 pads (" + ", ".join(pads) + ") as a plain line")
    record_property("io0", io0["pad"])
    # the rate each baud really gets: one probe run first (the sketch reports the clock and the bit's cycles)
    actual = {}
    for n, seed, baud in UART_SENDS:
        m = _ask_now(dut, f"puart {io0['pin']} 1 0 {baud}", rb"PUART (\d) (\d) (-?\d+) (\d+) (\d+)")
        actual[baud] = int(m.group(4)) / int(m.group(5))
    got = {}

    def steps(wait):
        high = {io0["pad"]: 1}
        with ws_run.section(1, f"pioc uart_tx IO0 {io0['pad']}"):
            for n, seed, baud in UART_SENDS:
                data = "".join(f"{(i * 37 + seed) & 0xFF:02x}" for i in range(n))
                with ws_run.section(2, f"{n} bytes at {baud}",
                                    expect=[uart(io0["pad"], actual[baud], data=data), starts(high), ends(high)]):
                    wait(0.01)
                    command = f"puart {io0['pin']} {n} {seed} {baud}"
                    ws_run.command(command)
                    m = _ask(dut, wait, command, rb"PUART (\d) (\d) (-?\d+) (\d+) (\d+)", timeout=5.0)
                    ws_run.reply(m.group(0).decode())
                    got[baud] = [int(x) for x in m.groups()]
                    wait(0.01)

    try:
        ws_capture.stream(ws_run, oep_host, [io0], rate=UART_RATE, steps=steps)
    finally:
        _ask_now(dut, "pend", rb"PEND")
    record_property("replies", json.dumps(got))
    for baud, (begun, loaded, status, hz, cycles) in got.items():
        assert (begun, loaded, status) == (1, 1, 0), f"{baud}: begun {begun}, loaded {loaded}, cmd.out {status}"


DMX_SLOTS = 30           # a packet's slots after the start code (two chunks of 24 with it)
DMX_PACKETS = 3


def test_pioc_dmx(dut, ws_run, request, record_property):
    """The PiocDmx example's program (dmx_tx.S, a copy beside pioc.ino): IO0 on the first PIOC pad the probe labels as a
    plain line, begun once and left running; three packets of the start code 0 and 30 slots (slot i = i * 37 + seed +
    the packet's number), each with its break and mark after break, 24 bytes at a time as the example sends them.
    WireSkein's dmx512 reads exactly those three packets (250 kbit/s, 8N2, a break before each), the line high at the
    section's start and end; the program answers 0. (The break's 92 us is the program's 23 bits; not measured.)"""
    from wireskein.runlog import ends, protocol, starts
    target = json.loads(pathlib.Path(__file__).with_name("case.json").read_text())["target"]
    if not target.get("upload_port", "").startswith("oep://"):
        pytest.skip("needs the probe's lines and logic capture (an OEP port)")
    oep_host = request.getfixturevalue("oep_host")
    m = _ask_now(dut, "ppads", rb"PPADS((?: \d+)*)")
    pads = [_pad(int(n)) for n in m.group(1).split()]
    if not pads:
        pytest.skip("the part has no PIOC (PPADS empty)")
    debug = set(target.get("debug_pads") or [])
    lines = {line["pad"].upper(): line for line in port_lines(oep_host, target)
             if line["role"] is None and line["pad"] not in debug}
    io0 = next((lines[p] for p in pads if p in lines), None)
    if io0 is None:
        pytest.skip("the probe labels none of the PIOC's IO0 pads (" + ", ".join(pads) + ") as a plain line")
    record_property("io0", io0["pad"])
    seed = 5
    m = _ask_now(dut, f"pdmx {io0['pin']} 1 0", rb"PDMX (\d) (-?\d+) (\d+) (\d+)")   # begun before the capture
    baud = int(m.group(3)) / int(m.group(4))
    record_property("baud", round(baud, 1))
    packets = [{"start_code": 0, "data": "".join(f"{(i * 37 + seed + k) & 0xFF:02x}" for i in range(DMX_SLOTS))}
               for k in range(DMX_PACKETS)]
    got = {}

    def steps(wait):
        high = {io0["pad"]: 1}
        with ws_run.section(1, f"pioc dmx_tx IO0 {io0['pad']}"):
            with ws_run.section(2, f"{DMX_PACKETS} packets of {DMX_SLOTS} slots",
                                expect=[protocol("dmx512", None, {"data": io0["pad"]}, messages=packets, baud=baud),
                                        starts(high), ends(high)]):
                wait(0.01)
                command = f"pdmx {io0['pin']} {DMX_SLOTS} {seed} {DMX_PACKETS}"
                ws_run.command(command)
                m = _ask(dut, wait, command, rb"PDMX (\d) (-?\d+) (\d+) (\d+)", timeout=5.0)
                ws_run.reply(m.group(0).decode())
                got["reply"] = [int(x) for x in m.groups()]
                wait(0.01)

    try:
        ws_capture.stream(ws_run, oep_host, [io0], rate=UART_RATE, steps=steps)
    finally:
        _ask_now(dut, "pend", rb"PEND")
    record_property("reply", json.dumps(got))
    begun, status = got["reply"][:2]
    assert (begun, status) == (1, 0), f"begun {begun}, cmd.out {status}"


NEC_RX_UNIT_HZ = 1_000_000 / 562.5      # the probe's spi-controller clocks one NEC unit (562.5 us) a bit on MOSI
NEC_RX_FRAMES = ((0x00, 0x45), (0x1234, 0x5A), None)    # (address, command); None: a repeat code


def _nec_rx_wave(frame):
    """What an IR receiver module puts out for `frame` (low while the carrier is on), one bit a unit, high around."""
    low, high = [0], [1]
    seq = high * 16 + low * 16
    if frame is None:
        seq += high * 4 + low
    else:
        address, command = frame
        a = [address & 0xFF, (~address & 0xFF) if address <= 0xFF else address >> 8, command, ~command & 0xFF]
        seq += high * 8
        for byte in a:
            for i in range(8):
                seq += low + high * (3 if byte >> i & 1 else 1)
        seq += low
    return seq + high * (-len(seq) % 8 + 16)          # whole bytes, then 9 ms high


def test_pioc_nec_rx(dut, request, record_property):
    """The PiocIrNecRx example's program (nec_rx.S, a copy beside pioc.ino): the probe's spi-controller, its MOSI on
    IO0's line (the first PIOC pad the probe labels as a plain line), clocks out what an IR receiver module puts out
    for an NEC frame - one bit a 562.5 us unit, low while the carrier would be on - while the PIOC waits with the ticks
    the example works out: a plain address (0x00, command 0x45) and an extended one (0x1234, 0x5A) each give
    cmd.out 0 and their 32 bits (the first bit lowest); a repeat code gives 1."""
    target = json.loads(pathlib.Path(__file__).with_name("case.json").read_text())["target"]
    if not target.get("upload_port", "").startswith("oep://"):
        pytest.skip("needs the probe's lines and its spi-controller (an OEP port)")
    oep_host = request.getfixturevalue("oep_host")
    from oep_client import core, host as oh
    from oep_client.fixture import SpiController, SpiItem, pack_wire_bits
    m = _ask_now(dut, "ppads", rb"PPADS((?: \d+)*)")
    pads = [_pad(int(n)) for n in m.group(1).split()]
    if not pads:
        pytest.skip("the part has no PIOC (PPADS empty)")
    debug = set(target.get("debug_pads") or [])
    lines = {line["pad"].upper(): line for line in port_lines(oep_host, target)
             if line["role"] is None and line["pad"] not in debug}
    io0 = next((lines[p] for p in pads if p in lines), None)
    if io0 is None:
        pytest.skip("the probe labels none of the PIOC's IO0 pads (" + ", ".join(pads) + ") as a plain line")
    others = [line for pad, line in lines.items() if pad != io0["pad"]][:3]
    if len(others) < 3:
        pytest.skip("the spi-controller's SCK, MISO and CS want three more plain lines")
    record_property("io0", io0["pad"])
    host = oep_host.host
    pattern = rb"PNECRX (\d) (\d+) (\d+)"
    assert _ask_now(dut, f"pnecrx {io0['pin']}", pattern).group(1) == b"1", "begin() refused nec_rx"
    spi = SpiController(host)
    try:
        core.plan_apply(host, spi.assignments(others[0]["channel"], io0["channel"], others[1]["channel"],
                                              others[2]["channel"]))
    except oh.Rejected:
        pytest.skip("the probe's spi-controller does not take MOSI on IO0's line")
    seen, wrong = {}, []
    try:
        hz = spi.configure(mode=0, bit_order=0, clock_hz=round(NEC_RX_UNIT_HZ))
        record_property("unit_us", round(1e6 / hz, 1))
        spi.transfer([SpiItem(tx=b"\xff" * 4)])              # MOSI high (idle) before the PIOC looks
        for frame in NEC_RX_FRAMES:
            name = "repeat" if frame is None else f"0x{frame[0]:x} 0x{frame[1]:02x}"
            m = _ask_now(dut, f"pnecrx {io0['pin']}", pattern)
            time.sleep(0.005)
            spi.transfer([SpiItem(tx=pack_wire_bits(_nec_rx_wave(frame)))])
            m = _ask_now(dut, "pnecget", rb"PNECGET (-?\d+) ([0-9a-f]{8})", timeout=5)
            status, bits = int(m.group(1)), int(m.group(2), 16)
            seen[name] = dict(status=status, bits=f"{bits:08x}")
            if frame is None:
                want = (1, None)
            else:
                address, command = frame
                second = (~address & 0xFF) if address <= 0xFF else address >> 8
                want = (0, (address & 0xFF) | second << 8 | command << 16 | (~command & 0xFF) << 24)
            if status != want[0] or (want[1] is not None and bits != want[1]):
                wrong.append(f"{name}: cmd.out {status}, bits {bits:08x}"
                             + ("" if want[1] is None else f" (want {want[1]:08x})"))
    finally:
        core.plan_release(host, [spi.fn])
        _ask_now(dut, "pend", rb"PEND")
    record_property("received", json.dumps(seen))
    assert not wrong, " | ".join(wrong)


ONEWIRE_RATE = 4_000_000     # 4 MS/s: 24 samples in the 6 us a 1 or a read slot is held low
ONEWIRE_SENDS = ("cc44", "ccbe", "33")          # Skip ROM + Convert T, Skip ROM + Read Scratchpad, Read ROM
ONEWIRE_READ = 2


def test_pioc_onewire(dut, ws_run, request, record_property):
    """The PiocOneWire example's program (onewire.S, a copy beside pioc.ino) on IO0's line (the first PIOC pad the
    probe labels as a plain line), with no device on it: the probe's GPIO pulls the line up as a 1-Wire bus's
    resistor would. Each section is one command: a reset, the bytes written, 2 read. WireSkein's `onewire`
    (standard speed) finds the reset with no presence pulse and exactly those bytes then ff ff (a read slot with
    nobody answering carries a 1), every slot and low within the standard's limits; the program answers 1 for the
    reset (no presence) and 0 for the write and the read, which give ff ff."""
    from oep_client import core
    from oep_client.fixture import Gpio
    from wireskein.runlog import onewire
    target = json.loads(pathlib.Path(__file__).with_name("case.json").read_text())["target"]
    if not target.get("upload_port", "").startswith("oep://"):
        pytest.skip("needs the probe's lines and logic capture (an OEP port)")
    oep_host = request.getfixturevalue("oep_host")
    m = _ask_now(dut, "ppads", rb"PPADS((?: \d+)*)")
    pads = [_pad(int(n)) for n in m.group(1).split()]
    if not pads:
        pytest.skip("the part has no PIOC (PPADS empty)")
    debug = set(target.get("debug_pads") or [])
    lines = {line["pad"].upper(): line for line in port_lines(oep_host, target)
             if line["role"] is None and line["pad"] not in debug}
    io0 = next((lines[p] for p in pads if p in lines), None)
    if io0 is None:
        pytest.skip("the probe labels none of the PIOC's IO0 pads (" + ", ".join(pads) + ") as a plain line")
    record_property("io0", io0["pad"])
    host = oep_host.host
    gpio = Gpio(host)
    core.plan_apply(host, [(gpio.fn, 1, io0["channel"])])
    pattern = rb"POW (\d) (-?\d+) (-?\d+) (-?\d+) ([0-9a-f]*)"
    got = {}
    try:
        gpio.configure(io0["channel"], Gpio.INPUT_PULLUP)
        _ask_now(dut, f"pow {io0['pin']} - 0", pattern)        # begun before the capture: the line let go

        def steps(wait):
            with ws_run.section(1, f"pioc onewire IO0 {io0['pad']}"):
                for sent in ONEWIRE_SENDS:
                    want = [onewire(io0["pad"], data=[sent + "ff" * ONEWIRE_READ], presence=False)]
                    with ws_run.section(2, f"reset, {sent}, read {ONEWIRE_READ}", expect=want):
                        wait(0.01)
                        command = f"pow {io0['pin']} {sent} {ONEWIRE_READ}"
                        ws_run.command(command)
                        m = _ask(dut, wait, command, pattern, timeout=5.0)
                        ws_run.reply(m.group(0).decode())
                        got[sent] = [int(x) for x in m.groups()[:4]] + [m.group(5).decode()]
                        wait(0.01)

        ws_capture.stream(ws_run, oep_host, [io0], rate=ONEWIRE_RATE, steps=steps)
    finally:
        gpio.configure(io0["channel"], Gpio.INPUT)
        core.plan_release(host, [gpio.fn])
        _ask_now(dut, "pend", rb"PEND")
    record_property("replies", json.dumps(got))
    for sent, (begun, reset, wrote, read, data) in got.items():
        assert (begun, reset, wrote, read, data) == (1, 1, 0, 0, "ff" * ONEWIRE_READ), \
            f"{sent}: begun {begun}, reset {reset} (1: no presence), write {wrote}, read {read} gave {data}"


SPI_RATE = 20_000_000        # 20 MS/s as the SPI contract: 10 samples in 1 MHz SCK's half period
SPI_SENDS = ((40, 5, 100_000), (60, 9, 1_000_000))   # (bytes, seed, SCK Hz)


def test_pioc_spi_tx(dut, ws_run, request, record_property):
    """The PiocSpiTx example's program (spi_tx.S, a copy beside pioc.ino): SCK on IO0 and MOSI on IO1, the first pair
    of PIOC pads (of one AF or remap value) the probe labels as plain lines, CS a third plain line as a GPIO; begun
    once (before the capture) and left running; n bytes (byte i = i * 37 + seed), 24 at a time as the example sends
    them, at 100 kHz and 1 MHz: WireSkein's `spi` (mode 0, MSB first) finds exactly those bytes within CS, SCK within
    10 % of what the program makes (its clock over 2 * (3 * turns + 6) cycles, the sketch reports both), SCK low and
    CS high at the section's start and end; the program answers 0."""
    from wireskein.runlog import ends, spi, starts
    target = json.loads(pathlib.Path(__file__).with_name("case.json").read_text())["target"]
    if not target.get("upload_port", "").startswith("oep://"):
        pytest.skip("needs the probe's lines and logic capture (an OEP port)")
    oep_host = request.getfixturevalue("oep_host")
    m = _ask_now(dut, "ppadsall", rb"PPADSALL((?: \d+:\d+:\d+)*)")
    pads = [tuple(int(x) for x in t.split(b":")) for t in m.group(1).split()]
    if not pads:
        pytest.skip("the part has no PIOC (PPADSALL empty)")
    debug = set(target.get("debug_pads") or [])
    lines = {line["pad"].upper(): line for line in port_lines(oep_host, target)
             if line["role"] is None and line["pad"] not in debug}
    pair = next(((lines[_pad(p0)], lines[_pad(p1)]) for r0, p0, v0 in pads for r1, p1, v1 in pads
                 if r0 == 0 and r1 == 1 and v0 == v1 and _pad(p0) in lines and _pad(p1) in lines), None)
    if pair is None:
        pytest.skip("the probe labels no IO0 and IO1 pads of one route as plain lines")
    sck, mosi = pair
    pioc_pads = {_pad(p) for _, p, _ in pads}
    cs = next((line for pad, line in lines.items() if pad not in pioc_pads), None)
    if cs is None:
        pytest.skip("no third plain line for CS")
    record_property("pads", f"SCK {sck['pad']} MOSI {mosi['pad']} CS {cs['pad']}")
    pattern = rb"PSPI (\d) (-?\d+) (\d+) (\d+)"
    # the SCK each rate really gets: one probe run first (the sketch reports the clock and the half period's turns)
    actual = {}
    for n, seed, hz in SPI_SENDS:
        m = _ask_now(dut, f"pspi {sck['pin']} {mosi['pin']} {cs['pin']} 1 0 {hz}", pattern)
        actual[hz] = int(m.group(3)) / (2 * (3 * int(m.group(4)) + 6))
    record_property("sck_hz", json.dumps(actual))
    got = {}

    def steps(wait):
        idle = {sck["pad"]: 0, cs["pad"]: 1}
        with ws_run.section(1, f"pioc spi_tx SCK {sck['pad']} MOSI {mosi['pad']} CS {cs['pad']}"):
            for n, seed, hz in SPI_SENDS:
                data = "".join(f"{(i * 37 + seed) & 0xFF:02x}" for i in range(n))
                want = [spi(sck["pad"], mosi=mosi["pad"], cs=cs["pad"], mode=0, mosi_bytes=data,
                            freq_hz=actual[hz]), starts(idle), ends(idle)]
                with ws_run.section(2, f"{n} bytes at {hz} Hz", expect=want):
                    wait(0.01)
                    command = f"pspi {sck['pin']} {mosi['pin']} {cs['pin']} {n} {seed} {hz}"
                    ws_run.command(command)
                    m = _ask(dut, wait, command, pattern, timeout=5.0)
                    ws_run.reply(m.group(0).decode())
                    got[hz] = [int(x) for x in m.groups()]
                    wait(0.01)

    try:
        ws_capture.stream(ws_run, oep_host, [cs, sck, mosi], rate=SPI_RATE, steps=steps)
    finally:
        _ask_now(dut, "pend", rb"PEND")
    record_property("replies", json.dumps(got))
    for hz, (begun, status, clock, turns) in got.items():
        assert (begun, status) == (1, 0), f"{hz}: begun {begun}, cmd.out {status}"


NEC_RATE = 4_000_000        # 4 MS/s: about 100 samples a carrier period
NEC_FRAMES = ((0x00, 0x45), (0x1234, 0x5A))     # (address, command): a plain and an extended address


def test_pioc_ir_nec(dut, ws_run, request, record_property):
    """The PiocIrNec example's program (ir_nec.S, a copy beside pioc.ino): IO0 on the first PIOC pad the probe labels
    as a plain line, begun once (before the capture) and left running; one frame per command as the example sends it
    (a plain address, then an extended one): WireSkein's `ir` (NEC, as an IR LED is driven) finds those frames with
    each command's inverse, the carrier within 5 % of what the PIOC makes (its clock over the period's cycles, the
    sketch reports both) and every mark and space within 10 % of NEC's; IO0 low at the section's start and end."""
    from wireskein.runlog import ends, ir, starts
    target = json.loads(pathlib.Path(__file__).with_name("case.json").read_text())["target"]
    if not target.get("upload_port", "").startswith("oep://"):
        pytest.skip("needs the probe's lines and logic capture (an OEP port)")
    oep_host = request.getfixturevalue("oep_host")
    m = _ask_now(dut, "ppads", rb"PPADS((?: \d+)*)")
    pads = [_pad(int(n)) for n in m.group(1).split()]
    if not pads:
        pytest.skip("the part has no PIOC (PPADS empty)")
    debug = set(target.get("debug_pads") or [])
    lines = {line["pad"].upper(): line for line in port_lines(oep_host, target)
             if line["role"] is None and line["pad"] not in debug}
    io0 = next((lines[p] for p in pads if p in lines), None)
    if io0 is None:
        pytest.skip("the probe labels none of the PIOC's IO0 pads (" + ", ".join(pads) + ") as a plain line")
    record_property("io0", io0["pad"])
    m = _ask_now(dut, f"pnec {io0['pin']} 0 0", rb"PNEC (\d) (-?\d+) (\d+) (\d+)")   # begun before the capture
    carrier = int(m.group(3)) / int(m.group(4))
    got = {}

    def steps(wait):
        low = {io0["pad"]: 0}
        with ws_run.section(1, f"pioc ir_nec IO0 {io0['pad']}"):
            for address, command in NEC_FRAMES:
                frames = [{"addr": address, "cmd": command}]
                with ws_run.section(2, f"NEC {address:#x} {command:#x}",
                                    expect=[ir(io0["pad"], frames=frames, carrier_hz=carrier), starts(low), ends(low)]):
                    wait(0.01)
                    line = f"pnec {io0['pin']} {address} {command}"
                    ws_run.command(line)
                    m = _ask(dut, wait, line, rb"PNEC (\d) (-?\d+) (\d+) (\d+)")
                    ws_run.reply(m.group(0).decode())
                    got[f"{address:#x}/{command:#x}"] = [int(x) for x in m.groups()]
                    wait(0.02)

    try:
        ws_capture.stream(ws_run, oep_host, [io0], rate=NEC_RATE, steps=steps)
    finally:
        _ask_now(dut, "pend", rb"PEND")
    record_property("replies", json.dumps(got))
    record_property("carrier_hz", round(carrier, 1))
    for name, (begun, status, hz, cycles) in got.items():
        assert (begun, status) == (1, 0), f"{name}: begun {begun}, cmd.out {status}"


PULSE_WAVES = ((1_000, 0.25), (10_000, 0.5), (40_000, 0.75))     # (Hz, duty) the probe drives
PULSE_PERIODS = 5


def test_pioc_pulse_in(dut, request, record_property):
    """The PiocPulseIn example's program (pulse_in.S, a copy beside pioc.ino): the probe's PWM fixture drives IO0's
    line (the first PIOC pad the probe labels as a plain line) at 1 kHz 25 %, 10 kHz 50 % and 40 kHz 75 %; the PIOC
    counts five periods' high and low in turns of 8 of its cycles. The median high and low, turned into time by the
    PIOC's clock, within 2 % (and 3 turns: the edges are seen within a turn) of what the probe says it made."""
    from oep_client import core
    from oep_client.fixture import Pwm
    target = json.loads(pathlib.Path(__file__).with_name("case.json").read_text())["target"]
    if not target.get("upload_port", "").startswith("oep://"):
        pytest.skip("needs the probe's lines and its PWM fixture (an OEP port)")
    oep_host = request.getfixturevalue("oep_host")
    m = _ask_now(dut, "ppads", rb"PPADS((?: \d+)*)")
    pads = [_pad(int(n)) for n in m.group(1).split()]
    if not pads:
        pytest.skip("the part has no PIOC (PPADS empty)")
    debug = set(target.get("debug_pads") or [])
    lines = {line["pad"].upper(): line for line in port_lines(oep_host, target)
             if line["role"] is None and line["pad"] not in debug}
    io0 = next((lines[p] for p in pads if p in lines), None)
    if io0 is None:
        pytest.skip("the probe labels none of the PIOC's IO0 pads (" + ", ".join(pads) + ") as a plain line")
    host = getattr(oep_host, "host", oep_host)
    try:
        pwm = Pwm(host)
    except LookupError:
        pytest.skip("the probe has no PWM fixture")
    record_property("io0", io0["pad"])
    seen, wrong = {}, []
    # the DUT's pad an input before the probe drives it: pulse_in.S makes IO0 one at its start
    assert _ask_now(dut, f"pin {io0['pin']} 0", rb"PIN (\d) (\d+)").group(1) == b"1", "begin() refused pulse_in"
    core.plan_apply(host, [(pwm.fn, 1, io0["channel"])])
    try:
        for hz, duty in PULSE_WAVES:
            made = pwm.start(1, hz, round(duty * 65535))
            real_hz, real_duty = made.hz, made.duty / 65535
            time.sleep(0.05)
            m = _ask_now(dut, f"pin {io0['pin']} {PULSE_PERIODS}", rb"PIN (\d) (\d+)((?: -?\d+:-?\d+)*)")
            clock = int(m.group(2))
            pairs = [tuple(int(x) for x in p.split(":")) for p in m.group(3).decode().split()]
            ok = [p for p in pairs if p[0] >= 0]
            name = f"{hz} Hz {duty:.0%}"
            if len(ok) < PULSE_PERIODS:
                wrong.append(f"{name}: {len(ok)} of {PULSE_PERIODS} periods measured")
                if not ok:
                    continue
            turn_ns = 8e9 / clock
            high = sorted(p[0] for p in ok)[len(ok) // 2] * turn_ns
            low = sorted(p[1] for p in ok)[len(ok) // 2] * turn_ns
            want_high = real_duty / real_hz * 1e9
            want_low = (1 - real_duty) / real_hz * 1e9
            seen[name] = dict(real_hz=round(real_hz, 2), real_duty=round(real_duty, 4), high_ns=round(high),
                              low_ns=round(low), want_high_ns=round(want_high), want_low_ns=round(want_low))
            for what, got, want in (("high", high, want_high), ("low", low, want_low)):
                if abs(got - want) > 0.02 * want + 3 * turn_ns:
                    wrong.append(f"{name}: {what} {got:.0f} ns, the probe made {want:.0f} ns")
    finally:
        pwm.stop(1)
        core.plan_release(host, [pwm.fn])
        _ask_now(dut, "pend", rb"PEND")
    record_property("pulses", json.dumps(seen))
    assert not wrong, " | ".join(wrong)


RX_SENDS = ((9600, 3), (115200, 5), (1_000_000, 9))     # (baud, seed): 24 bytes each


def test_pioc_uart_rx(dut, request, record_property):
    """The PiocUartRx example's program (uart_rx.S, a copy beside pioc.ino): the probe's UART fixture, its TX planned
    on IO0's line (the first PIOC pad the probe labels as a plain line), sends 24 bytes (i * 37 + seed) at 9600,
    115200 and 1 Mbaud while the PIOC waits for them with the waits the example works out: all 24 taken, the same
    bytes, the program answering 0."""
    target = json.loads(pathlib.Path(__file__).with_name("case.json").read_text())["target"]
    if not target.get("upload_port", "").startswith("oep://"):
        pytest.skip("needs the probe's lines and its UART fixture (an OEP port)")
    oep_host = request.getfixturevalue("oep_host")
    from oep_client import core, fixture, host as oh, registry
    m = _ask_now(dut, "ppads", rb"PPADS((?: \d+)*)")
    pads = [_pad(int(n)) for n in m.group(1).split()]
    if not pads:
        pytest.skip("the part has no PIOC (PPADS empty)")
    debug = set(target.get("debug_pads") or [])
    lines = {line["pad"].upper(): line for line in port_lines(oep_host, target)
             if line["role"] is None and line["pad"] not in debug}
    io0 = next((lines[p] for p in pads if p in lines), None)
    if io0 is None:
        pytest.skip("the probe labels none of the PIOC's IO0 pads (" + ", ".join(pads) + ") as a plain line")
    record_property("io0", io0["pad"])
    host = oep_host.host
    # the DUT's pad an input before the probe drives it
    assert _ask_now(dut, f"prx {io0['pin']} 1 9600", rb"PRX (\d) (\d+) (\d+)").group(1) == b"1", "begin() refused uart_rx"
    TX = registry.FIXTURE_UART.enum["role"]["tx"]
    io = fn = None
    for candidate in core.find_all(host, "oep.fixture.uart"):
        try:
            core.plan_apply(host, [(candidate, TX, io0["channel"])])
        except oh.Rejected:
            continue
        io, fn = fixture.FixtureUartIO(host, candidate), candidate
        break
    if io is None:
        pytest.skip("no oep.fixture.uart on the probe takes TX on IO0's line")
    seen, wrong = {}, []
    try:
        for baud, seed in RX_SENDS:
            data = bytes((i * 37 + seed) & 0xFF for i in range(24))
            probe_baud = io.configure(baud)
            time.sleep(0.01)
            m = _ask_now(dut, f"prx {io0['pin']} 24 {baud}", rb"PRX (\d) (\d+) (\d+)")
            time.sleep(0.005)
            io.write(data)
            m = _ask_now(dut, "prxget", rb"PRXGET (-?\d+) (\d+) ([0-9a-f]*)", timeout=5)
            status, got, hexed = int(m.group(1)), int(m.group(2)), m.group(3).decode()
            seen[baud] = dict(probe_baud=probe_baud, status=status, got=got, data=hexed)
            if (status, got, hexed) != (0, 24, data.hex()):
                wrong.append(f"{baud}: cmd.out {status}, {got} of 24 bytes, {hexed} (sent {data.hex()})")
    finally:
        core.plan_release(host, [fn])
        _ask_now(dut, "pend", rb"PEND")
    record_property("received", json.dumps(seen))
    assert not wrong, " | ".join(wrong)


def _io0_line(dut, target, oep_host):
    """The first PIOC IO0 pad the probe labels as a plain line, and the other plain lines."""
    m = _ask_now(dut, "ppads", rb"PPADS((?: \d+)*)")
    pads = [_pad(int(n)) for n in m.group(1).split()]
    if not pads:
        pytest.skip("the part has no PIOC (PPADS empty)")
    debug = set(target.get("debug_pads") or [])
    lines = {line["pad"].upper(): line for line in port_lines(oep_host, target)
             if line["role"] is None and line["pad"] not in debug}
    io0 = next((lines[p] for p in pads if p in lines), None)
    if io0 is None:
        pytest.skip("the probe labels none of the PIOC's IO0 pads (" + ", ".join(pads) + ") as a plain line")
    return io0, [line for pad, line in lines.items() if pad != io0["pad"]]


def _oep(request, what):
    target = json.loads(pathlib.Path(__file__).with_name("case.json").read_text())["target"]
    if not target.get("upload_port", "").startswith("oep://"):
        pytest.skip(f"needs the probe's lines and {what} (an OEP port)")
    return target, request.getfixturevalue("oep_host")


@contextlib.contextmanager
def _wave_on(dut, oep_host, io0, others, record_property):
    """The probe's spi-controller with its MOSI on IO0's line. play(levels, hz) puts the levels out, one a bit, with
    the line high before and after, and gives the rate they go out at; None when the probe cannot go that fast.

    pulse_in.S measures a first wave: it picks the SCK line (one beside IO0's leaks its edges into it) and tells how
    much longer than the clock's period the probe's bits are, which play() makes up for."""
    from oep_client import core, host as oh
    from oep_client.fixture import SpiController, SpiItem, pack_wire_bits
    if len(others) < 3:
        pytest.skip("the spi-controller's SCK, MISO and CS want three more plain lines")
    host = oep_host.host
    spi = SpiController(host)

    def put(levels, hz):
        got = spi.configure(mode=0, bit_order=0, clock_hz=round(hz))
        levels = [1] * 16 + list(levels)
        spi.transfer([SpiItem(tx=pack_wire_bits(levels + [1] * (-len(levels) % 8 + 16)))])
        return got

    seen = {}
    try:
        for k in range(min(4, len(others))):
            sck, miso, cs = (others[(k + i) % len(others)] for i in range(3))
            try:
                core.plan_apply(host, spi.assignments(sck["channel"], io0["channel"], miso["channel"],
                                                      cs["channel"]))
            except oh.Rejected:
                pytest.skip("the probe's spi-controller does not take MOSI on IO0's line")
            put([], 200_000)                                 # the line high before the PIOC looks
            dut.write(f"pin {io0['pin']} 1")
            time.sleep(0.02)
            hz = put(([0] * 3 + [1] * 3) * 8, 200_000)
            m = dut.expect(rb"PIN (\d) (\d+) (-?\d+):(-?\d+)\r?\n", timeout=10)
            high, low = (int(m.group(i)) * 8 / int(m.group(2)) / 3 for i in (3, 4))      # seconds a level
            seen[sck["pad"]] = [round(high * 1e6, 3), round(low * 1e6, 3)]
            if min(high, low) > 0.9 / hz and abs(high - low) < 0.05 / hz:
                break
            core.plan_release(host, [spi.fn])
        else:
            pytest.fail(f"no line of the probe's carries SCK beside a clean MOSI: us a level (high, low) {seen}")
        extra = max(0.0, (high + low) / 2 - 1 / hz)

        def play(levels, hz):
            ask = 1 / (1 / hz - extra) if 1 / hz > extra else float("inf")
            if ask > (spi.max_clock_hz or float("inf")):
                return None
            return 1 / (1 / put(levels, ask) + extra)

        yield play
    finally:
        record_property("wave_us_a_level", json.dumps(seen))
        core.plan_release(host, [spi.fn])


DHT_UNIT_HZ = 100_000        # 10 us a level
DHT_RATE = 1_000_000
DHT_START_MS = (2, 20)       # a DHT22's start pulse and a DHT11's
DHT_READS = ("0292010d", "028c8069", "2b001a05")    # 65.8 % 26.9 C; 65.2 % -10.5 C; a DHT11's 43 % 26.5 C


def _dht_wave(data):
    """A sensor's answer: 80 us low, 80 high, then 50 low and 30 or 70 high a bit, 50 low at the end."""
    seq = [0] * 8 + [1] * 8
    for byte in data:
        for i in range(7, -1, -1):
            seq += [0] * 5 + [1] * (7 if byte >> i & 1 else 3)
    return seq + [0] * 5


def test_pioc_dht_start(dut, ws_run, request, record_property):
    """The PiocDht example's program (dht.S, a copy beside pioc.ino) on IO0's line with no sensor on it: the probe's
    GPIO pulls the line up as the sensor's resistor would. Each command makes one low pulse as long as asked (2 ms
    for a DHT22, 20 ms for a DHT11, up to 10 % over) and lets the line go; nobody answers, so waitDone() times out."""
    from oep_client import core
    from oep_client.fixture import Gpio
    from wireskein.runlog import ends, pulses, starts
    target, oep_host = _oep(request, "logic capture")
    io0, _ = _io0_line(dut, target, oep_host)
    record_property("io0", io0["pad"])
    host = oep_host.host
    gpio = Gpio(host)
    core.plan_apply(host, [(gpio.fn, 1, io0["channel"])])
    got = {}
    try:
        gpio.configure(io0["channel"], Gpio.INPUT_PULLUP)
        # begun before the capture, the line let go
        _ask_now(dut, f"pdht {io0['pin']} 1", rb"PDHT (\d)")
        _ask_now(dut, "pdhtget 20", rb"PDHTGET (-?\d+) ([0-9a-f]{10})")

        def steps(wait):
            high = {io0["pad"]: 1}
            with ws_run.section(1, f"pioc dht IO0 {io0['pad']}"):
                for ms in DHT_START_MS:
                    want = [pulses(io0["pad"], count=1, width_min_s=ms * 0.98e-3, width_max_s=ms * 1.1e-3, level=0),
                            starts(high), ends(high)]
                    with ws_run.section(2, f"start pulse {ms} ms", expect=want):
                        wait(0.01)
                        command = f"pdht {io0['pin']} {ms}"
                        ws_run.command(command)
                        m = _ask(dut, wait, command, rb"PDHT (\d)")
                        ws_run.reply(m.group(0).decode())
                        wait(0.04)
                    m = _ask(dut, wait, "pdhtget 1", rb"PDHTGET (-?\d+) ([0-9a-f]{10})")
                    got[ms] = int(m.group(1))
                    wait(0.01)

        ws_capture.stream(ws_run, oep_host, [io0], rate=DHT_RATE, steps=steps)
    finally:
        gpio.configure(io0["channel"], Gpio.INPUT)
        core.plan_release(host, [gpio.fn])
        _ask_now(dut, "pend", rb"PEND")
    record_property("answers", json.dumps(got))
    assert all(v == -1 for v in got.values()), f"cmd.out {got} with nobody on the line (-1: still waiting)"


def test_pioc_dht_read(dut, request, record_property):
    """The PiocDht example's program taking a sensor's answer: the probe's spi-controller plays it on IO0's line, one
    level every 10 us - the 80 us low and high, 40 bits of 50 us low and 30 or 70 us high - and the program gives the
    five bytes and 0; an answer that stops after 16 bits gives 1. Then the next command's start pulse pulls the
    line low again."""
    from oep_client import core
    from oep_client.fixture import Gpio
    target, oep_host = _oep(request, "its spi-controller")
    io0, others = _io0_line(dut, target, oep_host)
    record_property("io0", io0["pad"])
    arm, get = f"pdht {io0['pin']} 0", rb"PDHTGET (-?\d+) ([0-9a-f]{10})"
    seen, wrong = {}, []
    try:
        with _wave_on(dut, oep_host, io0, others, record_property) as play:
            for text in (*DHT_READS, "short"):
                data = bytes.fromhex(DHT_READS[0] if text == "short" else text)
                data += bytes([sum(data) & 0xFF])
                wave = _dht_wave(data)
                if text == "short":
                    wave = _dht_wave(data[:2]) + [1] * 40       # then high for over 200 us
                assert _ask_now(dut, arm, rb"PDHT (\d)").group(1) == b"1", "begin() refused dht"
                time.sleep(0.005)
                hz = play(wave, DHT_UNIT_HZ)
                m = _ask_now(dut, "pdhtget 200", get)
                status, got = int(m.group(1)), m.group(2).decode()
                seen[text] = dict(status=status, data=got, unit_us=round(1e6 / hz, 2))
                if (status != 1) if text == "short" else (status, got) != (0, data.hex()):
                    wrong.append(f"{text}: cmd.out {status}, {got}")
        # the program still running: its next start pulse pulls the line low again
        host = oep_host.host
        gpio = Gpio(host)
        core.plan_apply(host, [(gpio.fn, 1, io0["channel"])])
        try:
            gpio.configure(io0["channel"], Gpio.INPUT_PULLUP)
            before = gpio.read([io0["channel"]])[0]
            _ask_now(dut, f"pdht {io0['pin']} 200", rb"PDHT (\d)")
            during = gpio.read([io0["channel"]])[0]
            _ask_now(dut, "pdhtget 250", get)
            after = gpio.read([io0["channel"]])[0]
        finally:
            gpio.configure(io0["channel"], Gpio.INPUT)
            core.plan_release(host, [gpio.fn])
        seen["next start pulse"] = [before, during, after]
        if [before, during, after] != [1, 0, 1]:
            wrong.append(f"the next start pulse: the line {before}, {during}, {after} before, in and after it")
    finally:
        _ask_now(dut, "pend", rb"PEND")
    record_property("received", json.dumps(seen))
    assert not wrong, " | ".join(wrong)


DSHOT_RATE = 20_000_000      # 50 ns: 12 samples in DShot600's shortest pulse
DSHOT_KBITS = (150, 300, 600)
DSHOT_THROTTLES = (0, 48, 1046, 1365)
DSHOT_GROUPS = (0x19, 0x1B, 0x12, 0x13, 0x1D, 0x15, 0x16, 0x17, 0x1A, 0x09, 0x0A, 0x0B, 0x1E, 0x0D, 0x0E, 0x0F)


def _dshot_frame(throttle, upside_down):
    v = throttle << 1
    total = v ^ v >> 4 ^ v >> 8
    return v << 4 | (~total if upside_down else total) & 0xF


def test_pioc_dshot_tx(dut, ws_run, request, record_property):
    """The PiocDshot example's program (dshot.S, a copy beside pioc.ino) sending: throttles at DShot150, 300 and 600.
    Plain DShot (command 1): WireSkein's `rgb_led` with DShot's own times (a 0 high 3/8 of a bit, a 1 3/4, within
    1/12 of a bit) finds the frame's two bytes, the line low around it, and the program answers 0. Bidirectional
    (command 2): 16 low pulses of those lengths, the line high around them, and the program answers 1 (nobody
    answers) within its limit."""
    from oep_client import core
    from oep_client.fixture import Gpio
    from wireskein.runlog import ends, pulses, rgb_led, starts
    target, oep_host = _oep(request, "logic capture")
    io0, _ = _io0_line(dut, target, oep_host)
    record_property("io0", io0["pad"])
    pattern = rb"PDSHOT (\d) (-?\d+) (\d+) (\d+) (\d+)"
    got, wrong = {}, []
    host = oep_host.host
    gpio = Gpio(host)
    core.plan_apply(host, [(gpio.fn, 1, io0["channel"])])

    def steps(wait):
        with ws_run.section(1, f"pioc dshot IO0 {io0['pad']}"):
            for upside_down in (False, True):
                around = {io0["pad"]: int(upside_down)}
                command = f"pdshot {io0['pin']} {1 + upside_down} {{:04x}} {{}} 1"
                _ask(dut, wait, command.format(0, 300), pattern)      # the line at its rest from here on
                for kbits in DSHOT_KBITS:
                    bit = 1e-3 / kbits
                    t0, t1, slack = bit * 3 / 8, bit * 3 / 4, bit / 12
                    for throttle in DSHOT_THROTTLES:
                        frame = _dshot_frame(throttle, upside_down)
                        if upside_down:
                            want = [pulses(io0["pad"], count=16, width_min_s=t0 - slack, width_max_s=t1 + slack,
                                           level=0)]
                        else:
                            want = [rgb_led(io0["pad"], data=f"{frame:04x}", t0h_min_s=t0 - slack,
                                            t0h_max_s=t0 + slack, t1h_min_s=t1 - slack, t1h_max_s=t1 + slack,
                                            period_min_s=bit - slack, period_max_s=bit + slack, reset_min_s=2 * bit,
                                            latch_safe_s=None)]
                        name = f"{'bidirectional ' if upside_down else ''}DShot{kbits} throttle {throttle}"
                        with ws_run.section(2, name, expect=want + [starts(around), ends(around)]):
                            wait(0.005)
                            line = command.format(frame, kbits)
                            ws_run.command(line)
                            m = _ask(dut, wait, line, pattern)
                            ws_run.reply(m.group(0).decode())
                            got[name] = [int(x) for x in m.groups()]
                            wait(0.005)
                        if got[name][:2] != [1, int(upside_down)]:
                            wrong.append(f"{name}: begun {got[name][0]}, cmd.out {got[name][1]}")

    try:
        gpio.configure(io0["channel"], Gpio.INPUT_PULLUP)     # the line's own, between a frame and the next
        ws_capture.stream(ws_run, oep_host, [io0], rate=DSHOT_RATE, steps=steps)
    finally:
        gpio.configure(io0["channel"], Gpio.INPUT)
        core.plan_release(host, [gpio.fn])
        _ask_now(dut, "pend", rb"PEND")
    record_property("replies", json.dumps(got))
    assert not wrong, " | ".join(wrong)


def test_pioc_dshot_answer(dut, request, record_property):
    """The PiocDshot example's program taking an ESC's answer: the probe's spi-controller plays it on IO0's line, one
    level a bit at 5/4 of the rate, DShot150 up to the fastest the probe plays, and at 4 % off either way for
    DShot300: the line falls, then the 20 bits as changes of level. The program answers 0 and gives those 20 bits. The
    probe's bits stop for a microsecond or more now and then, half a bit here: an answer is played up to three times,
    the ones read wrong recorded."""
    target, oep_host = _oep(request, "its spi-controller")
    io0, others = _io0_line(dut, target, oep_host)
    record_property("io0", io0["pad"])
    pattern, get = rb"PDSHOT (\d) (-?\d+) (\d+) (\d+) (\d+)", rb"PDSHOTGET (-?\d+) ([0-9a-f]{5})"

    def bits_of(value):
        v = value << 4 | ~(value ^ value >> 4 ^ value >> 8) & 0xF
        return sum(DSHOT_GROUPS[v >> 4 * i & 0xF] << 5 * i for i in range(4))

    def wave(bits):
        level, seq = 0, [0]
        for i in range(19, -1, -1):
            level ^= bits >> i & 1
            seq.append(level)
        return seq

    seen, wrong = {}, []
    try:
        with _wave_on(dut, oep_host, io0, others, record_property) as play:
            for kbits, off in ((150, 1.0), (300, 1.0), (300, 0.96), (300, 1.04), (440, 1.0), (600, 1.0)):
                for value in (0xFFF, 0x000, 0x5A3, 0xE71):
                    bits = bits_of(value)
                    name, off_by = f"{kbits} x{off} {value:03x}", []
                    for _ in range(3):
                        begun = _ask_now(dut, f"pdshot {io0['pin']} 3 0 {kbits} 0", pattern).group(1)
                        assert begun == b"1", "begin() refused dshot"
                        time.sleep(0.005)
                        hz = play(wave(bits), kbits * 1250 * off)
                        if hz is None:
                            break
                        m = _ask_now(dut, "pdshotget", get)
                        status, got = int(m.group(1)), int(m.group(2), 16)
                        if (status, got) == (0, bits):
                            break
                        off_by.append(f"cmd.out {status}, {got:05x}")
                    if hz is None:
                        seen[f"{kbits} x{off}"] = "faster than the probe plays"
                        break
                    seen[name] = dict(bits=f"{bits:05x}", hz=round(hz), wrong=off_by)
                    if len(off_by) == 3:
                        wrong.append(f"{name}: sent {bits:05x} three times: " + ", ".join(off_by))
    finally:
        _ask_now(dut, "pend", rb"PEND")
    record_property("received", json.dumps(seen))
    assert not wrong, " | ".join(wrong)
