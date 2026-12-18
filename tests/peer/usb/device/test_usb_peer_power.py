"""usb.peer-device-suspend, usb.peer-device-resume, usb.peer-device-remote-wakeup: the DUT (usb_contracts,
CH32RVUsbDevice) as the device, suspended by a CH32RV peer as the host (device/peer_ch32rv, CH32RVUsbHost's
suspend()), resumed by it, and waking it by its own remote wakeup. What the DUT saw is its own count of suspends
and resumes (a bus event listener) and whether the host enabled its remote wakeup before the suspend; that the bus
works again is a CDC echo after each resume.

The host's side of the same bus is usb-peer-host-power. Only a CH32RV peer can be this host: the RP2040's TinyUSB
host and EspUsbHost have no suspend (place.py skips the case for them)."""
import pathlib
import secrets
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from device_peer import Peer, command, dut_ready, settings, wait_enumerated

SETTLE_S = 0.5       # the DUT suspends after 3 ms of idle bus; its loop sees it some time after


def dut_power(dut):
    dut.write("power")
    m = dut.expect(rb"POWER (\d) (\d+) (\d+) (\d)\r?\n", timeout=5)
    return {"suspended": m.group(1) == b"1", "suspends": int(m.group(2)), "resumes": int(m.group(3)),
            "wakeup_enabled": m.group(4) == b"1"}


def peer_power(peer):
    m = command(peer, "power", rb"POWER (\d) (\d+)")
    return m.group(1) == b"1", int(m.group(2))


def echo(peer):
    payload = secrets.token_bytes(16)
    assert command(peer, "cdc " + payload.hex(), rb"CDC (\w*)").group(1).decode() == payload.hex(), \
        "the CDC echo did not come back after the resume"


def suspend(peer):
    m = command(peer, "suspend", rb"SUSPEND (\d) (\d+)")
    assert m.group(1) == b"1", f"the host's suspend() failed (error {m.group(2).decode()})"


def test_usb_peer_power(dut, peers, record_property):
    peer = Peer(peers)
    assert peer.kind == "ch32rv", "only a CH32RV peer suspends (place.py)"
    build_id = settings(__file__)["build_id"]
    dut_ready(dut, build_id)
    command(peer, "ping", rb"PONG")
    wait_enumerated(peer, build_id)

    # Remote wakeup while the bus runs is refused.
    dut.write("wake")
    assert dut.expect(rb"WAKE (\d)\r?\n", timeout=5).group(1) == b"0", "remoteWakeup() went through on a running bus"
    echo(peer)
    before = dut_power(dut)
    assert not before["suspended"]

    # usb.peer-device-suspend: the DUT suspends, with its remote wakeup enabled by the host first.
    suspend(peer)
    time.sleep(SETTLE_S)
    now = dut_power(dut)
    assert now["suspended"] and now["suspends"] == before["suspends"] + 1, f"the DUT did not suspend: {now}"
    assert now["wakeup_enabled"], "the DUT did not see its remote wakeup enabled before the suspend"
    assert peer_power(peer) == (True, 0)

    # usb.peer-device-resume: back, and the bus carries data.
    m = command(peer, "resume", rb"RESUME (\d) (\d+)")
    assert m.group(1) == b"1", f"the host's resume() failed (error {m.group(2).decode()})"
    time.sleep(SETTLE_S)
    now = dut_power(dut)
    assert not now["suspended"] and now["resumes"] == before["resumes"] + 1, f"the DUT did not resume: {now}"
    assert peer_power(peer) == (False, 0)
    echo(peer)

    # usb.peer-device-remote-wakeup: suspended again, the DUT wakes the bus; the host resumes the port and says so.
    suspend(peer)
    time.sleep(SETTLE_S)
    assert dut_power(dut)["suspended"]
    started = time.monotonic()
    dut.write("wake")
    assert dut.expect(rb"WAKE (\d)\r?\n", timeout=5).group(1) == b"1", "the DUT's remoteWakeup() was refused"
    peer.expect(rb"WAKEUP 1\r?\n", timeout=5)
    record_property("wakeup_s", round(time.monotonic() - started, 3))
    time.sleep(SETTLE_S)
    now = dut_power(dut)
    assert not now["suspended"] and now["resumes"] == before["resumes"] + 2, f"the DUT is not resumed: {now}"
    assert peer_power(peer) == (False, 1)
    echo(peer)
