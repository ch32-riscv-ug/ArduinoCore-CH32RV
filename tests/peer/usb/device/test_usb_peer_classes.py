"""usb.peer-classes: the DUT (tests/sketch_support/usb_classes - vendor bulk
with a vendor request, a FAT RAM disk, a smart card reader, DFU runtime) as a
device, the ESP32-S3 (EspUsbHost) as the host."""
import pathlib
import secrets

import pytest
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from device_peer import Peer, ISP_ID_PATTERN, command, dut_ready, link_speed, settings, wait_enumerated


def test_usb_peer_classes(dut, peers):
    peer = Peer(peers)
    build_id = settings(__file__)["build_id"]
    dut_ready(dut, build_id)
    dev = wait_enumerated(peer, build_id)
    # The vendor interface carries setInterfaceProtocol()'s subclass (0x4F).
    assert {(0xFF, 0x4F), (0x08, 0x06), (0x0B, 0x00), (0xFE, 0x01)} <= set(dev["interfaces"])

    # Vendor bulk echoes; vendor request 0x10 answers "CH32".
    data = secrets.token_bytes(48)
    assert command(peer, "vend " + data.hex(), rb"VEND (\w*)").group(1).decode() == data.hex()
    # onBusEvent() saw the configuration, onAnyControlRequest() the enumeration's
    # transfers; the descriptor getters give the device's own VID:PID and a
    # configuration of the length the S3 read (no HID here: 0).
    dut.write("events")
    m = dut.expect(rb"EVENTS (\d+) (\d+) (\d+) (\d+) (\d+) (\w{4}):(\w{4}) (\d+)\r?\n", timeout=5)
    assert int(m.group(1)) >= 1 and int(m.group(2)) >= 1
    assert int(m.group(4)) >= 5 and int(m.group(3)) >= int(m.group(4))
    assert int(m.group(5)) > 9 * 5
    assert (m.group(6).decode(), m.group(7).decode()) == (dev["vid"], dev["pid"])
    assert int(m.group(8)) == 0
    # The same echo through onRxData() and writeDirect(), completions counted
    # by a capturing lambda; then back to the class FIFOs.
    dut.write("vmode direct")
    before = int(dut.expect(rb"VMODE direct (\d+) \d+ \d+\r?\n", timeout=5).group(1))
    for _ in range(3):
        data = secrets.token_bytes(48)
        assert command(peer, "vend " + data.hex(), rb"VEND (\w*)").group(1).decode() == data.hex()
    dut.write("vmode fifo")
    m = dut.expect(rb"VMODE fifo (\d+) (\d+) (\d+)\r?\n", timeout=5)
    after = int(m.group(1))
    assert after - before == 3
    # The FIFO echoes before peeked a byte ahead each time, and it was the one read() returned.
    assert int(m.group(2)) >= 1 and int(m.group(3)) == 0
    data = secrets.token_bytes(48)
    assert command(peer, "vend " + data.hex(), rb"VEND (\w*)").group(1).decode() == data.hex()
    # An endpoint halt: what the DUT queues on its halted IN waits and comes once the host clears the halt; a write to
    # the halted OUT is refused (the S3's library cannot go on after one: "-"), and the echo works afterwards.
    for _ in range(10):
        data = secrets.token_bytes(48)
        m = command(peer, "vhalt " + data.hex(), rb"VHALT (\d) (\d) (\w*) (\S) (\S)")
        assert m.group(1, 2) == (b"1", b"1"), "IN after SET_FEATURE(ENDPOINT_HALT): GET_STATUS, and the read refused"
        assert m.group(3).decode() == data.hex(), "what was queued on the halted IN"
        assert m.group(4, 5) == ((b"-", b"-") if peer.kind == "s3" else (b"1", b"1")), "OUT halted, the write refused"
        data = secrets.token_bytes(48)
        assert command(peer, "vend " + data.hex(), rb"VEND (\w*)").group(1).decode() == data.hex()
    m = command(peer, "vreq", rb"VREQ (\d) (\S*)")
    assert m.group(1) == b"1" and m.group(2) == b"CH32"
    # Data from the host (0x11) into the buffer sendControlResponse() was given, read back (0x12): less than a
    # packet, a whole one, more than one. More than the buffer, or refused at stage DATA (0xEE): a stall, and
    # nothing kept.
    for n in (1, 3, 64, 100):
        data = bytes([n]) + secrets.token_bytes(n - 1)
        m = command(peer, "vreqout " + data.hex(), rb"VREQOUT (\d) (\w*)")
        assert m.group(1) == b"1" and m.group(2).decode() == data.hex(), f"{n} bytes"
    for data in (bytes(101), b"\xee\x01"):
        m = command(peer, "vreqout " + data.hex(), rb"VREQOUT (\d) (\w*)")
        assert m.group(1) == b"0" and not m.group(2), f"{len(data)} bytes"
    # ACKs lost on the wire (USB 2.0 section 8.5.3.3; the Pico's sketch leaves its own out, and sends a packet again as
    # if it had not seen the device's). The host's, of an answer's last packet: the device sends it again when asked,
    # and takes the status stage, which says that the host has the data; the next request works. The device's, of the
    # data of a request OUT: the host sends the packet again, which the device takes and leaves out. The host's, of
    # that request's status: for the host it is done, so the device's ACK stage comes with the next SETUP.
    if peer.kind == "pico":
        for n in (4, 64, 100):                             # 64 asked for with more: the empty packet is the last
            assert command(peer, "vreqout " + bytes(range(1, n + 1)).hex(), rb"VREQOUT (\d) \w*").group(1) == b"1"
            for asked in (n, 128):
                packets = (n + 63) // 64 - 1 + (asked > n and n % 64 == 0)
                m = command(peer, f"vlost 0x12 {asked} {packets}", rb"VLOST (\d+) (\d+) (\d) (\d) (\d+)")
                assert m.group(1, 2, 3) == (b"%d" % n, b"%d" % n, b"1"), f"{n} of {asked}: the packet sent again"
                assert m.group(4) == b"1", f"{n} of {asked}: the status stage refused for {int(m.group(5))} ms"
                assert command(peer, "vreq", rb"VREQ (\d) (\S*)").group(2) == b"CH32"
        for n in (3, 64, 100, 65):
            data = bytes([n]) + secrets.token_bytes(n - 1)
            m = command(peer, "vtwice " + data.hex(), rb"VTWICE (\d+) (\d+) (\d) (\w*)")
            assert m.group(1, 2, 3) == (b"%d" % ((n + 63) // 64), b"0", b"1"), f"{n} bytes: a repeated packet refused"
            assert m.group(4).decode() == data.hex(), f"{n} bytes"
        # The same on a bulk OUT, and the next transfer goes on from there.
        for n in (3, 100, 128):
            data = secrets.token_bytes(n)
            m = command(peer, "vbtwice " + data.hex(), rb"VBTWICE (\d+) (\d+) (\w*)")
            assert m.group(1, 2) == (b"%d" % ((n + 63) // 64), b"0"), f"{n} bytes: a repeated packet refused"
            assert m.group(3).decode() == data.hex(), f"{n} bytes"
            data = secrets.token_bytes(48)
            assert command(peer, "vend " + data.hex(), rb"VEND (\w*)").group(1).decode() == data.hex()
    # The next request right behind the last one's status, with loop() away for both: the finished request still
    # reaches its ACK stage (which is where 0x11 takes its data as good).
    dut.write("slow 2500")
    dut.expect(rb"SLOW 2500\r?\n", timeout=5)
    for n in (2, 100, 8, 65, 31):
        data = bytes([n]) + secrets.token_bytes(n - 1)
        m = command(peer, "vreqout " + data.hex(), rb"VREQOUT (\d) (\w*)")
        assert m.group(1) == b"1" and m.group(2).decode() == data.hex(), f"{n} bytes, the ACK stage lost"
    dut.write("slow 0")
    dut.expect(rb"SLOW 0\r?\n", timeout=5)

    # Mass storage: inquiry and capacity, a raw block written, read back and
    # restored, the volume's README read and a file written for the DUT.
    m = command(peer, "msc", rb"MSC (\d) (\S+) (.+) (\d+) (\d+)", timeout=20)
    assert m.group(1) == b"1" and int(m.group(5)) == 512 and int(m.group(4)) >= 16
    assert command(peer, "mscraw 19", rb"MSCRAW (\d)", timeout=20).group(1) == b"1"
    m = command(peer, "mscread", rb"MSCREAD (\d) ([^\r\n]*)", timeout=20)
    assert m.group(1) == b"1" and build_id.encode() in m.group(2)
    text = "from the S3 " + secrets.token_hex(4)
    assert command(peer, "mscwrite " + text, rb"MSCWRITE (\d)", timeout=20).group(1) == b"1"
    dut.write("file")
    m = dut.expect(rb"FILE (\d+) ([^\r\n]*)\r?\n", timeout=5)
    assert m.group(2).decode() == text
    # The medium taken out reads as not ready (02/3A/00); put back, the next
    # command gets UNIT ATTENTION 06/28/00 once, then it is ready. Setting it
    # present again is no change.
    for value, sense in (("0", "02 3a 00"), ("1", "06 28 00")):
        dut.write("media " + value)
        dut.expect(rb"MEDIA " + value.encode() + rb"\r?\n", timeout=5)
        assert command(peer, "msctur", rb"MSCTUR (\d) (\w\w \w\w \w\w)").group(2).decode() == sense
    assert command(peer, "msctur", rb"MSCTUR (\d) [^\r\n]*").group(1) == b"1"
    dut.write("media 1")
    dut.expect(rb"MEDIA 1\r?\n", timeout=5)
    assert command(peer, "msctur", rb"MSCTUR (\d) [^\r\n]*").group(1) == b"1"
    assert command(peer, "mscblk 0 2", rb"MSCBLK (\d) [^\r\n]*", timeout=20).group(1) == b"1"

    # DFU_DETACH refused by onDetach(): the request stalls (the S3 sees it
    # fail), the callback ran once and the device stays, still answering.
    m = command(peer, "dfu", rb"DFU (\d) (\d)", timeout=10)
    assert (m.group(1), m.group(2)) == (b"1", b"0")
    dut.write("detach")
    assert dut.expect(rb"DETACH (\d+)\r?\n", timeout=5).group(1) == b"1"
    assert command(peer, "vreq", rb"VREQ (\d) (\S*)").group(2) == b"CH32"

    # Smart card: power on returns the DUT's ATR, an APDU comes back reversed + 90 00.
    m = command(peer, "ccid", rb"CCID (\d) (\w*)", timeout=15)
    assert m.group(1) == b"1" and bytes.fromhex(m.group(2).decode())[:2] == b"\x3b\x8a"
    apdu = bytes([0x00, 0xA4, 0x04, 0x00, 0x03, 0x01, 0x02, 0x03])
    m = command(peer, "apdu " + apdu.hex(), rb"APDU (\d) (\w*) (\w{4})", timeout=15)
    assert m.group(1) == b"1" and m.group(3) == b"9000"
    assert bytes.fromhex(m.group(2).decode()) == apdu[::-1]     # EspUsbHost returns SW apart
    dut.write("card")
    m = dut.expect(rb"CARD (\d) (\d) (\d+)\r?\n", timeout=5)
    assert m.group(1) == b"1" and m.group(2) == b"1" and int(m.group(3)) >= 1
    # messageBytes 0 (automatic): 271, or the controller's largest bulk packet when that is larger (512 on USBHS,
    # 1024 on USBSS), decided at begin() whatever speed the host then takes, told the host as
    # dwMaxCCIDMessageLength - at least the bulk OUT packet (CCID 1.1 section 5.1). The controller's packet is the
    # DUT's to say (X315's USBHS on the RP2040 runs at full speed: 512, 512, 64).
    dut.write("ccidsize")
    m = dut.expect(rb"CCIDSIZE (\d+) (\d+) (\d+) (\d+)\r?\n", timeout=5)
    top = int(m.group(4))
    packet = {1: 64, 2: 512, 3: 1024}[link_speed(__file__)]
    expected = (max(271, top), max(271, top), packet)
    assert (int(m.group(1)), int(m.group(2)), int(m.group(3))) == expected, f"controller packet {top}"

    # Taken out after the first block of a two-block READ(10): the rest fails
    # and the second block is never asked of the backend. Its sense (02/3A/00)
    # is not checked, and this comes last but the restart: after the stalled
    # data stage EspUsbHost 2.10.0 reads no CSW and stays a CSW behind.
    dut.write("pull")
    dut.expect(rb"PULL\r?\n", timeout=5)
    assert command(peer, "mscblk 0 2", rb"MSCBLK (\d) [^\r\n]*", timeout=20).group(1) == b"0"
    dut.write("pulled")
    assert dut.expect(rb"PULLED (\d+)\r?\n", timeout=5).group(1) == b"1"
    # The medium back before the restart below: TinyUSB's MSC host (the Pico) repeats TEST UNIT READY without
    # a pause while a medium is out, at enumeration, and the vendor transfers after it then failed now and then.
    dut.write("media 1")
    dut.expect(rb"MEDIA 1\r?\n", timeout=5)

    # Borrowed receive (last: it restarts the device). The echo lands in
    # readDirect()'s buffer and goes back through writeDirect(); a posted
    # receive is cancelled and handed back before cancelDirectRx() returns.
    dut.write("vborrow")
    m = dut.expect(rb"VBORROW (\d) (\d)\r?\n", timeout=5)
    assert m.group(1) == b"1" and m.group(2) == b"1"
    wait_enumerated(peer, build_id)
    for _ in range(3):
        data = secrets.token_bytes(48)
        assert command(peer, "vend " + data.hex(), rb"VEND (\w*)").group(1).decode() == data.hex()
    dut.write("vcancel")
    m = dut.expect(rb"VCANCEL (\d) (\d) (\d) (\d+) (\d+)\r?\n", timeout=5)
    assert m.group(1, 2, 3) == (b"1", b"0", b"0")
    assert int(m.group(4)) == 1 and int(m.group(5)) == 3
    data = secrets.token_bytes(48)
    assert command(peer, "vend " + data.hex(), rb"VEND (\w*)").group(1).decode() == data.hex()

    # An accepted DFU_DETACH is not taken back by end() (the contract agreed
    # with EspUsbDevice v3): the sketch ends the device as soon as onDetach()
    # has said yes, and the factory bootloader still appears (the X035; elsewhere enterBootloader() is a plain
    # reset), then hands back.
    dut.write("detachend")
    dut.expect(rb"DETACHEND\r?\n", timeout=5)
    wait_enumerated(peer, build_id)
    # The device may be gone before the S3 prints its reply: no DISCONNECTED in between.
    assert command(peer, "dfu", rb"DFU (\d) (\d)", timeout=10).group(1, 2) == (b"1", b"1")
    if settings(__file__)["target"]["chip"].startswith("CH32X03"):
        peer.expect(rb"CONNECTED \d+ " + ISP_ID_PATTERN, timeout=10)
    peer.expect(rb"CONNECTED \d+ 1209 0001", timeout=40)
    wait_enumerated(peer, build_id)
    if settings(__file__)["target"]["chip"].startswith("CH32H41"):
        # H41x comes back in DFU mode (it rewrites its own flash), and that departure goes on: end() leaves it be
        # and returns.
        dut.expect(rb"DETACHEND RETURNED", timeout=5)
        return
    # The reset came from end() itself: it never returned to print this.
    with pytest.raises(Exception):
        dut.expect(rb"DETACHEND RETURNED", timeout=1)
