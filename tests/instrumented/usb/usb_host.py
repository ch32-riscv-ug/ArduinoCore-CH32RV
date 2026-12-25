"""The test host side of the USB device contracts, on this PC: sysfs for presence, pyusb and the tty
for traffic. A host microcontroller (a Pico on the bench, later) replaces this module and nothing
else."""
import glob
import os
import pathlib
import struct
import time

import serial
import usb.core
import usb.util

APP = ("1209", "0001")
# The CH32X035 factory bootloader: 1a86:55e0 on the F8U6, 4348:55e0 on the C8T6.
ISP = frozenset({("1a86", "55e0"), ("4348", "55e0")})


SYSFS = pathlib.Path("/sys/bus/usb/devices")
SPEEDS = {"1.5": "LS", "12": "FS", "480": "HS"}     # sysfs' speed, Mbit/s; the faster ones are SuperSpeed


def link_of(topology, sysfs=SYSFS):
    """How this PC reaches the device at `topology`: its link's speed and the hubs from the root port on, as the
    records name them (fs, hs-stt, hs-mtt; ss: a USB3 hub's SuperSpeed side), "HS via hs-mtt, hs-stt". A test leaves
    it in its junit file (usb_link); coverage.py makes it part of the USB table's rows."""
    def speed(name):
        return SPEEDS.get((sysfs / name / "speed").read_text().strip(), "SS")
    hubs = []
    path = topology
    while "." in path:
        path = path.rpartition(".")[0]
        kind = speed(path)
        if kind == "HS":    # bDeviceProtocol 2: a transaction translator per port (USB 2.0, 11.23.1)
            kind = "hs-mtt" if (sysfs / path / "bDeviceProtocol").read_text().strip() == "02" else "hs-stt"
        hubs.insert(0, kind.lower())
    return speed(topology) + (" via " + ", ".join(hubs) if hubs else "")


class PcUsbHost:
    """The test host side, on this PC: sysfs for presence, pyusb and the tty for traffic."""

    def __init__(self, topology):
        self.topology = topology
        self.sysfs = pathlib.Path("/sys/bus/usb/devices") / topology

    @classmethod
    def by_serial(cls, serial, timeout=15):
        """The DUT's own USB port, found by its device's serial (CH32RVUsbDevice's default is the chip's UID, which
        the bench reads from the chip): where it is on this host's USB tree is not configured anywhere. The topology
        stays the port's through ISP modes and replugs, whatever they report as serial."""
        root = pathlib.Path("/sys/bus/usb/devices")
        deadline = time.monotonic() + timeout
        while True:
            hits = []
            for dev in root.glob("*"):
                try:
                    if (dev / "serial").read_text().strip().upper() == serial.upper():
                        hits.append(dev.name)
                except OSError:
                    pass
            if len(hits) == 1:
                return cls(hits[0])
            if len(hits) > 1:
                raise RuntimeError(f"USB serial {serial} on several devices: {hits}")
            if time.monotonic() >= deadline:
                raise RuntimeError(f"no USB device with serial {serial} (the DUT's UID) within {timeout} s: "
                                   "is the DUT's USB connected to this host, as the record's usb says?")
            time.sleep(0.1)

    def ids(self):
        try:
            return ((self.sysfs / "idVendor").read_text().strip(), (self.sysfs / "idProduct").read_text().strip())
        except OSError:
            return None

    def devnum(self):
        try:
            return int((self.sysfs / "devnum").read_text())
        except OSError:
            return None

    def wait_ids(self, wanted, timeout):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            ids = self.ids()
            if ids == wanted or (isinstance(wanted, frozenset) and ids in wanted):
                return True
            time.sleep(0.02)
        return False

    def wait_gone(self, wanted, timeout):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if self.ids() != wanted:
                return True
            time.sleep(0.02)
        return False

    def device(self, timeout=2):
        """The application device at this port, through libusb. libusb learns of a new device from udev, after sysfs
        shows it: right after an enumeration (which wait_ids() sees in sysfs) its list can still lack the device, so
        look again for up to `timeout` seconds (2026-11-25: restart rounds failed on that gap, the kernel had the
        device at SuperSpeed)."""
        bus, ports = self.topology.split("-", 1)
        path = tuple(int(p) for p in ports.split("."))
        deadline = time.monotonic() + timeout
        while True:
            for dev in usb.core.find(find_all=True, idVendor=0x1209, idProduct=0x0001):
                if dev.bus == int(bus) and dev.port_numbers == path:
                    return dev
            if time.monotonic() >= deadline:
                raise AssertionError("application device not found at " + self.topology)
            time.sleep(0.05)

    def wait_reenumerated(self, devnum, timeout):
        """True once the port holds a device numbered other than `devnum` (the one before a reset): the host saw the
        old one go and enumerated again. Until then sysfs still describes the old device."""
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            now = self.devnum()
            if now is not None and now != devnum:
                return True
            time.sleep(0.02)
        return False

    def product(self):
        try:
            return (self.sysfs / "product").read_text().strip()
        except OSError:
            return ""

    def tty(self, timeout=5):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            nodes = sorted(glob.glob(str(self.sysfs) + "/*/tty/tty*"))
            if nodes:
                node = "/dev/" + os.path.basename(nodes[0])
                if os.access(node, os.R_OK | os.W_OK):
                    return node
            time.sleep(0.05)
        raise AssertionError("no accessible CDC tty under " + self.topology)

    def interfaces(self):
        dev = self.device()
        return [(i.bInterfaceNumber, i.bInterfaceClass, i.bInterfaceSubClass, i.bInterfaceProtocol)
                for i in dev.get_active_configuration()]

    def claimed(self, numbers):
        """Detach the kernel drivers of these interfaces for the duration of a with-block."""
        host = self

        class Claim:
            def __enter__(self):
                self.dev = host.device()
                self.numbers = numbers
                for n in numbers:
                    if self.dev.is_kernel_driver_active(n):
                        self.dev.detach_kernel_driver(n)
                return self.dev

            def __exit__(self, *exc):
                usb.util.dispose_resources(self.dev)
                for n in self.numbers:
                    try:
                        self.dev.attach_kernel_driver(n)
                    except usb.core.USBError:
                        pass

        return Claim()

    def net_interface(self, timeout=10):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            names = sorted(glob.glob(str(self.sysfs) + "/*/net/*"))
            if names:
                return NetInterface(os.path.basename(names[0]))
            time.sleep(0.1)
        raise AssertionError("no network interface under " + self.topology)

    def dfu_detach(self):
        # Right after a reconnect the kernel may still be resetting and re-verifying the device;
        # look it up again rather than fail on a handle that is about to go stale.
        for attempt in range(20):
            try:
                dev = self.device()
                itf = next(i.bInterfaceNumber for i in dev.get_active_configuration()
                           if (i.bInterfaceClass, i.bInterfaceSubClass) == (0xFE, 0x01))
                break
            except (usb.core.USBError, AssertionError):
                if attempt == 19:
                    raise
                time.sleep(0.5)
        try:
            dev.ctrl_transfer(0x21, 0, 1000, itf, None, timeout=1000)
        except usb.core.USBError:
            pass   # the status stage often reads as a STALL; the reset is what counts
        finally:
            usb.util.dispose_resources(dev)

    def touch1200(self):
        port = serial.Serial(self.tty(), 1200)
        port.close()


def interface(dev, cls, sub=None):
    for i in dev.get_active_configuration():
        if i.bInterfaceClass == cls and (sub is None or i.bInterfaceSubClass == sub):
            return i
    raise AssertionError(f"no interface of class {cls:#x}")


def endpoints(itf):
    return (next(e for e in itf if e.bEndpointAddress & 0x80), next(e for e in itf if not e.bEndpointAddress & 0x80))


class NetInterface:
    """A network interface the host made for the device (sysfs only: no root needed)."""

    def __init__(self, name):
        self.path = pathlib.Path("/sys/class/net") / name

    def address(self):
        return (self.path / "address").read_text().strip()

    def rx_packets(self):
        return int((self.path / "statistics/rx_packets").read_text())

    def wait_up(self, timeout):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if (self.path / "operstate").read_text().strip() in ("up", "unknown"):
                return True
            time.sleep(0.1)
        return False


class BulkOnly:
    """SCSI over mass-storage bulk-only transport."""

    def __init__(self, itf):
        self.ep_in, self.ep_out = endpoints(itf)
        self.tag = 1

    def command(self, cb, length=0, data=None):
        self.tag += 1
        direction = 0x00 if data is not None else 0x80
        cbw = struct.pack("<4sIIBBB", b"USBC", self.tag, len(data) if data is not None else length,
                          direction, 0, len(cb)) + cb.ljust(16, b"\0")
        self.ep_out.write(cbw, timeout=2000)
        payload = b""
        if data is not None:
            self.ep_out.write(data, timeout=2000)
        elif length:
            while len(payload) < length:
                payload += bytes(self.ep_in.read(length - len(payload), timeout=2000))
        csw = bytes(self.ep_in.read(13, timeout=2000))
        signature, tag, _residue, status = struct.unpack("<4sIIB", csw)
        assert signature == b"USBS" and tag == self.tag, csw
        return status, payload

    def read(self, lba, count=1):
        status, data = self.command(struct.pack(">BBIBHB", 0x28, 0, lba, 0, count, 0), 512 * count)
        assert status == 0
        return data

    def write(self, lba, data):
        status, _ = self.command(struct.pack(">BBIBHB", 0x2A, 0, lba, 0, len(data) // 512, 0), data=data)
        assert status == 0
