#!/usr/bin/env -S uv run --no-project --script
# /// script
# requires-python = ">=3.10"
# ///
"""Build every bundled example for the profiles its sketch.yaml declares,
against this working tree.

  uv run tools/index/build_examples.py <workdir> [--profile ch32x035 ...]
  uv run tools/index/build_examples.py --list-profiles

The platform is the working tree itself: <workdir>/user/hardware/<packager>/
<arch> holds a link to each entry a release archive carries (gen_index.py's
PLATFORM_ENTRIES), so nothing is packaged or installed - install_check.py is
the test of that. Each example is copied without its sketch.yaml (which pins
a released platform) and built with `-b` and the profile's FQBN. The toolchain
is $CH32_TOOLCHAIN_BIN, else the pinned ch32rv-toolchain (fetch_tools.py --tool
ch32rv-toolchain).

Every build is `--clean`: no cached core or sketch from an earlier build
counts as checked (it costs little - the core is rebuilt in seconds). Builds
run one after another; CI runs one job per profile. Exit status 1 when
any build fails; each failure is printed with its first error line (as a
GitHub annotation under Actions).

--warnings <level> builds at arduino-cli's warning level (CI: all, -Wall
-Wextra); --fail-on-warning makes a build that printed a warning count as
failed - a compiler diagnostic ("warning:") or LLVM's own lines without one,
such as the LTO link's "... ABI can't be used ... (ignoring target-abi)".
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
REPO = HERE.parents[1]
sys.path.insert(0, str(HERE))

from fetch_tools import DEFAULT_ROOT, env_defaults   # noqa: E402
sys.path.insert(0, str(HERE.parent / "generate"))
from sketch_requirements import libraries as declared_libraries   # noqa: E402
from gen_index import PLATFORM_ENTRIES               # noqa: E402

PACKAGER = "ch32-riscv-ug"
ARCH = "ch32rv"
PROFILE = re.compile(rf"^  (\w+):\n    fqbn: {PACKAGER}:{ARCH}:(\S+)", re.M)


def examples() -> list:
    """[(example dir, {profile: fqbn tail})], in path order."""
    out = []
    for yml in sorted(REPO.glob("libraries/*/examples/**/sketch.yaml")):
        out.append((yml.parent, dict(PROFILE.findall(yml.read_text()))))
    return out


def platform(work: pathlib.Path) -> pathlib.Path:
    """A sketchbook whose hardware/ links to the working tree."""
    user = work / "user"
    dest = user / "hardware" / PACKAGER / ARCH
    if dest.exists():
        shutil.rmtree(dest)
    dest.mkdir(parents=True)
    for entry in PLATFORM_ENTRIES:
        if (REPO / entry).exists():
            (dest / entry).symlink_to(REPO / entry)
    return user


# A warning in a build's output: the compiler's diagnostics, and LLVM's lines
# that carry no "warning:" (the LTO link's target-abi notice).
WARNING = re.compile(r"\bwarning:|\(ignoring target-abi\)")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("workdir", nargs="?", type=pathlib.Path)
    ap.add_argument("--profile", action="append", help="only these profiles (default: all)")
    ap.add_argument("--warnings", choices=("none", "default", "more", "all"),
                    help="arduino-cli's --warnings level for every build")
    ap.add_argument("--fail-on-warning", action="store_true",
                    help="a build that printed a warning fails too")
    ap.add_argument("--list-profiles", action="store_true",
                    help="print the profiles the examples declare, as a JSON list, and exit")
    args = ap.parse_args()

    found = examples()
    profiles = sorted({p for _, ps in found for p in ps})
    if args.list_profiles:
        print("[" + ", ".join(f'"{p}"' for p in profiles) + "]")
        return 0
    if args.workdir is None:
        ap.error("workdir is required")
    unknown = set(args.profile or ()) - set(profiles)
    if unknown:
        ap.error(f"no example declares {sorted(unknown)}")
    wanted = set(args.profile or profiles)

    clang = os.environ.get("CH32_TOOLCHAIN_BIN") or env_defaults(DEFAULT_ROOT).get("CH32_TOOLCHAIN_BIN")
    clang = pathlib.Path(clang) if clang else None
    if clang is None or not any((clang / n).exists() for n in ("clang", "clang.exe")):
        print(f"no toolchain at {clang}: set CH32_TOOLCHAIN_BIN or run "
              "tools/index/fetch_tools.py --tool ch32rv-toolchain", file=sys.stderr)
        return 2
    if shutil.which("arduino-cli") is None:
        print("arduino-cli is not on PATH", file=sys.stderr)
        return 2
    # The size recipe (platform.txt recipe.advanced_size.pattern) runs ch32rv after every link; the work tree
    # has no Board Manager to say where the tool is.
    tool = os.environ.get("CH32_CH32RV") or env_defaults(DEFAULT_ROOT).get("CH32_CH32RV")
    tool = pathlib.Path(tool) if tool else None
    if tool is None or not any(tool.with_name(n).exists() for n in ("ch32rv", "ch32rv.exe")):
        print(f"no ch32rv at {tool}: set CH32_CH32RV or run "
              "tools/index/fetch_tools.py --tool ch32rv", file=sys.stderr)
        return 2
    props = ["--build-property", f"compiler.path={clang}{os.sep}",
             "--build-property", f"runtime.tools.ch32rv.path={tool.parent}"]
    if args.warnings:
        props += ["--warnings", args.warnings]

    work = args.workdir.resolve()
    work.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ,
               ARDUINO_DIRECTORIES_USER=str(platform(work)),
               ARDUINO_DIRECTORIES_DATA=str(work / "data"),
               ARDUINO_DIRECTORIES_DOWNLOADS=str(work / "downloads"))
    annotate = os.environ.get("GITHUB_ACTIONS") == "true"

    built = failed = warned = 0
    started = time.monotonic()
    installed = set()
    third_party = str(work / "user" / "libraries") + os.sep   # platform(work)'s sketchbook
    for example, ps in found:
        todo = [(p, f) for p, f in ps.items() if p in wanted]
        if not todo:
            continue
        # The third-party libraries the example names (/* libraries: Name */, their versions in its sketch.yaml):
        # the build here is the work tree's platform by -b, not the profile, so they are installed into this
        # sketchbook first, at the pinned version.
        for lib in declared_libraries(example):
            if lib in installed:
                continue
            name, version = lib[:-1].rsplit(" (", 1)
            got = subprocess.run(["arduino-cli", "lib", "install", f"{name}@{version}"],
                                 env=env, text=True, capture_output=True)
            if got.returncode != 0:
                print(f"FAIL library {lib} for {example.relative_to(REPO)}: {(got.stdout + got.stderr).strip()}",
                      flush=True)
                return 1
            installed.add(lib)
        copy = work / "sketch" / example.name
        shutil.rmtree(copy.parent, ignore_errors=True)
        shutil.copytree(example, copy, ignore=shutil.ignore_patterns("sketch.yaml", "build"))
        rel = example.relative_to(REPO)
        for profile, fqbn in todo:
            proc = subprocess.run(
                ["arduino-cli", "compile", "--clean", "-b", f"{PACKAGER}:{ARCH}:{fqbn}",
                 *props,
                 "--build-path", str(work / "build" / profile), str(copy)],
                env=env, text=True, capture_output=True)
            built += 1
            lines = (proc.stdout + proc.stderr).splitlines()
            # A third-party library the example declares is installed into this sketchbook's libraries/: its own
            # warnings are its authors' (U8g2 2.36.19's u8x8_d_st7301.c), not the core's, and do not fail the build.
            # The core and the libraries it bundles live in the platform, so theirs still count.
            warnings = [l for l in lines if WARNING.search(l) and third_party not in l]
            if proc.returncode == 0 and warnings:
                warned += 1
                print(f"WARN {profile:20} {rel}: {len(warnings)} - {warnings[0]}", flush=True)
                if annotate:
                    level = "error" if args.fail_on_warning else "warning"
                    print(f"::{level} file={rel.as_posix()}/{example.name}.ino::{profile}: {warnings[0]}", flush=True)
                if args.fail_on_warning:
                    failed += 1
                continue
            if proc.returncode == 0:
                print(f"ok   {profile:20} {rel}", flush=True)
                continue
            failed += 1
            first = next((l for l in lines if re.search(r"error|overflowed", l, re.I)), lines[-1] if lines else "?")
            print(f"FAIL {profile:20} {rel}: {first}", flush=True)
            if annotate:
                print(f"::error file={rel.as_posix()}/{example.name}.ino::{profile}: {first}", flush=True)
            # The whole output: a compiler crash's backtrace and the reproducer files it names come before the
            # one line above, and the first error line alone does not say where it crashed.
            print(f"::group::{profile} {rel}" if annotate else f"---- {profile} {rel}", flush=True)
            print("\n".join(lines), flush=True)
            print("::endgroup::" if annotate else "----", flush=True)
    print(f"{built - failed} of {built} builds passed in {time.monotonic() - started:.0f} s"
          + (f", {warned} with warnings" if warned else ""))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
