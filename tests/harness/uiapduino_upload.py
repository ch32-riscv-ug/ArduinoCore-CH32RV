"""The upload of a UIAPduino Pro Micro CH32V003 through an OEP probe's SWIO (pytest_arduino_cli_upload, ahead of
arduino-cli upload).

The board's own USB goes to the PC and is its power. A plain `ch32rv flash` resets the chip before it writes, and that
reset drops D- for a moment: the hub reports the board unplugged and plugged in again, the kernel's hub driver tries to
enumerate the halted chip, and halfway through its retries it switches the port's power off for about 0.2 s - the board
resets (POR) in the middle of the write, which then fails (2026-12-02, usbmon on the hub: 5 writes of 7 hit the power
cycle, every one failed with PORRSTF set; claiming the hub's port, clearing its PORT_ENABLE or unbinding usbhid did not
stop the kernel). Halted where it runs, with no reset, the hub sees nothing. So the sketch is written with ch32rv 0.48's
`--before halt` (the watchdogs frozen while halted, interrupts off while its loader runs) and then reset to run.
A sketch that does not answer on USB (CH32_TEST_UIAPDUINO_NO_USB) has that power cycle ahead of it: the host tries to
enumerate the board, cuts its power about 0.8 s after the start and gives up 2.5 s after it. The test begins after that.
Until 2026-12-02 this wrote an image of zeros first and claimed and disabled the hub's port, which only made the
failure less frequent.
"""
import os
import pathlib
import subprocess
import time

import pytest

from harness.workspace import tool_paths

CHIP = "CH32V003F4U6"
TRIES = 3
HOST_GIVES_UP_S = 4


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
    log = []
    for attempt in range(1, TRIES + 1):
        # RMVF first (a memory write: no reset): a PINRSTF left from a RESET-pin entry (the hid case) keeps a
        # bootloader that stays on it (the factory one, and the one in docs) there after every later reset.
        run([tool, "write", "word:0x01000000", "--at", "0x40021024", "--chip", CHIP, "--non-interactive",
             "--probe", port], log)
        code = run([tool, "flash", str(elf), "--chip", CHIP, "--before", "halt", "--reset", "run",
                    "--non-interactive", "--progress", "none", "--probe", port], log)
        print(f"uiapduino upload attempt {attempt}: exit {code}\n" + log[-1], flush=True)
        if code == 0:
            if os.environ.get("CH32_TEST_UIAPDUINO_NO_USB") == "1":
                time.sleep(HOST_GIVES_UP_S)
            return True
        time.sleep(1)
    raise RuntimeError(f"UIAPduino upload failed {TRIES} times:\n" + "\n".join(log[-4:]))
