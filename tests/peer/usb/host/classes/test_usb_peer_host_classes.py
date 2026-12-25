"""usb.peer-host-classes: the DUT (usb_peer_host.ino, CH32RVUsbHost) as the
USB host, the ESP32-S3 (EspUsbDevice: MIDI, vendor bulk with a vendor
request, a smart card reader) as the device. Same silicon requirement as
usb.peer-host."""
import pathlib
import secrets
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from host_peer import (Peer, check_path, device, dut_ready, host, host_both, link_speed, peer_ready, settings,
                       wait_device)


def test_usb_peer_host_classes(dut, peers):
    peer = Peer(peers)
    dut_ready(dut, settings(__file__)["build_id"])
    dev = wait_device(dut, peer.id["classes"])
    check_path(dut, dev, __file__)   # on the root port, or behind the record's hub
    assert dev["vid"] == peer.id["vid"]
    assert {(0x01, 0x03), (0xFF, 0x00), (0x0B, 0x00)} <= set(dev["interfaces"])
    peer_ready(peer)

    # MIDI: note 64 comes back as 76, and the device's own note arrives.
    host_both(dut, "midi 0 64 100", rb"MIDI_SENT 1", rb"MIDI 9 90 76 100")
    device(peer, "midisend 2 60 33", rb"MIDISENT 1")
    dut.expect(rb"H MIDI 9 92 60 33", timeout=5)

    # Vendor bulk echoes; vendor request 0x10 answers "ESP32S3".
    data = secrets.token_bytes(48)
    assert host(dut, "vend " + data.hex(), rb"VEND (\w*)").group(1).decode() == data.hex()
    # A write its timeout cuts short, at 200 points across it: what the device took is a beginning of the data, and
    # the next write arrives (a packet it took while the host gave up counts for the host too).
    size = {1: 192, 2: 1024, 3: 3072}[link_speed(__file__)]
    *seen, first = host(dut, f"vcut 200 {size}", rb"VCUT (\d+) (\d+) (\d+) (\d+) (\S+)", timeout=40).groups()
    cut, lost, wrong, whole = map(int, seen)
    assert cut >= 20, f"only {cut} of 200 writes were cut short (a whole one takes {whole} us)"
    assert (lost, wrong) == (0, 0), (f"after {cut} writes cut short, {lost} marks lost and {wrong} echoes wrong; the first "
                                     f"(round:us:bytes back:mark sent) {first.decode()}")
    # The device's endpoint halts: writes to the halted OUT are refused each time, and the echo works after each clear.
    for _ in range(3):
        assert host(dut, "vhalt", rb"VHALT (\d) (\d) (\d) (\d) (\d)", timeout=20).groups() == (b"1", b"1", b"1", b"2", b"1")
    m = host(dut, "vreq", rb"VREQ (\d) (\S*)")
    assert m.group(1) == b"1" and m.group(2) == peer.id["vreq"].encode()

    # Smart card: the ATR, an APDU reversed + 90 00.
    m = host(dut, "ccid", rb"CCID (\d) (\w*)", timeout=15)
    assert m.group(1) == b"1" and bytes.fromhex(m.group(2).decode())[:2] == b"\x3b\x88"
    apdu = bytes([0x00, 0xA4, 0x04, 0x00, 0x02, 0x3F, 0x00])
    m = host(dut, "apdu " + apdu.hex(), rb"APDU (\d) (\w*) (\w{4})", timeout=15)
    assert m.group(1) == b"1" and m.group(3) == b"9000"
    assert bytes.fromhex(m.group(2).decode()) == apdu[::-1]
    assert int(device(peer, "card", rb"CARD (\d+)").group(1)) >= 1
