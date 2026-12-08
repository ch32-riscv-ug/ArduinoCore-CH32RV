"""softusb-hid / -mouse / -gamepad / -consumer / -system / -custom: SerialSoftUSB and one HID class on the UIAPduino's
software USB (libraries/CH32RVSoftUsbDevice; the sketch's build flag picks the class).

A composite of two HID interfaces: the serial (interface 0, EP1) and the class (interface 1, EP2), then the device's own
DFU runtime (interface 2, no endpoint, named CH32RV: DFU_DETACH restarts it into its bootloader). The host takes both
interfaces from the kernel first, so nothing the class sends reaches this PC's input, and reads the class's endpoint
all the time as the kernel's driver would. Over the serial it asks for the class's reports and checks them as they
arrive (the interrupt IN, its data toggle), then the class requests: SET_REPORT(output) (a keyboard's LEDs),
GET_REPORT(input), SET_PROTOCOL / GET_PROTOCOL (a boot mouse's 3-byte reports).
"""
import os
import threading
import time

import pytest

usb_core = pytest.importorskip("usb.core")
usb_util = pytest.importorskip("usb.util")

# The sketch's USB serial number: this build's id (another software-USB board on the bench has its own).
SERIAL = os.environ.get("CH32_TEST_BUILD_ID", "0001")
DFU_GUID = "{CD664B38-5621-4F4C-8586-F0D34B2AF93C}"   # CH32RV_USB_DFU_RUNTIME_GUID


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
                if (dev.product == "softusb-test" and dev.serial_number == SERIAL
                        and dev.get_active_configuration().bNumInterfaces == 3):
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


# The class by its report descriptor's length (wDescriptorLength) -> its reports for the sketch's 'r', in order, and
# its interface's (bInterfaceSubClass, bInterfaceProtocol).
REPORTS = {
    63: (["0000680000000000", "0000000000000000", "0100690000000000", "0000000000000000"], (1, 1)),   # keyboard
    52: (["0005fd01", "02000000", "00000000"], (1, 2)),                                            # mouse
    68: (["01fe03fc05fa1781", "0000000000000000"], (0, 0)),                                        # gamepad
    23: (["ff03", "0000"], (0, 0)),                                                                # consumer control
    21: (["03", "00"], (0, 0)),                                                                    # system control
    25: (["0701020304"], (0, 0)),                                                                  # custom (ID 7)
}


def test_softusb_hid(dut):
    dev = _find(time.monotonic() + 15)
    assert dev is not None, "no 3-interface USB device named softusb-test came within 15 s"
    dfu = dev.get_active_configuration()[(2, 0)]
    assert (dfu.bInterfaceClass, dfu.bInterfaceSubClass, dfu.bInterfaceProtocol, dfu.bNumEndpoints) == (0xFE, 1, 1, 0)
    assert usb_util.get_string(dev, dfu.iInterface) == "CH32RV"
    # The BOS points Windows at the Microsoft OS 2.0 set: WinUSB on the DFU interface with its DeviceInterfaceGUIDs
    # (CH32RV_USB_DFU_RUNTIME_GUID), without which ch32rv cannot open it on Windows.
    bos = bytes(dev.ctrl_transfer(0x80, 0x06, 0x0F00, 0, 33, timeout=200))
    length, code = bos[29] | bos[30] << 8, bos[31]
    ms = bytes(dev.ctrl_transfer(0xC0, code, 0, 7, length, timeout=500))
    assert len(ms) == length == ms[8] | ms[9] << 8
    assert ms[18:23] == bytes([8, 0, 2, 0, 2]), "the function subset names the DFU interface"
    assert b"WINUSB" in ms and DFU_GUID.encode("utf-16-le") in ms
    itf = dev.get_active_configuration()[(1, 0)]
    hid_desc = itf.extra_descriptors                 # the HID descriptor: its wDescriptorLength is bytes 7-8
    length = hid_desc[7] | hid_desc[8] << 8
    assert length in REPORTS, f"interface 1's report descriptor is {length} bytes"
    expected, boot = REPORTS[length]
    assert (itf.bInterfaceSubClass, itf.bInterfaceProtocol) == boot
    kind = boot if boot != (0, 0) else length
    attached = [i for i in (1, 0) if dev.is_kernel_driver_active(i)]
    for i in attached:                           # the class first: off this PC's input before anything is sent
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

    def take(command):
        time.sleep(0.1)
        reports.clear()
        assert link.ask(command) == ["r", "1", "1"]
        time.sleep(0.1)
        return [r.hex() for r in reports]

    try:
        report = bytes(dev.ctrl_transfer(0x81, 0x06, 0x2200, 1, length, timeout=200))
        assert len(report) == length, "GET_DESCRIPTOR(report) as long as the HID descriptor says"
        link = Link(dev)
        link.start()
        assert take(b"r") == expected, "the reports, in order, each once"
        # GET_REPORT(input): the state as it stands - the last report
        assert bytes(dev.ctrl_transfer(0xA1, 0x01, 0x0100, 1, 8, timeout=200)).hex() == expected[-1]
        leds = 0
        if kind == (1, 1):
            leds = 5
            dev.ctrl_transfer(0x21, 0x09, 0x0200, 1, bytes([leds]), timeout=200)   # SET_REPORT(output): Num, Scroll
        assert link.ask(b"l") == ["l", str(leds), "1"]
        dev.ctrl_transfer(0x21, 0x0B, 0x0000, 1, b"", timeout=200)             # SET_PROTOCOL(boot)
        assert bytes(dev.ctrl_transfer(0xA1, 0x03, 0x0000, 1, 1, timeout=200)) == b"\x00"
        assert link.ask(b"l") == ["l", str(leds), "0"]
        if kind == (1, 2):                       # the boot mouse: buttons, X, Y - no wheel
            assert take(b"r") == ["0005fd", "020000", "000000"]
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
