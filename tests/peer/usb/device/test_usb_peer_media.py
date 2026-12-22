"""usb.peer-media: the DUT (tests/sketch_support/usb_media - a UAC1 headset,
32 or 16 kHz 16-bit mono both ways, and a UVC camera, 80x60 YUY2) as a device, the
ESP32-S3 (EspUsbHost) as the host.

What the S3 cannot do, and so what is not asserted here:
  - a bulk UVC stream: EspUsbHost 2.10.0 starts one but never reads it, so the
    camera is built isochronous (build_opt.h beside the staged sketch); the PC
    test covers bulk;
  - stopping the microphone (there is no audioInputStop()), and with it
    running, every speaker packet: with both isochronous streams up the S3
    drops OUT packets - and camera packets, the camera's being isochronous
    too. So the microphone runs last;
  - polling the microphone every frame: it takes about 46 of the 64 KB/s the
    device offers (the DUT refuses no write - it sends what it is asked for).
    The rate is recorded, continuity is asserted.
"""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from device_peer import Peer, command, dut_ready, link_speed, settings, wait_enumerated

# Isochronous packets are not sent again. Two CH32H417s' SuperSpeed link loses about one in 100 000 (one in some 15 s
# of a stream), so one of three goes must be whole; a receiver with the wrong gain loses 5 or more in every one.
SS_TRIES = 3


def test_usb_peer_media(dut, peers, record_property):
    peer = Peer(peers)
    build_id = settings(__file__)["build_id"]
    dut_ready(dut, build_id)
    dev = wait_enumerated(peer, build_id)
    assert {(0x01, 0x01), (0x01, 0x02), (0x0E, 0x01), (0x0E, 0x02)} <= set(dev["interfaces"])

    # Speaker: half a second of a ramp. EspUsbHost keeps the stream going with
    # silence around it, so the DUT counts at least what was sent, and its byte
    # sum - which silence leaves alone - is exactly the ramp's.
    tries = SS_TRIES if link_speed(__file__) == 3 else 1

    def speaker(line, sent):
        """`line` until the DUT has every byte of it: its AUDIO counters after."""
        missing = []
        for _ in range(tries):
            dut.write("audio")
            before = dut.expect(rb"AUDIO (\d+) (\d+) \d+ \d+ \d+\r?\n", timeout=5)
            m = command(peer, line, rb"AUDIOOUT (\d) (\d+) (\d+)", timeout=10)
            assert m.group(1) == b"1" and int(m.group(2)) == sent
            dut.write("audio")
            after = dut.expect(rb"AUDIO (\d+) (\d+) \d+ (\d+) (\d+)\r?\n", timeout=5)
            got = int(after.group(1)) - int(before.group(1))
            total = (int(after.group(2)) - int(before.group(2))) & 0xFFFFFFFF
            if got >= sent and total == int(m.group(3)):
                return after
            missing.append((got - sent, total - int(m.group(3))))
        raise AssertionError(f"{line}: bytes and byte sum against what was sent, each go: {missing}")

    after = speaker("audioout 500", 32000)
    assert int(after.group(3)) == 32000

    # The second rate: the host sets the clock to 16 kHz (SampleRateChanged on
    # the DUT) and half a second is half as many bytes.
    rated = speaker("audioout 500 16000", 16000)
    assert int(rated.group(3)) == 16000 and int(rated.group(4)) > int(after.group(4))

    # Camera: whole 80x60 frames with the DUT's pattern.
    m = command(peer, "video 3000", rb"VIDEO (\d+) (\d+) (\d+) (\d+)", timeout=15)
    record_property("video_frames_per_3s", int(m.group(1)))
    assert int(m.group(1)) >= 5 and int(m.group(2)) == 0
    assert (int(m.group(3)), int(m.group(4))) == (80, 60)

    # Microphone: a second of the DUT's ramp, without a break.
    breaks = []
    for _ in range(tries):
        m = command(peer, "audioin 1000", rb"AUDIOIN (\d+) (\d+)", timeout=10)
        assert int(m.group(1)) >= 32000
        breaks.append(int(m.group(2)))
        if not breaks[-1]:
            break
    record_property("audio_capture_bytes_per_s", int(m.group(1)))
    assert breaks[-1] == 0, f"breaks in each go: {breaks}"
