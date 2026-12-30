#!/usr/bin/env -S uv run --no-project --script
# /// script
# requires-python = ">=3.11"
# ///
"""Try this working tree with a ch32rv that is not released yet, the way a user gets them, on real boards.

A ch32rv release cannot be taken back, and what goes wrong between it and this platform (the recipes, the
discovery, the monitor, the two debuggers) used to show only after it was bundled. This installs both from a
package index made here into Arduino directories of its own, and from there on only runs arduino-cli:

  uv run tools/index/candidate_check.py <workdir> --ch32rv <ch32rv binary> --bench <bench file>
  ... --board v203 --case debug-cli     some boards, some cases
  ... --list                            what would run; opens nothing
  ... --serve                           no boards: keeps the index up, to install it into IDE 2 by hand

The same command on Linux, Windows and macOS. Without --ch32rv it takes the bundled release; without --bench
it stops after the install. <workdir> has to be new or empty; on Windows a short path (C:\\cand1).

The bench file is the one of ch32rv's own test (tests/bench/bench.local.toml there): [[board]] with name, address
(wchlink:// or oep://) and expect (the part or the series). The board menu follows from expect. Every
listed board is written. A case a board must not see goes into a table of this tool's own:
  [core.<name>]
  skip = { erase-all = "why" }

Exit code: 0 all passed, 1 a case failed, 2 usage. The table is in <workdir>/results/summary.md, one log per
case beside it.
"""
import argparse
import concurrent.futures
import json
import os
import pathlib
import platform
import re
import secrets
import shutil
import signal
import socket
import subprocess
import sys
import threading
import time
import tomllib

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path.insert(0, str(HERE))

import install_check                                                       # noqa: E402
from install_check import ARCH, PACKAGER, Failure                          # noqa: E402

WINDOWS = os.name == "nt"
ADDRESS = re.compile(r"(wchlink|oep)://[A-Za-z0-9_./-]+")
# en: Series without a hardware breakpoint. ja: ハードウェアブレークポイントの無いシリーズ。
NO_TRIGGER = ("CH32V003",)
# en: the series whose triggers stop at a write to a variable (GDB's watch); the others keep no such trigger, or keep
#     it and never stop. ja: 変数への書き込みで止まるトリガのある系列 (GDB の watch)。ほかは設定が残らないか、残っても止まらない。
WATCH = ("CH32V407", "CH32V467", "CH32H415", "CH32H416", "CH32H417")

# `turns` is what the debugger looks at, NONCE says which build is running, and the echo is the monitor's other
# direction.
SKETCH = """\
#include <SerialDMSeq.h>
volatile int turns = 0;
__attribute__((noinline)) int twice(int x) { return x * 2; }
void setup() {
  SerialDMSeq.begin(115200);
}
void loop() {
  turns = turns + 1;
  int doubled = twice(turns);
  SerialDMSeq.print("%(nonce)s ");
  SerialDMSeq.println(doubled);
  while (SerialDMSeq.available()) {
    int c = SerialDMSeq.read();
    if (c > ' ') { SerialDMSeq.print("echo "); SerialDMSeq.println((char)c); }
  }
  delay(100);
}
"""

# An ADC into a circular buffer by DMA, half of the RAM (at most 16 KB): it goes on writing there while the core is
# halted, and an upload puts its loader into the RAM.
BUSY = """\
#include <CH32RVAdcStream.h>
#include <SerialDMSeq.h>
CH32RVAdcStream adc;
const uint16_t HALF = CH32RV_RAM_SIZE >= 32768 ? 4096 : CH32RV_RAM_SIZE / 8;
uint16_t samples[2 * HALF];
void setup() {
  SerialDMSeq.begin(115200);
  if (!adc.begin(PA1, 100000) || !adc.startContinuous(samples, HALF)) {
    SerialDMSeq.println("no capture");
    while (true) {}
  }
}
void loop() {
  adc.readBuffer();
  SerialDMSeq.print("%(nonce)s ");
  SerialDMSeq.println(adc.buffersFilled());
  delay(100);
}
"""
# en: name: (source, extra arguments of arduino-cli compile). ja: 名前: (ソース、compile の追加の引数)。
BUILDS = {"plain": (SKETCH, []), "debug": (SKETCH, ["--optimize-for-debug"]), "busy": (BUSY, [])}


class Skipped(Exception):
    """A case does not apply to this board."""


def need(ok, why):
    if not ok:
        raise Failure(why)


def tree(p):
    """A process and all it started: [(pid, how long, state, command line)]. Not by process group: GDB puts the
    server it starts into a group of its own."""
    rows, children = {}, {}
    ps = subprocess.run(["ps", "-A", "-o", "pid=,ppid=,etime=,stat=,args="], capture_output=True)
    for line in ps.stdout.decode("utf-8", "replace").splitlines():
        pid, parent, *rest = line.split(None, 4)
        rows[int(pid)] = (int(pid), *rest)
        children.setdefault(int(parent), []).append(int(pid))
    todo = [p.pid]
    for pid in todo:
        todo += children.get(pid, [])
    return [rows[pid] for pid in todo if pid in rows]


def kill_tree(p):
    """End a process and all it started: a GDB or a ch32rv left behind keeps the probe."""
    if WINDOWS:
        subprocess.run(["taskkill", "/F", "/T", "/PID", str(p.pid)], capture_output=True)
        p.wait()
        return
    for pid, *_ in tree(p):
        try:
            os.kill(pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
    p.wait()


def start(argv, env):
    return subprocess.Popen([str(a) for a in argv], env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, start_new_session=not WINDOWS)


def own_deadlock(text):
    """What to add when arduino-cli's goroutines show its own deadlock (1.5.1): its port watcher hands out the ports
    known so far with a lock held, to a reader that has left because it found its port. Needs a PC with more than ten
    ports. The upload itself is over by then: run the board again."""
    ours = re.search(r"\[chan send[^\n]*\n(?:(?!\ngoroutine ).)*DiscoveryManager\)\.Watch\.func2", text, re.S)
    return " (arduino-cli's own deadlock in its port watcher, not ch32rv)" if ours else ""


class Output:
    """What a running process has printed so far."""

    def __init__(self, p):
        self.data = b""
        self.thread = threading.Thread(target=self.read, args=(p,), daemon=True)
        self.thread.start()

    def read(self, p):
        while chunk := p.stdout.read1(4096):
            self.data += chunk

    def text(self):
        return self.data.decode("utf-8", "replace")

    def wait(self, pattern, timeout):
        """The match, or None after `timeout` s or once the process has closed its output."""
        end = time.monotonic() + timeout
        while True:
            alive = self.thread.is_alive()
            if m := re.search(pattern, self.text()):
                return m
            if not alive or time.monotonic() > end:
                return None
            time.sleep(0.05)


def targets(bench, boards_txt):
    """The bench file's boards with the board menu's choice for each: [{name, address, fqbn, series}]. A series
    with a CPU Core menu (CH32H41x) is there once per core."""
    known = dict(line.split("=", 1) for line in boards_txt.splitlines() if "=" in line and not line.startswith("#"))
    out = []
    data = tomllib.loads(bench.read_text(encoding="utf-8"))
    own = data.get("core", {})
    names = {b["name"] for b in data.get("board", [])}
    for name, table in own.items():
        if name not in names or set(table) != {"skip"} or not set(table["skip"]) <= set(CASES):
            raise ValueError(f"[core.{name}]: a board's name, with skip = {{ case = why }}: {table}")
    for b in data.get("board", []):
        name, address, expect = b["name"], b["address"], b["expect"].upper()
        if not ADDRESS.fullmatch(address):
            raise ValueError(f"{name}: not a probe's address: {address}")
        series = expect[:8]
        if f"{series}.name" not in known:
            raise ValueError(f"{name}: no board {series} for {expect}")
        part = expect if f"{series}.menu.part.{expect}" in known else "ANY"
        fqbn = f"{PACKAGER}:{ARCH}:{series}:part={part}"
        cores = sorted(k.rsplit(".", 1)[1] for k in known if re.fullmatch(rf"{series}\.menu\.core\.\w+", k))
        for core in cores or [None]:
            out.append({"name": f"{name}-{core}" if core else name, "address": address, "series": series,
                        "fqbn": f"{fqbn},core={core}" if core else fqbn, "skip": own.get(name, {}).get("skip", {})})
    return out


class Board:
    def __init__(self, conf, env, work):
        self.__dict__.update(conf)
        self.dir = work / "build" / self.name
        self.logs = work / "results" / self.name
        self.logs.mkdir(parents=True)
        # arduino-cli's own log, with times: it tells a port that came late from an upload that took long.
        # And no question to Arduino's server about each USB port (a new data directory remembers no answer): on a PC
        # with more than ten ports arduino-cli then loses ports, and waits --discovery-timeout for the one asked for.
        self.env = dict(env, ARDUINO_LOGGING_LEVEL="trace", ARDUINO_LOGGING_FILE=str(self.logs / "arduino-cli.log"),
                        ARDUINO_NETWORK_CLOUD_API_SKIP_BOARD_DETECTION_CALLS="true")
        self.nonce = {name: f"{name[0]}{secrets.token_hex(3)}" for name in BUILDS}
        self.case = ""

    def note(self, text):
        with open(self.logs / f"{self.case}.log", "a", encoding="utf-8") as f:
            f.write(text.rstrip() + "\n")

    def cli(self, *args, ok=True, timeout=120, stdin=""):
        """Run arduino-cli; it has to succeed (ok=False: to fail). Returns what it printed."""
        p = start(["arduino-cli", *args], self.env)
        out = Output(p)
        try:
            if stdin:                            # left open: `arduino-cli debug` kills GDB 1 s after its input ends
                p.stdin.write(stdin.encode())
                p.stdin.flush()
            else:
                p.stdin.close()
            p.wait(timeout)
        except subprocess.TimeoutExpired:
            running = "" if WINDOWS else "\n".join(" ".join(map(str, row)) for row in tree(p))
            if not WINDOWS:                      # a Go program says on SIGQUIT what each of its goroutines waits for
                p.send_signal(signal.SIGQUIT)
                time.sleep(1)
            kill_tree(p)
            out.thread.join(5)
            self.note(f"$ arduino-cli {' '.join(map(str, args))}\n{out.text()}\nno end after {timeout} s; running:\n{running}\n")
            raise Failure(f"arduino-cli {args[0]}: no end after {timeout} s{own_deadlock(out.text())}") from None
        out.thread.join(5)
        text = out.text()
        self.note(f"$ arduino-cli {' '.join(map(str, args))}\n{text}\nexit {p.returncode}\n")
        need((p.returncode == 0) == ok, f"arduino-cli {args[0]}: exit {p.returncode}: {text.strip()[-300:]}")
        return text

    def port(self):
        return ["-p", self.address, "--discovery-timeout", "15s"]

    def upload(self, build="plain", fqbn=None, ok=True):
        return self.cli("upload", "-v", "-b", fqbn or self.fqbn, *self.port(), "--build-path", self.dir / f"b-{build}",
                        self.dir / build, ok=ok)

    def runs(self, build="plain", echo=False):
        """The monitor shows this build's lines, counting up; with echo, it answers what is typed."""
        argv = ["arduino-cli", "monitor", "-b", self.fqbn, *self.port(), "--quiet"]
        p = start(argv, self.env)
        out = Output(p)
        try:
            # Going on: a line with a higher count than the one before. The first line can be an old one, from before a
            # reset: a WCH-Link hands over what it still held.
            numbers, end = [], time.monotonic() + 25
            while not any(b > a for a, b in zip(numbers, numbers[1:])):
                need(time.monotonic() < end and out.thread.is_alive(),
                     f"the monitor shows {numbers[:9]} of the {build} build, no count going up: {out.text().strip()[-200:]!r}")
                time.sleep(0.05)
                numbers = [int(n) for n in re.findall(rf"{self.nonce[build]} (\d+)[\r\n]", out.text())]
            if echo:
                for c in "XYZ":
                    p.stdin.write(f"{c}\n".encode())
                    p.stdin.flush()
                    need(out.wait(rf"echo {c}[\r\n]", 10), f"{c!r} typed into the monitor did not come back")
            p.stdin.close()
            try:
                p.wait(10)
            except subprocess.TimeoutExpired:
                raise Failure("the monitor does not end when its input does") from None
        finally:
            if p.poll() is None:
                kill_tree(p)
            self.note(f"$ {' '.join(map(str, argv))}\n{out.text()}\nexit {p.returncode}\n")


def build(b):
    """The sketches, as the IDE builds them; the debugged one with Optimize for Debugging."""
    for name, (source, extra) in BUILDS.items():
        d = b.dir / name
        d.mkdir(parents=True)
        (d / f"{name}.ino").write_text(source % {"nonce": b.nonce[name]}, encoding="utf-8")
        b.cli("compile", "-b", b.fqbn, *extra, "--build-path", b.dir / f"b-{name}", d, timeout=600)


# --- the cases, in the order they run -------------------------------------------------------------------------

def listed(b):
    """The port is in the list, three times out of three."""
    for _ in range(3):
        text = b.cli("board", "list", "--json", "--discovery-timeout", "5s")
        need(f'"{b.address}"' in text, f"{b.address} is not listed")


def upload(b):
    b.upload()
    b.runs()


def monitor(b):
    b.runs(echo=True)


def wrong_board(b):
    """Another series chosen in the menu: refused, and the sketch stays."""
    other = "CH32X035" if b.series != "CH32X035" else "CH32V203"
    b.upload(fqbn=f"{PACKAGER}:{ARCH}:{other}:part=ANY", ok=False)
    b.runs()


def erase_all(b):
    b.upload(fqbn=f"{b.fqbn},erase=all")
    b.runs()


def busy_sketch(b):
    """An upload over a sketch whose DMA never stops. Written again is not enough: that is luck, and slow."""
    b.upload("busy")
    b.runs("busy")
    text = b.upload()
    again = re.search(r"\b([1-9]\d*) rewritten", text)
    need(not again, f"pages had to be written again: {again and again.string[again.start():again.end()]}")
    b.runs()


def gdb_script(b):
    """What a user does first: stop in setup() and loop(), step, look at a variable, go on."""
    lines = ["break setup", "continue", 'printf "AT setup\\n"', "break loop", "continue",
             'printf "AT loop turns=%d\\n", turns', "next", 'printf "AT next turns=%d\\n", turns',
             "break twice", "continue", 'printf "AT twice x=%d\\n", x', "finish", "continue",
             'printf "AT again turns=%d\\n", turns', "delete"]
    if b.series not in NO_TRIGGER:
        lines += ["monitor reset halt", "hbreak twice", "continue", 'printf "AT hardware x=%d\\n", x', "delete"]
    # Set in loop(), not at the reset: the start-up code clears the variable, which stops there too.
    lines += ["monitor reset halt", "tbreak loop", "continue", "watch turns", "continue"]
    if b.series in WATCH:
        lines += ['printf "AT watch turns=%d\\n", turns', "continue", 'printf "AT watch turns=%d\\n", turns', "delete"]
    else:                                        # refused, and the program goes on once it is taken out
        lines += ["delete", "tbreak twice", "continue", 'printf "AT unwatched x=%d\\n", x']
    return [*lines, "detach"]


def gdb_result(b, text):
    want = ["AT setup", "AT loop turns=0", "AT next turns=1", "AT twice x=1", "AT again turns=1"]
    if b.series not in NO_TRIGGER:
        want.append("AT hardware x=1")
    want += (["AT watch turns=1", "AT watch turns=2"] if b.series in WATCH else
             ["Could not insert hardware watchpoint", "AT unwatched x=1"])
    missing = [w for w in want if w not in text]
    need(not missing, f"the debugger did not get to {missing[:1]}: {text.strip()[-300:]}")


# en: 120 s: a CH32V103 rewrites a flash page for each breakpoint and takes up to a minute.
# ja: 120 秒: CH32V103 はブレークポイントごとに flash のページを書き直すので、1 分近くかかる。
def debug_cli(b):
    """`arduino-cli debug`: GDB over a pipe."""
    script = ["set pagination off", "set confirm off", "monitor reset halt", "load", "monitor reset halt",
              *gdb_script(b), "quit"]
    text = b.cli("debug", "-b", b.fqbn, "-P", "wch-link", *b.port(), "--build-path", b.dir / "b-debug",
                 b.dir / "debug", stdin="\n".join(script) + "\n", timeout=120)
    gdb_result(b, text)
    b.runs("debug")


def debug_ide(b):
    """IDE 2's debugger: the settings the IDE asks arduino-cli for, and the server and the GDB started from them the
    way cortex-debug starts them (TCP)."""
    text = b.cli("debug", "--info", "--json", "-b", b.fqbn, "-P", "wch-link", *b.port(), "--build-path",
                 b.dir / "b-debug", b.dir / "debug")
    info = json.loads(text[text.index("{"):])
    server_conf = info["server_configuration"]
    svd = pathlib.Path(info["svd_file"])
    need(svd.is_file(), f"no register file at {svd}")
    objdump = pathlib.Path(info["custom_configs"]["cortex-debug"]["objdumpPath"]) if isinstance(
        info["custom_configs"]["cortex-debug"], dict) else pathlib.Path(
        json.loads(info["custom_configs"]["cortex-debug"])["objdumpPath"])
    need(objdump.is_file(), f"no objdump at {objdump}")
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        port = s.getsockname()[1]
    argv = [server_conf["path"], "-c", f"gdb_port {port}", "-c", "tcl_port 0", "-c", "telnet_port 0",
            "-s", server_conf["scripts_dir"], "-f", "openocd-helpers.tcl"]
    for script in server_conf["scripts"]:
        argv += ["-f", script]
    server = start(argv, b.env)
    out = Output(server)
    try:
        need(out.wait(r"Listening on port \d+ for gdb connections", 30), f"no debug server: {out.text()[-300:]}")
        gdb = next(p for p in (pathlib.Path(info["toolchain_path"]) / f"{info['toolchain_prefix']}-gdb{x}"
                               for x in ("", ".exe")) if p.is_file())
        script = ["set pagination off", "set confirm off", "set remotetimeout 10",
                  f"target extended-remote 127.0.0.1:{port}", "monitor reset halt", "load", "monitor reset halt",
                  "monitor gdb_sync", "stepi", *gdb_script(b)]
        p = start([gdb, "-nx", "-batch", info["executable"], *(a for c in script for a in ("-ex", c))], b.env)
        try:
            text = p.communicate(timeout=120)[0].decode("utf-8", "replace")
        except subprocess.TimeoutExpired:
            kill_tree(p)
            raise Failure("GDB: no end after 120 s") from None
        b.note(text)
        gdb_result(b, text)
        try:
            server.wait(10)
        except subprocess.TimeoutExpired:
            raise Failure("the debug server stays after GDB has gone") from None
    finally:
        if server.poll() is None:
            kill_tree(server)
        b.note(f"$ {argv}\n{out.text()}\nexit {server.returncode}")
    b.runs("debug")


def upload_again(b):
    """After the debugger: the next upload works, and leaves nothing of the breakpoints."""
    b.upload()
    b.runs()


CASES = {f.__name__.replace("_", "-"): f for f in (
    listed, upload, monitor, wrong_board, erase_all, busy_sketch, debug_cli, debug_ide, upload_again)}


def run_case(b, name, do):
    b.case, began, state, why = name, time.monotonic(), "pass", ""
    try:
        if name in b.skip:
            raise Skipped(b.skip[name])
        do(b)
    except Skipped as e:
        state, why = "skip", str(e)
    except Exception as e:  # a broken case is a failed one
        state, why = "FAIL", str(e) if isinstance(e, Failure) else f"{type(e).__name__}: {e}"
    r = {"board": b.name, "case": name, "state": state, "seconds": round(time.monotonic() - began, 1), "why": why}
    print(f"{state:4} {b.name:16} {name:13} {r['seconds']:6.1f} s  {' '.join(why.split())[:160]}", flush=True)
    return r


def summary(meta, results):
    lines = [f"# Candidate check: {'FAIL' if any(r['state'] == 'FAIL' for r in results) else 'pass'}", ""]
    lines += [f"- {k}: {v}" for k, v in meta.items()] + [""]
    boards = list(dict.fromkeys(r["board"] for r in results))
    names = list(dict.fromkeys(r["case"] for r in results))
    cell = {(r["board"], r["case"]): f"{r['state']} {r['seconds']} s" for r in results}
    lines += ["| board | " + " | ".join(names) + " |", "|---" * (len(names) + 1) + "|"]
    lines += [f"| {b} | " + " | ".join(cell.get((b, n), "") for n in names) + " |" for b in boards]
    lines += [""] + [f"- {r['state']} {r['board']} {r['case']}: {' '.join(r['why'].split())}"
                     for r in results if r["state"] != "pass"]
    return "\n".join(lines) + "\n"


def commit(directory):
    p = subprocess.run(["git", "-C", str(directory), "describe", "--always", "--dirty"], capture_output=True, text=True)
    return p.stdout.strip() or "?"


def check(args, conf):
    work = args.workdir
    common = install_check.index_args(work, f"http://127.0.0.1:{args.port}")
    with install_check.serving(work / "www", args.port) as base_url:
        env, index_url = install_check.install(work, base_url, common)
        tool = next(p for p in (work / "data/packages" / PACKAGER / "tools/ch32rv").glob("*/ch32rv*") if p.is_file())
        meta = {"host": f"{platform.system()} {platform.release()} {platform.machine()}",
                "platform": f"{install_check.platform_version(REPO / 'platform.txt')} ({commit(REPO)})",
                "ch32rv": f"{tool.parent.name} (sha256 {install_check.sha256(tool)[:16]})",
                "arduino-cli": install_check.cli("version", env=env).strip()}
        print("\n".join(f"{k}: {v}" for k, v in meta.items()), flush=True)
        if args.serve:
            print(f"\nIDE 2: File > Preferences > Additional boards manager URLs: {index_url}\n"
                  "Then install \"CH32 RISC-V\" from the Boards Manager. Ctrl-C ends the server.", flush=True)
            try:
                while True:
                    time.sleep(3600)
            except KeyboardInterrupt:
                return 0
    boards = [Board(c, env, work) for c in conf]
    # Built one after another (a build uses every core), then the probes at the same time.
    results = [run_case(b, "build", build) for b in boards]
    built = {r["board"] for r in results if r["state"] == "pass"}
    probes = {}
    for b in boards:
        if b.name in built:
            probes.setdefault(re.match(r"\w+://[^/]+", b.address).group(0), []).append(b)

    def probe(group):
        return [run_case(b, n, CASES[n]) for b in group for n in args.case or CASES]

    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        for got in pool.map(probe, probes.values()):
            results += got
    text = summary(meta, results)
    (work / "results").mkdir(exist_ok=True)
    (work / "results/summary.md").write_text(text, encoding="utf-8")
    (work / "results/results.json").write_text(json.dumps({"meta": meta, "results": results}, indent=1), encoding="utf-8")
    print("\n" + text)
    return 1 if any(r["state"] == "FAIL" for r in results) else 0


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("workdir", type=pathlib.Path)
    ap.add_argument("--ch32rv", type=pathlib.Path, help="a ch32rv built on this machine (default: the bundled release)")
    ap.add_argument("--bench", type=pathlib.Path, help="the boards on this machine")
    ap.add_argument("--board", action="append", help="only the boards whose name starts with this (repeatable)")
    ap.add_argument("--case", action="append", choices=list(CASES), help="only this case (repeatable)")
    ap.add_argument("--jobs", type=int, default=3, help="probes used at the same time (default 3)")
    ap.add_argument("--port", type=int, default=8733)
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--serve", action="store_true")
    args = ap.parse_args(argv)
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(errors="replace")       # a Windows console's code page lacks some letters
    args.workdir = args.workdir.resolve()
    try:
        conf = targets(args.bench, (REPO / "boards.txt").read_text(encoding="utf-8")) if args.bench else []
    except (OSError, ValueError, KeyError) as e:
        ap.error(f"{args.bench}: {e}")
    if args.board:
        conf = [c for c in conf if any(c["name"].startswith(n) for n in args.board)]
        if not conf:
            ap.error(f"no board of {args.bench} is named {args.board}")
    if args.list:
        for c in conf:
            print(f"{c['name']:16} {c['address']:44} {c['fqbn']}" + "".join(f"  not {n}: {w}" for n, w in c["skip"].items()))
        print("cases: " + " ".join(args.case or CASES))
        return 0
    if shutil.which("arduino-cli") is None:
        ap.error("arduino-cli is not on PATH")
    if args.workdir.exists() and any(args.workdir.iterdir()):
        ap.error(f"{args.workdir} is not empty")
    if args.ch32rv:
        if not args.ch32rv.is_file():
            ap.error(f"no file {args.ch32rv}")
        os.environ["CH32_CH32RV_BINARY"] = str(args.ch32rv.resolve())
    try:
        if not pathlib.Path(install_check.env_defaults(REPO / ".tools")["CH32_TOOLCHAIN_ARCHIVE"]).exists():
            subprocess.run([sys.executable, str(HERE / "fetch_tools.py"), "--tool", "ch32rv-toolchain"], check=True)
        return check(args, conf)
    except (Failure, subprocess.CalledProcessError) as e:
        print(f"FAIL: {e}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
