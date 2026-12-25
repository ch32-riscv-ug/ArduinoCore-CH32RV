"""usb.audio-capture, usb.audio-playback, usb.video-bulk.

The DUT runs tests/sketch_support/usb_media: a UAC1 headset (32 kHz 16-bit mono each way) and a
UVC camera (80x60 YUY2, bulk). The host side drives them below the OS - the audio and video
drivers are detached, isochronous transfers go through usb_iso.py - so no sound card or video
device access is needed.
"""
import json
import pathlib
import secrets
import struct
import sys
import time

import usb.util

# The runner stages the helpers beside this file; pytest imports tests without adding their directory.
sys.path.insert(0, str(pathlib.Path(__file__).parent))
from usb_host import APP, PcUsbHost, link_of  # noqa: E402
from usb_iso import iso_transfer  # noqa: E402
import bench_ready   # staged beside the test (run_hardware.py)


def check_ramp(packets, statuses, packet_size):
    """The samples count up by one across the packets; one lost to an error may skip what it held."""
    most = packet_size // 2
    breaks, last, missed = [], None, 0
    for k, (p, st) in enumerate(zip(packets, statuses)):
        if st != 0:
            missed += 1
            continue
        s = struct.unpack(f"<{len(p) // 2}H", p[:len(p) // 2 * 2])
        if not s:
            continue
        gap = (s[0] - last) & 0xFFFF if last is not None else 1
        if gap != 1 and not (missed and 1 < gap <= missed * most + 1):
            breaks.append(k)
        breaks += [k for j in range(len(s) - 1) if (s[j + 1] - s[j]) & 0xFFFF != 1][:1]
        last, missed = s[-1], 0
    assert not breaks, f"the ramp breaks in {len(breaks)} packets: " + ", ".join(
        f"{k} (sizes {[len(p) for p in packets[max(k - 3, 0):k + 2]]}, statuses "
        f"{statuses[max(k - 3, 0):k + 2]}, starting "
        f"{[struct.unpack_from('<H', p)[0] if len(p) >= 2 else None for p in packets[max(k - 3, 0):k + 2]]})"
        for k in breaks[:5])


def test_usb_media_contract(dut, record_property):
    settings = json.loads(pathlib.Path(__file__).with_name("case.json").read_text())
    build_id = settings["build_id"]
    host = PcUsbHost.by_serial(settings["target"]["dut_usb_serial"])

    nonce = secrets.token_hex(4)
    m = bench_ready.ready(dut, rb" (\S+) (\d) (\S+)", nonce=nonce)
    assert m.group(1).decode() == build_id
    assert m.group(2) == b"1", "USBDevice.begin() failed: " + m.group(3).decode()
    assert host.wait_ids(APP, 10), "application device did not enumerate"
    deadline = time.monotonic() + 5
    while not host.product().endswith(build_id) and time.monotonic() < deadline:
        time.sleep(0.05)
    assert host.product().endswith(build_id), "the device is not this build: " + host.product()
    record_property("usb_link", link_of(host.topology))

    dev = host.device()
    cfg = dev.get_active_configuration()
    numbers = sorted({i.bInterfaceNumber for i in cfg})
    usb.util.dispose_resources(dev)
    with host.claimed(numbers) as dev:
        cfg = dev.get_active_configuration()
        streams = [i for i in cfg if (i.bInterfaceClass, i.bInterfaceSubClass, i.bAlternateSetting) == (1, 2, 1)]
        mic = next(i for i in streams if i[0].bEndpointAddress & 0x80)
        speaker = next(i for i in streams if not i[0].bEndpointAddress & 0x80)

        # Isochronous packets are per 1 ms frame at full speed, per 125 us microframe at high and SuperSpeed.
        per_ms = 8 if dev.speed in (usb.util.SPEED_HIGH, usb.util.SPEED_SUPER) else 1

        # usb.audio-capture: 200 ms of microphone, a continuous ramp, one packet per (micro)frame.
        dev.set_interface_altsetting(interface=mic.bInterfaceNumber, alternate_setting=1)
        time.sleep(0.05)
        statuses = []
        packets = iso_transfer(dev, mic[0].bEndpointAddress, mic[0].wMaxPacketSize, 200 * per_ms,
                               statuses=statuses)
        dev.set_interface_altsetting(interface=mic.bInterfaceNumber, alternate_setting=0)
        data = b"".join(packets)
        assert len(data) // 2 > 32 * 150, f"only {len(data) // 2} samples in 200 ms"
        # An isochronous packet is never sent again: one the host received with an error (a
        # transaction error on a marginal SuperSpeed link) loses its samples. The ramp goes on
        # across such packets by no more than they could have held; at most 1 % of them.
        bad = sum(1 for st in statuses if st != 0)
        record_property("audio_capture_bad_packets", bad)
        assert bad <= len(packets) // 100, f"{bad} of {len(packets)} microphone packets arrived with errors"
        check_ramp(packets, statuses, mic[0].wMaxPacketSize)
        record_property("audio_capture_bytes_per_200ms", len(data))

        # A sketch whose loop() takes longer than a packet's interval: the packet it was late for is
        # empty, and what it writes then goes out whole in a later one. The driver has the most to
        # get wrong when the write lands right on the host's request, so a second of it.
        dut.write("slow 150")
        dut.expect(rb"SLOW 150\r?\n", timeout=5)
        dev.set_interface_altsetting(interface=mic.bInterfaceNumber, alternate_setting=1)
        time.sleep(0.05)
        empty = 0
        for _ in range(5):
            statuses = []
            packets = iso_transfer(dev, mic[0].bEndpointAddress, mic[0].wMaxPacketSize, 200 * per_ms,
                                   statuses=statuses)
            assert any(packets), "no samples with a slow loop()"
            empty += sum(1 for p, st in zip(packets, statuses) if st == 0 and not p)
            check_ramp(packets, statuses, mic[0].wMaxPacketSize)
        dev.set_interface_altsetting(interface=mic.bInterfaceNumber, alternate_setting=0)
        record_property("audio_capture_slow_empty_packets", empty)
        dut.write("slow 0")
        dut.expect(rb"SLOW 0\r?\n", timeout=5)

        # usb.audio-playback: 100 ms of speaker data arrives whole.
        dut.write("audio")
        before = dut.expect(rb"AUDIO (\d+) (\d+) \d+[^\r\n]*\r?\n", timeout=5)
        payload = secrets.token_bytes(6400)
        dev.set_interface_altsetting(interface=speaker.bInterfaceNumber, alternate_setting=1)
        sent = iso_transfer(dev, speaker[0].bEndpointAddress, 64 // per_ms, 100 * per_ms, data=payload)
        time.sleep(0.2)
        dev.set_interface_altsetting(interface=speaker.bInterfaceNumber, alternate_setting=0)
        assert sum(sent) == len(payload)
        dut.write("audio")
        after = dut.expect(rb"AUDIO (\d+) (\d+) \d+[^\r\n]*\r?\n", timeout=5)
        assert int(after.group(1)) - int(before.group(1)) == len(payload)
        assert (int(after.group(2)) - int(before.group(2))) & 0xFFFFFFFF == sum(payload)

        # usb.video-bulk: probe/commit, then whole frames whose every byte is (i * 7 + f) & 0xFF.
        vs = next(i for i in cfg if (i.bInterfaceClass, i.bInterfaceSubClass) == (0x0E, 2))
        ep = vs[0]
        probe = bytes(dev.ctrl_transfer(0xA1, 0x81, 0x0100, vs.bInterfaceNumber, 48))
        dev.ctrl_transfer(0x21, 0x01, 0x0100, vs.bInterfaceNumber, probe)
        probe = bytes(dev.ctrl_transfer(0xA1, 0x81, 0x0100, vs.bInterfaceNumber, len(probe)))
        dev.ctrl_transfer(0x21, 0x01, 0x0200, vs.bInterfaceNumber, probe)
        frames, current = [], bytearray()
        deadline = time.monotonic() + 5
        while len(frames) < 4 and time.monotonic() < deadline:
            p = bytes(ep.read(ep.wMaxPacketSize, timeout=1000))
            current += p[p[0]:]
            if p[1] & 0x02:                  # end of frame
                frames.append(bytes(current))
                current = bytearray()
        dev.ctrl_transfer(0x02, 0x01, 0, ep.bEndpointAddress)   # CLEAR_FEATURE(HALT) ends the stream
        assert len(frames) == 4, "the camera did not deliver frames"
        for f in frames[1:]:                 # the first may have started before the commit
            assert len(f) == 80 * 60 * 2
            assert all(b == ((i * 7 + f[0]) & 0xFF) for i, b in enumerate(f)), "a frame is corrupt"
        dut.write("video")
        assert int(dut.expect(rb"VIDEO (\d+) [01]\r?\n", timeout=5).group(1)) >= 4
