#!/usr/bin/env python3
"""Build the update loader's images (bootloaders/update-loader/*.bin) from src/ with the core's toolchain.

One image per kind of flash: the flash steps are the core's (cores/arduino/internal/ch32rv_flash_ops.h), chosen by
the series' define. `--check` builds into a temporary directory and compares with the images here (CI)."""
import argparse
import pathlib
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
# (image, a series of the kind, flash for the loader, RAM start, RAM used: the body, a CRC table, one erase unit
# and the stack - under the 10 KB of the smallest CH32V203)
KINDS = (
    ("update-loader-256", "CH32V307", 0x1000, 0x20000000, 0x1800),      # 256-byte units: CH32V20x / V30x
    ("update-loader-4k", "CH32V407", 0x1000, 0x20000000, 0x3000),       # 4 KiB units: CH32V407 / V467
    ("update-loader-h41x", "CH32H417", 0x2000, 0x20100000, 0x4000),     # 8 KiB units, HCLK divided before a page is written
    ("update-loader-h416", "CH32H416", 0x1000, 0x20100000, 0x3000),     # the same flash, 4 KiB units (480K)
)


def series_defines(series: str) -> list[str]:
    """What the core's headers ask of a build for the series: boards.txt's own lines."""
    keys = {}
    for line in (ROOT / "boards.txt").read_text().splitlines():
        if line.startswith(f"{series}.build."):
            k, _, v = line[len(series) + 7:].partition("=")
            keys[k] = v
    v = keys["vector_variant"]
    return [f"-DCH32RV_SERIES_{series}", f"-DCH32RV_IRQNS=irqn_{v}.h", f"-DCH32RV_EXTIS=exti_{v}.h",
            *keys["core_defines"].split(), *keys["clock_defines"].split()]


def toolchain() -> pathlib.Path:
    found = sorted((ROOT / ".tools" / "ch32rv-toolchain").glob("*/bin/clang"))
    if not found:
        sys.exit("no toolchain under .tools/ch32rv-toolchain")
    return found[-1].parent


def build(out: pathlib.Path) -> None:
    tools = toolchain()
    for name, series, size, ram, span in KINDS:
        elf = out / f"{name}.elf"
        subprocess.run([str(tools / "clang"), "--target=riscv32-unknown-elf", "-march=rv32imac_zicsr", "-mabi=ilp32",
                        "-Oz", "-ffreestanding", "-nostdlib", "-fno-builtin", "-Wall", "-Wextra", "-Werror",
                        f"-I{ROOT / 'cores' / 'arduino'}", f"-I{ROOT / 'variants' / series}", *series_defines(series), f"-DLD_SP={ram + span:#x}",
                        f"-Wl,--defsym=LDSIZE={size:#x}", f"-Wl,--defsym=LDRAM={ram:#x}", f"-Wl,--defsym=LDSPAN={span:#x}",
                        f"-Wl,-T,{HERE / 'src' / 'loader.ld'}", str(HERE / "src" / "start.S"),
                        str(HERE / "src" / "loader.c"), "-o", str(elf)], check=True)
        subprocess.run([str(tools / "llvm-objcopy"), "-O", "binary", str(elf), str(out / f"{name}.bin")], check=True)
        elf.unlink()
        print(f"{name}.bin {(out / (name + '.bin')).stat().st_size} B")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--check", action="store_true", help="build elsewhere and compare with the images here")
    args = ap.parse_args()
    if not args.check:
        build(HERE)
        return 0
    with tempfile.TemporaryDirectory() as tmp:
        build(pathlib.Path(tmp))
        bad = [k[0] for k in KINDS
               if (pathlib.Path(tmp) / f"{k[0]}.bin").read_bytes() != (HERE / f"{k[0]}.bin").read_bytes()]
    if bad:
        print("not what src/ builds:", ", ".join(bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
