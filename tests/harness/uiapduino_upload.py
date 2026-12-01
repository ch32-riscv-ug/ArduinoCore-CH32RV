"""The upload of a UIAPduino Pro Micro CH32V003 through an OEP probe's SWIO (pytest_arduino_cli_upload, ahead of
arduino-cli upload). Two things break the plain upload there (2026-12-01):

- The board's own USB goes to the PC. A sketch on SerialSoftUSB is a device there; the probe halts it while writing,
  the PC's polls go unanswered, and the hub resets and power-cycles the port in the middle of the write. The hub's
  port is claimed (USBDEVFS_CLAIM_PORT, usbfs: no root) and disabled (PORT_ENABLE cleared) while the probe writes:
  claimed alone, the kernel still tried to enumerate the board and reset the port (4 of 4 writes through, 2026-12-02).
- A write longer than about a second fails (dmi faults, "rejected the request", pages left as they were) while the
  board's D- is low: the variant's initVariant() holds PD4 low (SE0, so the PC lists no device), and a halted
  SerialSoftUSB sketch has the hub resetting the port. Firmware 0.0.61 and 0.0.67 alike, ch32rv 0.32 to 0.46 alike;
  with D- released or driven high, and from a chip stopped in a trap, 4 KB write clean in 1.5 s (2026-12-01; the SWIO
  wire and the USB lines share the hub, see the port's note "SWIO sometimes drops while the USB talks to the PC").
  So a short image of zeros (a trap at the reset vector: D- left to its pull-up) is written first and the chip reset
  onto it, then the sketch.
"""
import ctypes
import fcntl
import os
import pathlib
import struct
import subprocess
import tempfile
import time

import pytest

from harness import place as places
from harness.workspace import tool_paths

USBDEVFS_CLAIM_PORT = 0x80045518     # _IOR('U', 24, unsigned int)
USBDEVFS_RELEASE_PORT = 0x80045519   # _IOR('U', 25, unsigned int)


class _Ctrl(ctypes.Structure):
    _fields_ = [("bRequestType", ctypes.c_uint8), ("bRequest", ctypes.c_uint8), ("wValue", ctypes.c_uint16),
                ("wIndex", ctypes.c_uint16), ("wLength", ctypes.c_uint16), ("timeout", ctypes.c_uint32),
                ("data", ctypes.c_void_p)]


USBDEVFS_CONTROL = 0xC0000000 | (ctypes.sizeof(_Ctrl) << 16) | (ord("U") << 8)   # _IOWR('U', 0, ...)
SYSFS = pathlib.Path("/sys/bus/usb/devices")
CHIP = "CH32V003F4U6"
TRIES = 3


def soft_usb_ports(hub):
    """The ports of `hub` (sysfs name, as 3-2.4) the board's own USB may be on: those with a low-speed 1209 device (this
    core's soft USB or the board's bootloader) and those with none - a board whose enumeration keeps failing has no
    device, and the hub's resets of its port broke the probe's writes (2026-12-02). Ports with any other device (the
    OEP probes, 1209 too at full or high speed) are left alone."""
    out = []
    try:
        count = int((SYSFS / hub / "maxchild").read_text())
    except (OSError, ValueError):
        return out
    for port in range(1, count + 1):
        dev = SYSFS / f"{hub}.{port}"
        try:
            if not dev.exists() or ((dev / "idVendor").read_text().strip() == "1209" and
                                    (dev / "speed").read_text().strip() == "1.5"):
                out.append(port)
        except OSError:
            out.append(port)
    return out


class ClaimedPorts:
    def __init__(self, hub, ports):
        self.hub, self.ports, self.fd = hub, ports, None

    def __enter__(self):
        if self.ports:
            bus = int((SYSFS / self.hub / "busnum").read_text())
            dev = int((SYSFS / self.hub / "devnum").read_text())
            self.fd = os.open(f"/dev/bus/usb/{bus:03d}/{dev:03d}", os.O_RDWR)
            for port in self.ports:
                fcntl.ioctl(self.fd, USBDEVFS_CLAIM_PORT, struct.pack("I", port))
                # And disabled (ClearPortFeature PORT_ENABLE): claimed, the hub still tried to enumerate a trapped board
                # and reset its port over and over, and the write failed; disabled, the line stays quiet. The board
                # keeps its power; the next sketch that attaches (D- released after a hold) is enumerated again.
                try:
                    fcntl.ioctl(self.fd, USBDEVFS_CONTROL, _Ctrl(0x23, 1, 1, port, 0, 500, None))
                except OSError:
                    pass
        return self

    def __exit__(self, *exc):
        if self.fd is not None:
            for port in self.ports:
                try:
                    fcntl.ioctl(self.fd, USBDEVFS_RELEASE_PORT, struct.pack("I", port))
                except OSError:
                    pass
            os.close(self.fd)   # closing releases them too


def hub_of_probe(port):
    """The hub the OEP probe hangs from: the board's own USB is on another port of it (the bench's wiring)."""
    via = port.partition("?via=")[2]
    if not via.startswith("tty:"):
        return None
    topology = places.usb_device_of_tty(via[4:])[0]
    return topology.rsplit(".", 1)[0]


def run(command, log):
    result = subprocess.run(command, capture_output=True, text=True, timeout=180)
    log.append(" ".join(command))
    log.append(result.stdout + result.stderr)
    return result.returncode


@pytest.hookimpl(tryfirst=True)
def pytest_arduino_cli_upload(config, role, port, profile, fqbn, sketch_dir, build_path):
    # run_hardware.py names the board (the bench builds it as a CH32V003 by part, so the FQBN does not tell).
    if os.environ.get("CH32_TEST_UIAPDUINO") != "1" or role != "primary" or not str(port or "").startswith("oep://"):
        return None
    elf = next(iter(sorted(pathlib.Path(build_path).glob("*.ino.elf"))), None)
    if elf is None:
        raise FileNotFoundError(f"no .ino.elf in {build_path}")
    tool = str(tool_paths()[0])
    hub = hub_of_probe(port)
    log = []
    with tempfile.TemporaryDirectory() as tmp:
        trap = pathlib.Path(tmp) / "trap.bin"
        trap.write_bytes(bytes(64))
        for attempt in range(1, TRIES + 1):
            with ClaimedPorts(hub, soft_usb_ports(hub) if hub else []):
                # RMVF first: a PINRSTF left from a RESET-pin entry (the hid case) keeps a bootloader that stays on
                # it (the factory one, and the one in docs) there after every later reset, the probe's included.
                run([tool, "write", "word:0x01000000", "--at", "0x40021024", "--chip", CHIP, "--non-interactive",
                     "--probe", port], log)
                run([tool, "flash", str(trap), "--format", "bin", "--at", "0x08000000", "--erase", "sector",
                     "--chip", CHIP, "--reset", "run", "--non-interactive", "--progress", "none", "--probe", port], log)
                code = run([tool, "flash", str(elf), "--chip", CHIP, "--reset", "run", "--non-interactive",
                            "--progress", "none", "--probe", port], log)
            print(f"uiapduino upload attempt {attempt}: exit {code}\n" + log[-1], flush=True)
            if code == 0:
                return True
            time.sleep(1)
    raise RuntimeError(f"UIAPduino upload failed {TRIES} times:\n" + "\n".join(log[-4:]))
