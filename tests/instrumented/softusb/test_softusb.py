"""softusb: SerialSoftUSB on the UIAPduino (its own USB to the PC), as libraries/CH32RVSoftUsbDevice/README.md describes it.

The board is flashed through its debug probe with an echo (tests/sketch_support/softusb). The host finds the HID by its
product string, polls the 64-byte feature report as frames (SET then GET; sequence, acknowledgement, receive room,
CRC-16) and checks that what it sent comes back whole. The hub's transaction translator loses some control transfers;
the frames' resending is what the case measures, so every byte must arrive.
"""
import pathlib
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import softusb_link   # staged beside the test (run_hardware.py)

ECHO_BYTES = 8000


def test_softusb_echo(dut, record_property):
    dev = softusb_link.find(time.monotonic() + 15)
    assert dev is not None, "no USB device named softusb-test came within 15 s"
    # The sketch's CH32RVSoftUsbDeviceConfig: its strings made from ASCII, the default manufacturer.
    assert dev.manufacturer == "ch32-riscv-ug"
    data, got = softusb_link.echo(dev, ECHO_BYTES, record_property)
    assert got == data, f"echo: {len(got)} of {len(data)} bytes back, first difference at " \
        f"{softusb_link.first_difference(got, data)}"
