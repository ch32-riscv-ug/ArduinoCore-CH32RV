"""softusb-hid: SerialSoftUSB and a keyboard on the UIAPduino's software USB (libraries/CH32RVSoftUsbDevice).

A composite of two HID interfaces: the serial (interface 0, EP1) and a boot keyboard (interface 1, EP2). The host
takes both interfaces from the kernel first, so nothing the keyboard sends reaches this PC's input, and reads the
keyboard's endpoint all the time as the kernel's driver would. Over the serial it asks for key reports and checks
them as they arrive (the interrupt IN, its data toggle), then the class requests: SET_REPORT(output) (the LEDs),
GET_REPORT(input), SET_PROTOCOL / GET_PROTOCOL.
"""
import threading
import time

import pytest

usb_core = pytest.importorskip("usb.core")
usb_util = pytest.importorskip("usb.util")


def _crc16(data):
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return (~crc) & 0xFFFF


def _find(deadline):
    while time.monotonic() < deadline:
        for dev in usb_core.find(find_all=True):
            try:
                if dev.product == "SerialSoftUSB" and dev.get_active_configuration().bNumInterfaces == 2:
                    return dev
            except (usb_core.USBError, ValueError):
                pass
        time.sleep(0.2)
    return None


class Link:
    """The HID serial's frames (libraries/CH32RVSoftUsbDevice/src/SerialSoftUSB.h), one command at a time."""

    def __init__(self, dev):
        self.dev, self.s, self.a = dev, 0, 1

    def get(self):
        try:
            f = bytes(self.dev.ctrl_transfer(0xA1, 0x01, 0x0300, 0, 64, timeout=100))
        except usb_core.USBError:
            return None
        return f if len(f) == 64 and _crc16(f[:62]) == int.from_bytes(f[62:], "little") else None

    def set(self, payload):
        body = bytes([(self.s << 5) | (self.a << 4), len(payload), 0]) + payload + bytes(59 - len(payload))
        try:
            self.dev.ctrl_transfer(0x21, 0x09, 0x0300, 0, body + _crc16(body).to_bytes(2, "little"), timeout=100)
        except usb_core.USBError:
            pass

    def start(self):
        for _ in range(100):
            f = self.get()
            if f:
                self.s, self.a = 1 - ((f[0] >> 4) & 1), 1 - ((f[0] >> 5) & 1)
                break
        else:
            pytest.fail("no valid frame from the device")
        quiet = time.monotonic() + 0.5           # what it held: drained, acknowledged (empty frames keep coming)
        while time.monotonic() < quiet:
            self.set(b"")
            f = self.get()
            if f and ((f[0] >> 5) & 1) != self.a:
                self.a ^= 1
                if f[1]:
                    quiet = time.monotonic() + 0.5

    def ask(self, command, wait=5.0):
        sent, line, until = False, b"", time.monotonic() + wait
        while time.monotonic() < until:
            self.set(b"" if sent else command)
            f = self.get()
            if not f:
                continue
            if not sent and ((f[0] >> 4) & 1) == self.s:
                sent = True
                self.s ^= 1
            if ((f[0] >> 5) & 1) != self.a:
                self.a ^= 1
                line += f[3:3 + f[1]]
                if line.endswith(b"\n"):
                    self.set(b"")                # its acknowledgement
                    return line.decode().split()
        pytest.fail(f"no answer to {command!r} (got {line!r})")


def test_softusb_hid_keyboard(dut):
    dev = _find(time.monotonic() + 15)
    assert dev is not None, "no 2-interface USB device named SerialSoftUSB came within 15 s"
    attached = [i for i in (1, 0) if dev.is_kernel_driver_active(i)]
    for i in attached:                           # the keyboard first: off this PC's input before anything is sent
        dev.detach_kernel_driver(i)
    reports, stop = [], threading.Event()

    def poll():
        while not stop.is_set():
            try:
                reports.append(bytes(dev.read(0x82, 8, timeout=50)))
            except usb_core.USBError:
                pass

    reader = threading.Thread(target=poll, daemon=True)
    reader.start()
    try:
        link = Link(dev)
        link.start()
        time.sleep(0.1)
        reports.clear()
        assert link.ask(b"k") == ["k", "1", "1"]
        time.sleep(0.1)
        assert [r.hex() for r in reports] == ["0000680000000000", "0000000000000000", "0100690000000000",
                                               "0000000000000000"], "the key reports, in order, each once"
        dev.ctrl_transfer(0x21, 0x09, 0x0200, 1, bytes([0x05]), timeout=200)   # SET_REPORT(output): Num, Scroll
        assert link.ask(b"l") == ["l", "5", "1"]
        assert bytes(dev.ctrl_transfer(0xA1, 0x01, 0x0100, 1, 8, timeout=200)) == bytes(8)   # GET_REPORT(input)
        dev.ctrl_transfer(0x21, 0x0B, 0x0000, 1, b"", timeout=200)             # SET_PROTOCOL(boot)
        assert bytes(dev.ctrl_transfer(0xA1, 0x03, 0x0000, 1, 1, timeout=200)) == b"\x00"
        assert link.ask(b"l") == ["l", "5", "0"]
        dev.ctrl_transfer(0x21, 0x0B, 0x0001, 1, b"", timeout=200)             # back to the report protocol
    finally:
        stop.set()
        reader.join(1)
        usb_util.dispose_resources(dev)
        for i in reversed(attached):
            try:
                dev.attach_kernel_driver(i)
            except usb_core.USBError:
                pass
