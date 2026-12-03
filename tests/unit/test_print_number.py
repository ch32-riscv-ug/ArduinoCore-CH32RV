"""Print::printNumber (cores/arduino/api/Print.cpp, patched: a 12-byte buffer for base 8 and up, bases 2 to 7 in a
function of their own) prints what upstream's does, on the host: print/print_number_cases.cpp, every base from 1 to
36 over the edges of an unsigned long (the host's: 64-bit, so the buffer sizes are tried at their widest too)."""
import pathlib
import shutil
import subprocess

import pytest

REPO = pathlib.Path(__file__).resolve().parents[2]
CORE = REPO / "cores/arduino"
CASES = pathlib.Path(__file__).with_name("print") / "print_number_cases.cpp"


def test_print_number(tmp_path):
    cxx = shutil.which("c++") or shutil.which("g++")
    if not cxx:
        pytest.skip("no host C++ compiler")
    exe = tmp_path / "print_number_cases"
    subprocess.run([cxx, "-std=c++17", "-O2", f"-I{CORE}", f"-I{CORE / 'api'}", str(CASES),
                    str(CORE / "api/Print.cpp"), str(CORE / "api/String.cpp"), "-o", str(exe)], check=True)
    run = subprocess.run([str(exe)], capture_output=True, text=True)
    assert run.returncode == 0, run.stdout
    assert "failures 0" in run.stdout
