"""usb.peer-host-storage: the DUT (usb_peer_host.ino, CH32RVUsbHost) as the USB host, the RP2040
(host_storage/peer_pico) or another CH32RV (host_storage/peer_ch32rv) as the device: mass storage with two logical units, MIDI, a vendor interface with
requests both ways, and a smart card reader whose card comes and goes.

What usb-peer-host-classes leaves out: the MSC logical units (and EspUsbHost's 64-bit capacity and block calls,
mscLastSense()), TEST UNIT READY and REQUEST SENSE on a unit
that is not ready, a read whose data stage stalls (the halt cleared, the sense taken), vendor bulk across
the packet boundary, MIDI beyond note-on (control and program change, pitch bend, SysEx both ways), the
vendor request OUT, and the CCID slot: its status, the card's removal and insertion (NotifySlotChange),
power off and Escape. Same silicon requirement as usb-peer-host."""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from host_peer import Peer, check_path, device, dut_ready, host, settings, wait_device


def test_usb_peer_host_storage(dut, peers):
    peer = Peer(peers)
    dut_ready(dut, settings(__file__)["build_id"])
    dev = wait_device(dut, peer.id["storage"])
    check_path(dut, dev, __file__)   # on the root port, or behind the record's hub
    assert {(0x08, 0x06), (0x01, 0x03), (0xFF, 0x00), (0x0B, 0x00)} <= set(dev["interfaces"])
    device(peer, "?", rb"READY 1")

    # Mass storage: two units of different sizes, each read where it differs.
    assert host(dut, "mscmaxlun", rb"MSCMAXLUN (\d) (\d+)").group(1, 2) == (b"1", b"1")
    for lun, blocks, product in zip((0, 1), (64, 16), (name.encode() for name in peer.id["luns"])):
        assert host(dut, f"msclun {lun}", rb"MSCLUN (\d)").group(1) == b"1"
        m = host(dut, "msc", rb"MSC (\d) (\S+) (.+) (\d+) (\d+)", timeout=20)
        assert m.group(1) == b"1" and m.group(3) == product
        assert (int(m.group(4)), int(m.group(5))) == (blocks, 512)
        assert host(dut, "mscraw 5", rb"MSCRAW (\d)", timeout=20).group(1) == b"1"
        # EspUsbHost's 64-bit forms: the same capacity (READ CAPACITY(10) is enough here), the same block
        # written, read back and restored through them (the (10) commands under block 2^32)
        m = host(dut, "msc64 7", rb"MSC64 (\d) (\d+) (\d+) (\d)", timeout=20)
        assert m.group(1, 2, 3, 4) == (b"1", str(blocks).encode(), b"512", b"1")
    # A unit not ready: TEST UNIT READY fails with 02/3A/00 (medium not present), then ready again. A device
    # that reports the medium's return (the CH32RV peer) fails the first command after it once with UNIT
    # ATTENTION 06/28/00; TinyUSB's (the Pico) does not. Either way the capacity is read again.
    device(peer, "media 1 0", rb"MEDIA 1 0")
    assert host(dut, "msctur", rb"MSCTUR (\d) (\w\w \w\w \w\w)").group(1, 2) == (b"0", b"02 3a 00")
    device(peer, "media 1 1", rb"MEDIA 1 1")
    m = host(dut, "msctur", rb"MSCTUR (\d) (\w\w \w\w \w\w)")
    if m.group(1) == b"0":
        assert m.group(2) == b"06 28 00"
        assert host(dut, "msctur", rb"MSCTUR (\d) [^\r\n]*").group(1) == b"1"
    m = host(dut, "msc", rb"MSC (\d) (\S+) (.+) (\d+) (\d+)", timeout=20)
    assert m.group(1) == b"1" and (int(m.group(4)), int(m.group(5))) == (16, 512)
    # Unit 0 stays ready meanwhile.
    assert host(dut, "msclun 0", rb"MSCLUN (\d)").group(1) == b"1"
    assert host(dut, "msctur", rb"MSCTUR (\d) [^\r\n]*").group(1) == b"1"
    # A read the device fails: its data stage stalls, the host clears the halt, takes the failed CSW and the
    # sense, and the next reads and writes work. (TinyUSB's device reports 02/3A/00 for any failed read: it
    # overwrites the sense the callback sets.)
    assert host(dut, "mscrd 13", rb"MSCRD (\d) (\w\w \w\w \w\w)", timeout=20).group(1, 2) == (b"0", b"02 3a 00")
    # mscLastSense(): the sense mscrd 13 took, without asking the drive again
    assert host(dut, "msclast", rb"MSCLAST (\d) (\w\w \w\w \w\w)").group(1, 2) == (b"1", b"02 3a 00")
    assert host(dut, "mscrd 12", rb"MSCRD (\d) [^\r\n]*", timeout=20).group(1) == b"1"
    assert host(dut, "mscraw 6", rb"MSCRAW (\d)", timeout=20).group(1) == b"1"

    # MIDI, host to device: control change, program change, pitch bend, SysEx (USB-MIDI packets as sent).
    device(peer, "midilast", rb"MIDILAST \w*")
    assert host(dut, "midicc 1 7 100", rb"MIDIOUT (\d)").group(1) == b"1"
    assert host(dut, "midipc 2 5", rb"MIDIOUT (\d)").group(1) == b"1"
    assert host(dut, "midipb 3 8192", rb"MIDIOUT (\d)").group(1) == b"1"
    assert host(dut, "midisx f0010203f7", rb"MIDIOUT (\d)").group(1) == b"1"
    packets = device(peer, "midilast", rb"MIDILAST (\w*)").group(1).decode()
    assert packets == "0bb10764" + "0cc20500" + "0ee30040" + "04f00102" + "0603f700"
    # Device to host: the same kinds, decoded.
    device(peer, "midiraw 0bb40a7f0cc5090006f0f700", rb"MIDIRAW 1")
    dut.expect(rb"H MIDI 11 b4 10 127", timeout=5)
    dut.expect(rb"H MIDI 12 c5 9 0", timeout=5)
    dut.expect(rb"H MIDI 6 f0 247 0", timeout=5)

    # Vendor bulk across the packet boundary (63, 64, 65 and 128 bytes), echoed whole.
    for size in (63, 64, 65, 128):
        data = bytes((i * 7 + size) & 0xFF for i in range(size)).hex()
        assert host(dut, "vend " + data, rb"VEND (\w*)").group(1).decode() == data, size

    # getHostDeviceAddresses() lists the peer's address; the vendor endpoints vendorOpen() took (an OUT and an IN);
    # no CDC port here, so serialOutPacketSize() is 0
    m = host(dut, "epinfo", rb"EPINFO ([\d,]+) (\w\w) (\w\w) (\d+)")
    assert str(dev["address"]).encode() in m.group(1).split(b","), m.group(0)
    out_ep, in_ep = int(m.group(2), 16), int(m.group(3), 16)
    assert out_ep and not out_ep & 0x80 and in_ep & 0x80, m.group(0)
    assert m.group(4) == b"0"

    # The vendor request OUT, with its value, index and data.
    assert host(dut, "vreqout 0x11 0x1234 0x0002 c0ffee", rb"VREQOUT (\d)").group(1) == b"1"
    assert device(peer, "vlast", rb"VLAST (\d+) (\d+) (\w*)").group(1, 2, 3) == (b"4660", b"2", b"c0ffee")

    # The card reader: a card present, powered, an Escape echoed, powered off.
    m = host(dut, "ccid", rb"CCID (\d) (\w*)", timeout=15)
    assert m.group(1) == b"1"
    assert host(dut, "ccidstatus", rb"CCIDSTATUS (\d) \d+ (\d) (\d)").group(1, 2, 3) == (b"1", b"1", b"1")
    assert host(dut, "ccidesc 0a0b0c", rb"CCIDESC (\d) (\w*)").group(1, 2) == (b"1", b"0a0b0c")
    # EspUsbHost's ccidSlotCount() / ccidMessage() / ccidAbort(): one slot; GetParameters (0x6C) passed through as a
    # raw message, its RDR_to_PC_Parameters (0x82) back: T=0's 5 bytes (the Pico) or T=1's 7 (the CH32RV peer),
    # Fi/Di 0x11 either way; ABORT's class request naming the bSeq the PC_to_RDR_Abort then carries (the peer
    # answers the Abort only when they match)
    assert host(dut, "ccidslots", rb"CCIDSLOTS (\d+)").group(1) == b"1"
    m = host(dut, "ccidmsg 6c", rb"CCIDMSG (\d) (\w\w) (\w\w) (\w\w) (\w*)")
    assert m.group(1, 2) == (b"1", b"82") and m.group(5) in (b"1100000a00", b"1110004d00fe00"), m.group(0)
    assert host(dut, "ccidabort", rb"CCIDABORT (\d)").group(1) == b"1"
    assert host(dut, "ccidesc 0d0e", rb"CCIDESC (\d) (\w*)").group(1, 2) == (b"1", b"0d0e")
    assert host(dut, "ccidoff", rb"CCIDOFF (\d)").group(1) == b"1"
    assert host(dut, "ccidstatus", rb"CCIDSTATUS (\d) \d+ (\d) (\d)").group(1, 2, 3) == (b"1", b"1", b"0")
    # The card taken out and put back: NotifySlotChange both ways, and the slot follows.
    device(peer, "card 0", rb"CARD 0")
    dut.expect(rb"H CARD out", timeout=5)
    assert host(dut, "ccidpresent", rb"CCIDPRESENT (\d)").group(1) == b"0"
    assert host(dut, "ccid", rb"CCID (\d) \w*", timeout=15).group(1) == b"0"
    device(peer, "card 1", rb"CARD 1")
    dut.expect(rb"H CARD in", timeout=5)
    assert host(dut, "ccidpresent", rb"CCIDPRESENT (\d)").group(1) == b"1"
    assert host(dut, "ccid", rb"CCID (\d) \w*", timeout=15).group(1) == b"1"
