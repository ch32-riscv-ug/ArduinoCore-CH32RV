"""usb.peer-host-media: the DUT (usb_peer_host.ino built with USB_HOST_AUDIO, CH32RVUsbHost) as the USB host, the
ESP32-S3 / P4 (host_media/peer_s3, EspUsbAudioFunction: a UAC1 headset, 48000 Hz mono 16-bit both ways) as the
device: getAudioStreams(), then a second of capture (the device's counter, every packet in order) and a second of
playback (the DUT's counter, checked by the device). Same silicon requirement as usb-peer-host."""
import pathlib
import re
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from host_peer import Peer, check_path, device, dut_ready, host, link_speed, peer_ready, settings, wait_device

BYTES_PER_S = 48000 * 2
# Isochronous packets are not sent again. Two CH32H417s' SuperSpeed link loses about one in 100 000 (one in some 15 s
# of a stream), so one of three seconds must be whole; a receiver with the wrong gain loses 10 or more in every one.
SS_TRIES = 3


def test_usb_peer_host_media(dut, peers):
    peer = Peer(peers)
    dut_ready(dut, settings(__file__)["build_id"])
    dev = wait_device(dut, peer.id["media"])
    check_path(dut, dev, __file__)   # on the root port, or behind the record's hub
    assert (0x01, 0x02) in set(dev["interfaces"])
    peer_ready(peer)

    dut.write("audstreams")
    block = dut.expect(rb"((?:H AUDSTREAM [^\n]*\n)*)H AUDEND (\d+)\r?\n", timeout=10)
    streams = [tuple(r.split()) for r in re.findall(rb"H AUDSTREAM ([^\r\n]*)", block.group(1))]
    assert int(block.group(2)) >= 2, streams
    assert any(s[0] == b"1" and s[1:4] == (b"1", b"16", b"48000") for s in streams), streams   # capture
    assert any(s[0] == b"0" and s[1:4] == (b"1", b"16", b"48000") for s in streams), streams   # playback
    # The host's port takes packets up to what the DUT says (USBFS: 64 bytes, its reference manual); a full-speed
    # 48 kHz stream's are 96-98 (X035 + S3: audioInputStart() TransferFailed, 2026-12-02).
    largest = int(host(dut, "hostpkt", rb"HOSTPKT (\d+)").group(1))
    need = min(int(s[8]) for s in streams if s[1:4] == (b"1", b"16", b"48000"))
    if need > largest:
        pytest.skip(f"the DUT's USB host port takes packets of up to {largest} bytes; the streams' are {need}")

    # Capture: a second of the device's counter, in order (one break allowed: the start).
    breaks = []
    for _ in range(SS_TRIES if link_speed(__file__) == 3 else 1):
        m = host(dut, "audin 1000", rb"AUDIN (\d) (\d+) (\d+)", timeout=10)
        assert m.group(1) == b"1", "audioInputStart() failed"
        got = int(m.group(2))
        assert 0.9 * BYTES_PER_S <= got <= 1.1 * BYTES_PER_S, f"{got} bytes in a second"
        breaks.append(int(m.group(3)))
        if not breaks[-1]:
            break
    assert breaks[-1] == 0, f"packets lost or out of order in each second: {breaks}"

    # Playback: a second of the DUT's counter, every sample in order at the device.
    device(peer, "audreset", rb"AUDRESET")
    m = host(dut, "audout 1000", rb"AUDOUT (\d) (\d+) (\d+) (\d) (\d+)", timeout=10)
    assert m.group(1) == b"1", "audioOutputStart() failed"
    s = device(peer, "audstat", rb"AUDRX (\d+) (\d+) (\d+)")
    rx, rx_breaks = int(s.group(1)), int(s.group(2))
    assert 0.85 * BYTES_PER_S <= rx <= 1.1 * BYTES_PER_S, f"the device took {rx} bytes in a second"
    # A packet of silence (the start, before the first audioSend(), and each underrun) breaks the counter at most
    # once per sample it holds: 7 at high speed's 125 us, 49 at full speed's 1 ms, plus the restart after it.
    under = int(m.group(3))
    assert rx_breaks <= under * 50 + 1, f"{rx_breaks} breaks at the device, {under} underruns"
    assert under <= 3, f"{under} underruns in a second"
    print("output feedback", m.group(4), "rate", m.group(5))

    # Feature Units: mute and volume set, read back, and seen by the device.
    dut.write("audfu")
    fus = dut.expect(rb"((?:H AUDFU [^\n]*\n)*)H AUDFUEND (\d+)\r?\n", timeout=10)
    assert int(fus.group(2)) >= 1, "no Feature Unit"
    before = int(device(peer, "audctl", rb"AUDCTL (\d) (-?\d+) (\d+)").group(3))
    for want in (1, 0):
        m = host(dut, f"audmute {want}", rb"AUDMUTE (\d) (\d) (-?\d+)")
        assert m.group(1, 2) == (b"1", b"1") and int(m.group(3)) == want, m.group(0)
    m = host(dut, "audvol -2560", rb"AUDVOL (\d) (\d) (-?\d+) (-?\d+) (-?\d+) (-?\d+)")
    assert m.group(1, 2) == (b"1", b"1"), m.group(0)
    lo, hi = int(m.group(4)), int(m.group(5))
    assert lo <= int(m.group(3)) <= hi, m.group(0)
    s = device(peer, "audctl", rb"AUDCTL (\d) (-?\d+) (\d+)")
    assert s.group(1) == b"0" and int(s.group(3)) - before >= 3, s.group(0)
    assert int(s.group(2)) == int(m.group(3)), "the device's volume is the one read back"

    # Video: the camera's YUY2 160x120 stream, 2 s at 15 fps, every frame whole and in order.
    dut.write("vidstreams")
    vs = dut.expect(rb"((?:H VIDSTREAM [^\n]*\n)*)H VIDEND (\d+)\r?\n", timeout=10)
    assert int(vs.group(2)) >= 1, "no video stream"
    assert re.search(rb"H VIDSTREAM 2 160 120 ", vs.group(1)), vs.group(1)
    m = host(dut, "vidrun 2000", rb"VIDRUN (\d) (\d+) (\d+) (\d+) (\w{8}) (\d+) (\d+) (\d+) (\d+)", timeout=15)
    assert m.group(1) == b"1", "videoStart() failed"
    frames, complete, length = int(m.group(2)), int(m.group(3)), int(m.group(4))
    assert frames >= 20, f"{frames} frames in 2 s at 15 fps"
    assert complete == frames, f"{frames - complete} frames incomplete"
    assert length == 160 * 120 * 2, f"a frame of {length} bytes"
    head = bytes.fromhex(m.group(5).decode())
    assert head[1] == head[0] ^ 0xFF and head[2:] == b"\x5a\xa5", head.hex()
    assert int(m.group(6)) >= frames - 2, f"only {m.group(6)} of {frames} frames followed the one before"
    assert int(m.group(8)) == 0 and int(m.group(9)) == 0, m.group(0)
