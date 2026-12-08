"""softusb-upload: an upload through the running sketch's software USB, as the IDE does it, with no button.

The board is flashed first through its debug probe with SerialSoftUSB's echo (tests/sketch_support/softusb), whose
device carries CH32RVSoftUsbDevice's DFU runtime. Then arduino-cli uploads the same image to the sketch's
ch32rv-hid://<topology> port through the platform's recipe: ch32rv sends DFU_DETACH, the board restarts into its HID
bootloader at the same position (1209:b803: the UIAPduino's; 1209:b003: rv003usb's), and the image goes in there. The
bootloader must show up at that position during the upload, and the sketch must come back after it, as this build,
with its echo working.
"""
import json
import pathlib
import subprocess
import sys
import threading
import time

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import softusb_link   # staged beside the test (run_hardware.py)

ECHO_BYTES = 600
BOOTLOADERS = {("1209", "b803"), ("1209", "b003")}


def _ids(sysfs):
    try:
        return ((sysfs / "idVendor").read_text().strip(), (sysfs / "idProduct").read_text().strip())
    except OSError:
        return None


def _elf_dir(case_dir):
    elves = sorted(case_dir.rglob("*.ino.elf"))
    assert elves, f"no built image under {case_dir}"
    return elves[0].parent


def test_softusb_upload(dut, record_property):
    case_dir = pathlib.Path(__file__).parent
    settings = json.loads(case_dir.joinpath("case.json").read_text())
    dev = softusb_link.find(time.monotonic() + 15)
    assert dev is not None, "no USB device named softusb-test came within 15 s"
    position = softusb_link.topology(dev)
    sysfs = pathlib.Path("/sys/bus/usb/devices") / position
    devnum = (sysfs / "devnum").read_text().strip()
    seen, stop = [], threading.Event()

    def watch():                                 # what the position holds while the upload runs
        while not stop.is_set():
            ids = _ids(sysfs)
            if ids and (not seen or seen[-1] != ids):
                seen.append(ids)
            time.sleep(0.01)

    watcher = threading.Thread(target=watch, daemon=True)
    watcher.start()
    port = f"ch32rv-hid://{position}"
    command = ["arduino-cli", "upload", "-p", port, "-l", "ch32rv-hid", "-b", settings["target"]["fqbn"],
               "--input-dir", str(_elf_dir(case_dir)), str(case_dir)]
    try:
        t0 = time.monotonic()
        done = subprocess.run(command, capture_output=True, text=True, timeout=180)
        record_property("upload_seconds", round(time.monotonic() - t0, 1))
    finally:
        stop.set()
        watcher.join(1)
    out = done.stdout + done.stderr
    record_property("upload", out.strip().splitlines()[-1] if out.strip() else "")
    assert done.returncode == 0, f"upload to {port} failed:\n{out}"
    assert BOOTLOADERS & set(seen), f"no HID bootloader at {position} during the upload (the position held {seen}):\n{out}"

    again = softusb_link.find(time.monotonic() + 15)
    assert again is not None, f"the sketch did not come back after the upload to {port}:\n{out}"
    assert softusb_link.topology(again) == position
    assert (sysfs / "devnum").read_text().strip() != devnum, "the device was not enumerated again"
    data, got = softusb_link.echo(again, ECHO_BYTES)
    assert got == data, f"echo after the upload: {len(got)} of {len(data)} bytes back, first difference at " \
        f"{softusb_link.first_difference(got, data)}"
