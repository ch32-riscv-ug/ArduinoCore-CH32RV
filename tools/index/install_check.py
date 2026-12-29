#!/usr/bin/env -S uv run --no-project --script
# /// script
# requires-python = ">=3.10"
# ///
"""Install this platform the way a user does, then build with no overrides.

Compiling the working tree does not validate the installable archive: it
can reference a file the archive does not ship, or lean on a path override that
only exists during development. So this generates the package index, serves it
over loopback, installs into an empty arduino-cli data directory, and compiles
with no `--build-property` at all - the toolchain has to come from the tool the
index pulled down.

  uv run tools/index/install_check.py <workdir>

This tool is independent of the test workspace and only builds sketches.

The toolchain archive (ch32rv-toolchain) is served from <repo>/.tools/cache
rather than fetched from GitHub on every run. CH32_CH32RV_ARCHIVE does the
same for the bundled uploader; without it ch32rv is downloaded from its
release, which is what CI does. CH32_CH32RV_BINARY names a ch32rv built on this
machine and not released yet: it is packed the way a release is and installed in
the bundled one's place. candidate_check.py goes on from there to the boards.
"""
import argparse
import contextlib
import functools
import hashlib
import http.server
import json
import os
import pathlib
import re
import shutil
import socketserver
import subprocess
import sys
import tarfile
import threading
import zipfile

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path.insert(0, str(HERE))

import gen_index                                    # noqa: E402
from fetch_tools import env_defaults, host_key      # noqa: E402


class Failure(Exception):
    """Package installation or compilation failed."""

PACKAGER = "ch32-riscv-ug"
ARCH = "ch32rv"
FQBN_BLINK = f"{PACKAGER}:{ARCH}:CH32V006:part=ANY"
FQBN_ACCEPTANCE = f"{PACKAGER}:{ARCH}:CH32X035:part=ANY"
FQBN_LIBRARIES = f"{PACKAGER}:{ARCH}:CH32X035:part=ANY"

# Nothing of the repository's own scaffolding may reach a user's machine.
# gen_index.py packages an allowlist, so a leak means the allowlist grew
# something it should not have.
FORBIDDEN = ("tests", "docs", "tools", "vendor", ".git", ".github")



# PA1 rather than LED_BUILTIN: a Generic board is a silicon series, not a PCB,
# so it defines no LED_BUILTIN (docs/dev/board-layer-rules.ja.md). Naming a pad is
# what a user does here, and it has to stay a pad rather than a build property
# because the point of this check is that it compiles with NO overrides at all.
# PA1 exists on every series; FQBN_BLINK is CH32V006.
BLINK = """\
void setup() { pinMode(PA1, OUTPUT); }
void loop() {
  digitalWrite(PA1, HIGH);
  delay(500);
  digitalWrite(PA1, LOW);
  delay(500);
}
"""


# The bundled libraries only exist for a user if the release archive carries
# libraries/ and arduino-cli finds them there without a sketchbook copy. The
# working tree cannot show that: it is the archive's allowlist that decides.
LIBRARIES = """\
#include <SPI.h>
#include <Wire.h>
void setup() {
  Wire.begin();
  SPI.begin();
}
void loop() {}
"""

# build_opt.h is the platform's own feature (recipe.hooks.prebuild in
# platform.txt), and its hooks are shell commands that differ per OS - bash on
# Linux / macOS, cmd on Windows. So it is checked here, on all three. The
# sketch fails to compile unless the file reached it, and the receive buffer
# it sets is in the core's HardwareSerial: the RAM figure shows it reached the
# core too. The same source without build_opt.h is the baseline.
BUILD_OPT_BASELINE = """\
void setup() { Serial.begin(115200, SERIAL_8N1, RX, TX); }
void loop() { if (Serial.available()) Serial.write(Serial.read()); }
"""
BUILD_OPT = """\
#ifndef CH32RV_BUILD_OPT_PROBE
#error "build_opt.h was not applied"
#endif
""" + BUILD_OPT_BASELINE
BUILD_OPT_H = "-DCH32RV_BUILD_OPT_PROBE=1\n-DCH32RV_SERIAL_RX_BUFFER_SIZE=1024\n"

ACCEPTANCE = """\
#include <SerialDMSeq.h>
struct Marker { int value; Marker() : value(42) {} };
Marker marker;
void setup() {
  SerialDMSeq.begin(115200);
  pinMode(PA1, OUTPUT);
  digitalWrite(PA1, marker.value == 42 ? HIGH : LOW);
  SerialDMSeq.println(marker.value);
}
void loop() {}
"""


@contextlib.contextmanager
def serving(directory: pathlib.Path, port: int):
    """Serve `directory` on loopback for the duration of the block.

    A context manager rather than a background process and a trap: the shell
    version leaked a listening server whenever it was killed before its EXIT
    trap ran, and needed a `sleep 1` in the hope the server was up. Here the
    socket is already bound when the block starts.
    """
    class Handler(http.server.SimpleHTTPRequestHandler):
        def log_message(self, fmt, *args):
            pass          # one line per request drowns the actual output

    handler = functools.partial(Handler, directory=str(directory))

    class Quiet(socketserver.TCPServer):
        allow_reuse_address = True

        def handle_error(self, request, client_address):
            pass          # a client hanging up is not this test's problem

    with Quiet(("127.0.0.1", port), handler) as httpd:
        thread = threading.Thread(target=httpd.serve_forever, daemon=True)
        thread.start()
        try:
            yield f"http://127.0.0.1:{port}"
        finally:
            httpd.shutdown()
            thread.join(timeout=5)


def sha256(path: pathlib.Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def stage_archive(archive: pathlib.Path, fragment: pathlib.Path,
                  www: pathlib.Path) -> str:
    """Copy a tool archive under the name the index expects for it.

    Matched by checksum, so a wrong or truncated archive fails here rather than
    as a confusing install error later.
    """
    want = "SHA-256:" + sha256(archive)
    frag = json.loads(fragment.read_text(encoding="utf-8"))
    for system in frag["systems"]:
        if system["checksum"] == want:
            name = system["archiveFileName"]
            shutil.copy(archive, www / name)
            return name
    raise Failure(f"{archive.name} matches no checksum in {fragment.name}; "
                  f"it is not the archive this index describes")


def pack_ch32rv(binary: pathlib.Path, www: pathlib.Path) -> pathlib.Path:
    """Pack a ch32rv built on this machine as its release does (one root
    directory with the binary) into `www`; returns the tool definition for it.

    For this host only. The version carries the binary's own checksum, so two
    builds of one source version never pass for each other.
    """
    proc = subprocess.run([str(binary), "--version"], capture_output=True, text=True)
    m = re.fullmatch(r"ch32rv (\d+\.\d+\.\d+)\S*", proc.stdout.strip())
    if proc.returncode != 0 or not m:
        raise Failure(f"{binary} --version: exit {proc.returncode}, {proc.stdout.strip()!r}")
    version = f"{m.group(1)}-candidate.{sha256(binary)[:8]}"
    host = host_key()
    root = f"ch32rv-{version}-{host}"
    if "mingw32" in host:
        archive = www / f"{root}.zip"
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as z:
            z.write(binary, f"{root}/ch32rv.exe")
    else:
        archive = www / f"{root}.tar.gz"
        with tarfile.open(archive, "w:gz") as tar:
            entry = tar.gettarinfo(str(binary), f"{root}/ch32rv")
            entry.mode = 0o755
            with open(binary, "rb") as f:
                tar.addfile(entry, f)
    fragment = www.parent / "tools_ch32rv.candidate.json"
    fragment.write_text(json.dumps({"name": "ch32rv", "version": version, "systems": [{
        "host": host, "url": "", "archiveFileName": archive.name,
        "checksum": f"SHA-256:{sha256(archive)}", "size": str(archive.stat().st_size)}]}),
        encoding="utf-8")
    return fragment


def cli(*args, env, check=True, capture=True):
    # arduino-cli writes UTF-8 whatever the console's code page is (Windows).
    proc = subprocess.run(["arduino-cli", *args], env=env, encoding="utf-8",
                          errors="replace", capture_output=capture)
    if check and proc.returncode != 0:
        raise Failure("arduino-cli " + " ".join(args[:2]) + " failed:\n"
                      + (proc.stdout or "") + (proc.stderr or ""))
    return (proc.stdout or "") + (proc.stderr or "")


def sketch(work: pathlib.Path, name: str, source: str):
    """Create an isolated compile-only sketch from this tool's own source."""
    d = work / name
    d.mkdir(parents=True, exist_ok=True)
    (d / f"{name}.ino").write_text(source, encoding="utf-8")
    return d


def platform_version(platform_txt: pathlib.Path) -> str:
    m = re.search(r"^version=(.*)$", platform_txt.read_text(encoding="utf-8"),
                  re.M)
    return m.group(1).strip()


def bump_patch(version: str) -> str:
    major, minor, patch = version.split(".")
    return f"{major}.{minor}.{int(patch) + 1}"


def stage_platform_copy(dest: pathlib.Path) -> pathlib.Path:
    """A copy of just the release entries, for generating a second version.

    Only what gen_index.py reads: copying the repository root would also copy
    the work directory when it happens to live inside it.
    """
    dest.mkdir(parents=True, exist_ok=True)
    for entry in gen_index.PLATFORM_ENTRIES:
        src = REPO / entry
        if not src.exists():
            continue
        if src.is_dir():
            shutil.copytree(src, dest / entry, dirs_exist_ok=True)
        else:
            shutil.copy2(src, dest / entry)
    return dest


def index_args(work: pathlib.Path, base_url: str) -> list:
    """Put the tool archives this machine serves into the web directory;
    returns what gen_index.py needs to know about them."""
    www = work / "www"
    www.mkdir(parents=True, exist_ok=True)
    toolchain = pathlib.Path(os.environ.get("CH32_TOOLCHAIN_ARCHIVE")
                             or env_defaults(REPO / ".tools")["CH32_TOOLCHAIN_ARCHIVE"])
    if not toolchain.exists():
        raise Failure(f"no toolchain archive at {toolchain}; "
                      f"run: uv run tools/index/fetch_tools.py")
    stage_archive(toolchain, HERE / "tools_ch32rv_toolchain.json", www)
    local, extra = ["ch32rv-toolchain"], []
    if binary := os.environ.get("CH32_CH32RV_BINARY"):
        local.append("ch32rv")
        extra = ["--ch32rv-fragment", str(pack_ch32rv(pathlib.Path(binary), www))]
    elif archive := os.environ.get("CH32_CH32RV_ARCHIVE"):
        local.append("ch32rv")
        stage_archive(pathlib.Path(archive), HERE / "tools_ch32rv.json", www)
    return ["--out", str(www), "--base-url", base_url, "--tools", "local",
            "--local-tools", ",".join(local), *extra]


def install(work: pathlib.Path, base_url: str, common: list) -> tuple:
    """Package the platform, and install it with its tools into directories of
    its own - a fresh data directory is what makes this the real user path
    rather than a warm cache. Returns the environment and the index's URL."""
    gen_index.main_with_args(["--platform", str(REPO), *common])
    env = dict(os.environ,
               ARDUINO_DIRECTORIES_USER=str(work / "user"),
               ARDUINO_DIRECTORIES_DATA=str(work / "data"),
               ARDUINO_DIRECTORIES_DOWNLOADS=str(work / "staging"))
    index_url = f"{base_url}/package_{PACKAGER}_index.json"
    cli("core", "update-index", "--additional-urls", index_url, env=env)
    cli("core", "install", f"{PACKAGER}:{ARCH}",
        "--additional-urls", index_url, env=env)
    return env, index_url


def run(work: pathlib.Path, port: int = 8731) -> dict:
    work.mkdir(parents=True, exist_ok=True)
    if shutil.which("arduino-cli") is None:
        raise Failure("arduino-cli is not on PATH")
    www = work / "www"
    common = index_args(work, f"http://127.0.0.1:{port}")
    with serving(www, port) as base_url:
        env, index_url = install(work, base_url, common)

        # 3) compile with no overrides at all
        sizes = {}
        for name, fqbn, src in (
                ("Blink", FQBN_BLINK, sketch(work, "Blink", BLINK)),
                ("Acceptance", FQBN_ACCEPTANCE,
                 sketch(work, "Acceptance", ACCEPTANCE)),
                ("Libraries", FQBN_LIBRARIES,
                 sketch(work, "Libraries", LIBRARIES)),
        ):
            out = cli("compile", "--fqbn", fqbn, "--build-path",
                      str(work / f"build-{name}"), str(src), env=env)
            m = re.search(r"Sketch uses (\d+) bytes", out)
            sizes[name] = int(m.group(1)) if m else None
            print(f"{name}: {out.strip().splitlines()[0] if out.strip() else 'built'}",
                  flush=True)

        # 3b) the sketch's build_opt.h reaches the sketch and the core
        ram = {}
        for name, src, opt in (("BuildOptBaseline", BUILD_OPT_BASELINE, None),
                               ("BuildOpt", BUILD_OPT, BUILD_OPT_H)):
            d = sketch(work, name, src)
            if opt is not None:
                (d / "build_opt.h").write_text(opt, encoding="utf-8")
            # JSON, not the size line: that one follows arduino-cli's locale.
            out = cli("compile", "--fqbn", FQBN_BLINK, "--build-path",
                      str(work / f"build-{name}"), str(d), "--format", "json",
                      env=env)
            sections = json.loads(out)["builder_result"]["executable_sections_size"]
            ram[name] = next((x["size"] for x in sections if x["name"] == "data"), None)
        if None in ram.values() or ram["BuildOpt"] - ram["BuildOptBaseline"] < 900:
            raise Failure(f"build_opt.h did not reach the core: RAM {ram}")
        print(f"BUILD_OPT.H OK (RAM {ram['BuildOptBaseline']} -> {ram['BuildOpt']})",
              flush=True)

        # 3c) a changed build_opt.h rebuilds the core in the same build directory:
        # the objects are kept between builds (-MMD) and an @file is no dependency,
        # so the prebuild hook deletes them when the file changes. Without the
        # buffer size, the RAM falls back to the baseline; with it again, it rises.
        d = work / "BuildOpt"
        resized = {}
        for step, opt in (("smaller", "-DCH32RV_BUILD_OPT_PROBE=1\n"), ("again", BUILD_OPT_H)):
            (d / "build_opt.h").write_text(opt, encoding="utf-8")
            out = cli("compile", "--fqbn", FQBN_BLINK, "--build-path",
                      str(work / "build-BuildOpt"), str(d), "--format", "json", env=env)
            sections = json.loads(out)["builder_result"]["executable_sections_size"]
            resized[step] = next((x["size"] for x in sections if x["name"] == "data"), None)
        if resized["smaller"] != ram["BuildOptBaseline"] or resized["again"] != ram["BuildOpt"]:
            raise Failure(f"a changed build_opt.h did not rebuild the core: RAM {ram} then {resized}")
        print(f"BUILD_OPT.H CHANGE OK (RAM {resized['smaller']} -> {resized['again']})", flush=True)

        installed = work / "data" / "packages" / PACKAGER / "hardware" / ARCH
        leaked = [p for p in installed.glob("*/*") if p.name in FORBIDDEN]
        if leaked:
            raise Failure(f"release archive contains {leaked[0]}")
        print("ARCHIVE CONTENTS OK", flush=True)

        # 4) the upload path is only real if the uploader came down with the
        #    platform. This is where a Windows install has broken before: a
        #    tool archive without a single root directory is refused by
        #    arduino-cli, and the failure only shows up here.
        tools_dir = work / "data" / "packages" / PACKAGER / "tools" / "ch32rv"
        uploaders = [p for p in tools_dir.glob("*/ch32rv*") if p.is_file()]
        if not uploaders:
            raise Failure("ch32rv was not installed with the platform")
        proc = subprocess.run([str(uploaders[0]), "--version"],
                              capture_output=True, text=True)
        if proc.returncode != 0:
            raise Failure(f"installed ch32rv does not run: {proc.stderr}")
        print(f"CH32RV INSTALL OK: {uploaders[0]}", flush=True)

        # 5) upgrade, then back. A Board Manager index is append-only: users
        #    upgrade in place, and regenerating the index from scratch used to
        #    drop every older version - invisible until someone pins one.
        current = platform_version(REPO / "platform.txt")
        nxt = bump_patch(current)
        staged = stage_platform_copy(work / "upgrade" / "platform")
        ptxt = staged / "platform.txt"
        ptxt.write_text(re.sub(r"^version=.*$", f"version={nxt}",
                               ptxt.read_text(encoding="utf-8"), count=1,
                               flags=re.M), encoding="utf-8")
        gen_index.main_with_args([
            "--platform", str(staged), *common,
            "--merge", str(www / f"package_{PACKAGER}_index.json")])

        cli("core", "update-index", "--additional-urls", index_url, env=env)
        cli("core", "upgrade", f"{PACKAGER}:{ARCH}",
            "--additional-urls", index_url, env=env)
        if nxt not in cli("core", "list", env=env):
            raise Failure(f"upgrade to {nxt} did not take")
        cli("core", "install", f"{PACKAGER}:{ARCH}@{current}",
            "--additional-urls", index_url, env=env)
        if current not in cli("core", "list", env=env):
            raise Failure(f"index is not append-only: {current} is gone")
        print(f"UPGRADE AND ROLLBACK OK ({nxt} then back to {current})",
              flush=True)

    print("INSTALL-AND-COMPILE OK", flush=True)
    return {"sizes": sizes, "uploader": str(uploaders[0]),
            "versions": [current, nxt]}


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("workdir", type=pathlib.Path)
    ap.add_argument("--port", type=int, default=int(os.environ.get("PORT", 8731)))
    args = ap.parse_args()
    try:
        run(args.workdir, args.port)
    except Failure as e:
        print(f"FAIL: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
