"""softusb: SerialSoftUSB on the UIAPduino (its own USB to the PC), as libraries/CH32RVSoftUsbDevice/README.md describes it.

The board is flashed through its debug probe with an echo (tests/sketch_support/softusb). The host finds the HID by its
product string, polls the 64-byte feature report as frames (SET then GET; sequence, acknowledgement, receive room,
CRC-16) and checks that what it sent comes back whole. The hub's transaction translator loses some control transfers;
the frames' resending is what the case measures, so every byte must arrive.
"""
import os
import random
import time

import pytest

usb_core = pytest.importorskip("usb.core")

ECHO_BYTES = 8000
# The sketch's USB serial number: this build's id (another software-USB board on the bench has its own).
SERIAL = os.environ.get("CH32_TEST_BUILD_ID", "0001")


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
                if dev.product == "softusb-test" and dev.serial_number == SERIAL:
                    return dev
            except (usb_core.USBError, ValueError):
                pass
        time.sleep(0.2)
    return None


class Link:
    def __init__(self, dev):
        self.dev = dev
        self.s = 0
        self.a = 1
        self.errors = 0

    def get(self):
        try:
            f = bytes(self.dev.ctrl_transfer(0xA1, 0x01, 0x0300, 0, 64, timeout=50))
        except usb_core.USBError:
            self.errors += 1
            return None
        if len(f) != 64 or f[1] > 59 or _crc16(f[:62]) != int.from_bytes(f[62:], "little"):
            self.errors += 1
            return None
        return f

    def set(self, payload):
        body = bytes([(self.s << 5) | (self.a << 4), len(payload), 0]) + payload + bytes(59 - len(payload))
        try:
            self.dev.ctrl_transfer(0x21, 0x09, 0x0300, 0, body + _crc16(body).to_bytes(2, "little"), timeout=50)
        except usb_core.USBError:
            self.errors += 1


def test_softusb_echo(dut, record_property):
    dev = _find(time.monotonic() + 15)
    assert dev is not None, "no USB device named softusb-test came within 15 s"
    # The sketch's CH32RVSoftUsbDeviceConfig: its strings made from ASCII, the default manufacturer.
    assert dev.manufacturer == "ch32-riscv-ug"
    detached = dev.is_kernel_driver_active(0)
    if detached:
        dev.detach_kernel_driver(0)
    try:
        _echo(dev, record_property)
    finally:
        # The HID driver back: without it the board has no hidraw node, and ch32rv (its monitor, the IDE's port
        # list) does not see the HID serial until it is plugged in again (2026-12-03).
        if detached:
            # pyusb claimed the interface for the class requests: released first, or the kernel will not take it.
            import usb.util
            usb.util.dispose_resources(dev)
            dev.attach_kernel_driver(0)


def _echo(dev, record_property):
    link = Link(dev)
    # Start from the device's numbers (the posted frame counts as new), then drain what it held.
    for _ in range(100):
        f = link.get()
        if f:
            link.s, link.a = 1 - ((f[0] >> 4) & 1), 1 - ((f[0] >> 5) & 1)
            break
    else:
        pytest.fail("no valid frame from the device")
    empty = 0
    deadline = time.monotonic() + 10
    while empty < 10 and time.monotonic() < deadline:
        link.set(b"")
        f = link.get()
        if f is None:
            continue
        ds = (f[0] >> 5) & 1
        if ds != link.a:
            link.a = ds
            empty = 0 if f[1] else empty + 1
        else:
            empty += 1
    data = bytes(random.Random(os.getpid()).randrange(256) for _ in range(ECHO_BYTES))
    sent, pending, room, got = 0, b"", 0, bytearray()
    t0 = time.monotonic()
    while len(got) < len(data) and time.monotonic() - t0 < 60:
        link.set(pending)
        f = link.get()
        if f is None:
            continue
        ds, da = (f[0] >> 5) & 1, (f[0] >> 4) & 1
        if ds != link.a:
            got += f[3:3 + f[1]]
            link.a = ds
        room = f[2]
        if pending and da == link.s:
            sent += len(pending)
            link.s ^= 1
            pending = b""
        if not pending and sent < len(data):
            pending = data[sent:sent + min(59, room)]
    elapsed = time.monotonic() - t0
    record_property("bytes_per_second", round(len(got) / elapsed) if elapsed else 0)
    record_property("transfer_errors", link.errors)
    assert bytes(got) == data, f"echo: {len(got)} of {len(data)} bytes back, first difference at " \
        f"{next((i for i in range(min(len(got), len(data))) if got[i] != data[i]), min(len(got), len(data)))}"
