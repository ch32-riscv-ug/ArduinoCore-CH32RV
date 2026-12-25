"""libraries/Preferences on the host: preferences/preferences_cases.cpp, the library's own source over a flash in memory
with the unit and page sizes of a series from each kind (64 B to 8 KiB units), against a model.

The power cut at any step of any write leaves the values as before or after it; the area made larger keeps them; every
call and what it refuses. On the chip: case preferences (tests/instrumented/preferences)."""
import pathlib
import re
import shutil
import subprocess

import pytest

REPO = pathlib.Path(__file__).resolve().parents[2]
CORE = REPO / "cores/arduino"
HERE = pathlib.Path(__file__).with_name("preferences")
SERIES = ("CH32V003", "CH32V103", "CH32V307", "CH32V407", "CH32H417")


@pytest.fixture(scope="module", params=SERIES)
def cases(request, tmp_path_factory):
    cxx = shutil.which("c++") or shutil.which("g++")
    if not cxx:
        pytest.skip("no host C++ compiler")
    exe = tmp_path_factory.mktemp("preferences") / request.param
    # HERE first: its Arduino.h stands in for the core's.
    subprocess.run([cxx, "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", "-no-pie", "-ffunction-sections",
                    "-Wl,--gc-sections", f"-DCH32RV_SERIES_{request.param}", f"-I{HERE}", f"-I{CORE}", f"-I{CORE / 'api'}",
                    str(HERE / "preferences_cases.cpp"), str(HERE / "area.cpp"), str(CORE / "api/String.cpp"),
                    "-o", str(exe)], check=True)

    def run(*arguments):
        done = subprocess.run([str(exe), *map(str, arguments)], capture_output=True, text=True, timeout=120)
        assert done.returncode == 0, done.stdout
        return done.stdout
    return run


def test_api(cases):
    assert cases("api") == "bad 0\n"


@pytest.mark.parametrize("units", [2, 8, 16])
def test_random_with_power_cuts(cases, units):
    out = cases("random", units, 2000, 1)
    kept = int(re.search(r"kept (\d+)", out).group(1))
    least, most = map(int, re.search(r"erases (\d+) (\d+)", out).groups())
    assert kept > 20, out                # cuts that left the values before
    assert least > 0 and most < 10 * least, out   # the units take turns


@pytest.mark.parametrize("units", [2, 8, 16])
def test_another_size(cases, units):
    assert "larger 40 " in cases("resize", units, 40, 1)
