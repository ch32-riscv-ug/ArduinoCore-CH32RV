#!/usr/bin/env -S uv run --no-project --script
# /// script
# requires-python = ">=3.10"
# ///
"""Build one sketch with every value of every Tools menu of every board in boards.txt, against this working tree.

  uv run tools/index/build_menus.py <workdir> [--board CH32X035 ...] [--shard 1/4]

build_examples.py builds the examples with the default menus only, so a menu value that does not compile or link
is found by nobody but the user who picks it. Here a board's builds each take the next value of every menu at once
(the values of a short menu come round again), so there are only as many builds as the longest menu has values. When
one fails, its values are tried one at a time against the defaults, and the ones that fail are named; when none
does, the combination is.

A sketch that is too large for the part (the libc printf items on a 16 KB part) is tried again as a smaller one, twice.
The toolchain, ch32rv and the sketchbook are build_examples.py's. Exit status 1 when any build fails.
"""
import argparse
import os
import pathlib
import re
import shutil
import subprocess
import sys
import time

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

from build_examples import ARCH, PACKAGER, REPO, platform   # noqa: E402
from fetch_tools import DEFAULT_ROOT, env_defaults          # noqa: E402

MENU = re.compile(r"^(\w+)\.menu\.(\w+)\.(\w+)=", re.M)
TOO_LARGE = re.compile(r"will not fit in region|section size.*exceeds|too big|text section exceeds|data section exceeds|do not fit in this part's flash")
# With every USART menu at Off there is no Serial (CH32RV_SERIAL_COUNT 0).
NO_SERIAL = """#if CH32RV_SERIAL_COUNT == 0
class NoSerial : public Stream {
public:
  void begin(unsigned long) {}
  int printf(const char *, ...) { return 0; }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  size_t write(uint8_t c) override { last = c; return 1; }
  volatile uint8_t last;
} Serial;
#endif
"""
# What the menus act on: the serial port, Wire and SPI on the menus' pins, floats printed and read, the heap, the log.
LARGE = """#include <Wire.h>
#include <SPI.h>
""" + NO_SERIAL + """void setup() {
  Serial.begin(115200);
#ifdef SDA
  Wire.begin();
#endif
#ifdef MOSI
  SPI.begin();
#endif
}
void loop() {
  static float v;
  v += Serial.parseFloat();
  Serial.println(v, 2);
  Serial.printf("%.2f %d\\n", v, (int)millis());
  char text[16];
  snprintf(text, sizeof text, "%g", (double)v);
  float back = 0;
  sscanf(text, "%f", &back);
  String s(back);
  Serial.println(s);
  log_i("value %d", (int)v);
}
"""
SMALL = NO_SERIAL + """void setup() {
  Serial.begin(115200);
}
void loop() {
  Serial.println((float)millis(), 2);
  log_i("loop");
}
"""
# Where even that is over 16 KB (-O3 with the debug log).
TINY = NO_SERIAL + """void setup() {
  Serial.begin(115200);
}
void loop() {
  Serial.println(millis());
}
"""
SMALLER = {"large": "small", "small": "tiny"}


def menus() -> dict:
    """{board: {menu: [value, ...]}}, in boards.txt's order (the default first)."""
    out = {}
    for board, menu, value in MENU.findall((REPO / "boards.txt").read_text(encoding="utf-8")):
        out.setdefault(board, {}).setdefault(menu, []).append(value)
    return out


def rows(menu: dict, limit=None) -> list:
    """The combinations that take every value of every menu at least once."""
    return [{k: v[i % len(v)] for k, v in menu.items()} for i in range(max(map(len, menu.values())))][:limit]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("workdir", type=pathlib.Path)
    ap.add_argument("--board", action="append", help="only these boards (default: all)")
    ap.add_argument("--rows", type=int, help="only the first N combinations of each board (a quick look)")
    ap.add_argument("--shard", default="1/1", help="n/m: only every m-th combination, from the n-th")
    args = ap.parse_args()

    found = menus()
    unknown = set(args.board or ()) - set(found)
    if unknown:
        ap.error(f"not in boards.txt: {sorted(unknown)}")
    n, m = map(int, args.shard.split("/"))
    work_list = [(b, row) for b in found if not args.board or b in args.board
                 for row in rows(found[b], args.rows)][n - 1::m]
    boards = list(dict.fromkeys(b for b, _ in work_list))

    defaults = env_defaults(DEFAULT_ROOT)
    clang = os.environ.get("CH32_TOOLCHAIN_BIN") or defaults.get("CH32_TOOLCHAIN_BIN")
    tool = os.environ.get("CH32_CH32RV") or defaults.get("CH32_CH32RV")
    if not clang or not tool or shutil.which("arduino-cli") is None:
        print("needs arduino-cli on PATH and the pinned tools (tools/index/fetch_tools.py)", file=sys.stderr)
        return 2
    work = args.workdir.resolve()
    work.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, ARDUINO_DIRECTORIES_USER=str(platform(work)),
               ARDUINO_DIRECTORIES_DATA=str(work / "data"), ARDUINO_DIRECTORIES_DOWNLOADS=str(work / "downloads"))
    for name, text in (("large", LARGE), ("small", SMALL), ("tiny", TINY)):
        (work / name).mkdir(exist_ok=True)
        (work / name / f"{name}.ino").write_text(text, encoding="utf-8")

    def build(board, options, sketch):
        """The build's first error line, or None."""
        fqbn = f"{PACKAGER}:{ARCH}:{board}" + (":" + ",".join(f"{k}={v}" for k, v in options.items()) if options else "")
        proc = subprocess.run(["arduino-cli", "compile", "-b", fqbn,
                               "--build-property", f"compiler.path={clang}{os.sep}",
                               "--build-property", f"runtime.tools.ch32rv.path={pathlib.Path(tool).parent}",
                               "--build-path", str(work / "build" / board / sketch), str(work / sketch)],
                              env=env, text=True, capture_output=True)
        if proc.returncode == 0:
            return None
        lines = (proc.stdout + proc.stderr).splitlines()
        if sketch in SMALLER and any(TOO_LARGE.search(l) for l in lines):
            return build(board, options, SMALLER[sketch])
        return next((l for l in lines if "error" in l.lower()), lines[-1] if lines else "no output")

    failed, built, started = [], 0, time.monotonic()
    for board in boards:
        menu = found[board]
        bad = set()
        combinations = [row for b, row in work_list if b == board]
        for row in combinations:
            changed = {k: v for k, v in row.items() if v != menu[k][0]}
            built += 1
            error = build(board, changed, "large")
            if error is None:
                continue
            # The values of this row, one at a time (what is already known to fail is not tried again).
            named = {(k, v) for k, v in changed.items() if (k, v) in bad}
            for k, v in changed.items():
                if (k, v) in bad:
                    continue
                single = build(board, {k: v}, "large")
                if single is not None:
                    named.add((k, v))
                    bad.add((k, v))
                    failed.append(f"{board}:{k}={v}: {single}")
                    print("FAIL " + failed[-1], flush=True)
            if not named:
                failed.append(f"{board}:{','.join(f'{k}={v}' for k, v in changed.items())}: {error}")
                print("FAIL " + failed[-1], flush=True)
        print(f"{board}: {len(combinations)} builds, {time.monotonic() - started:.0f} s", flush=True)
        shutil.rmtree(work / "build" / board, ignore_errors=True)
    print(f"{built} combinations on {len(boards)} boards, {len(failed)} failures")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
