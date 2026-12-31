"""An image holds its own length (_ch32rv_size_program, crt0_ch32.S), and Update refuses one that says more than
came. So the length must be the .bin's, byte for byte, whatever the sketch has: a CH32H417 sketch without
initialised variables said up to 12 bytes more (an empty section's load address is aligned too).
Every byte of the image belongs to a section as well: a probe leaves the others as they were, a .bin has them as 0.
Linked here with the real linker scripts, after .text of every length mod 16, with and without initialised data."""
import json
import os
import pathlib
import re
import subprocess

import pytest

REPO = pathlib.Path(__file__).resolve().parents[2]
CORE = REPO / "cores" / "arduino"


def toolchain_bin() -> pathlib.Path | None:
    """The toolchain's bin/: CH32_TOOLCHAIN_BIN, else the pinned one under <repo>/.tools
    (tools/index/fetch_tools.py --tool ch32rv-toolchain)."""
    override = os.environ.get("CH32_TOOLCHAIN_BIN")
    if override:
        path = pathlib.Path(override)
    else:
        frag = json.loads((REPO / "tools/index/tools_ch32rv_toolchain.json").read_text(encoding="utf-8"))
        path = REPO / ".tools" / frag["name"] / frag["version"] / "bin"
    return path if any((path / n).exists() for n in ("clang", "clang.exe")) else None


@pytest.fixture(scope="module")
def clang_bin() -> pathlib.Path:
    path = toolchain_bin()
    if path is None:
        pytest.skip("the toolchain is not fetched: uv run tools/index/fetch_tools.py --tool ch32rv-toolchain")
    return path


PROGRAM = r"""
#include <stdint.h>
#ifdef HAS_DATA
__attribute__((used)) volatile uint32_t word = 0x11223344u;
#endif
extern const char _ch32rv_size_program[];
__attribute__((section(ENTRY_SECTION), used, naked)) void ENTRY(void) {
    __asm__ volatile(".word _ch32rv_size_program\n .rept ENTRY_PAD\n .word 0\n .endr");
}
__attribute__((used, aligned(16))) void pad(void) { __asm__ volatile(".option push\n .option norvc\n .rept PAD\n nop\n .endr\n .option pop"); }
"""

LAYOUTS = {
    "V003": ("CH32V003", "ch32v003_16k_2k.ld", "rv32ec_zicsr", "ilp32e", []),
    "V307": ("CH32V307", "ch32v307_256k_64k.ld", "rv32imafc_zicsr", "ilp32f", []),
    "H417 V5F": ("CH32H417", "ch32h417_960k_896k.ld", "rv32imafc_zicsr", "ilp32f", [CORE / "v5f"]),
    "H417 V3F": ("CH32H417", "ch32h417_960k_896k.ld", "rv32imafc_zicsr", "ilp32f", []),
}


@pytest.mark.parametrize("data", [False, True], ids=["no-data", "data"])
@pytest.mark.parametrize("pad", [0, 1, 2, 3])
@pytest.mark.parametrize("layout", LAYOUTS)
def test_the_length_is_the_files(clang_bin, tmp_path, layout, pad, data):
    variant, ld, march, mabi, first = LAYOUTS[layout]
    ram_code = variant.startswith("CH32H41")
    defs = ['-DENTRY=_start', '-DENTRY_SECTION=".reset"'] if ram_code else \
        ['-DENTRY=_vector_base', '-DENTRY_SECTION=".vector"']
    src = tmp_path / "p.c"
    src.write_text(PROGRAM.replace("ENTRY_PAD", str(pad)).replace(".rept PAD", f".rept {pad}"))
    elf, out = tmp_path / "p.elf", tmp_path / "p.bin"
    subprocess.run([str(clang_bin / "clang"), "--target=riscv32-unknown-elf", f"-march={march}", f"-mabi={mabi}",
                    "-Os", "-ffunction-sections", "-fdata-sections", "-nostdlib", "-fuse-ld=lld", "-mno-relax",
                    *defs, *(["-DHAS_DATA", "-Wl,-u,word"] if data else []),
                    "-Wl,--gc-sections", "-Wl,-u,pad", "-Wl,--enable-non-contiguous-regions",
                    f"-Wl,-e,{'_start' if ram_code else '_vector_base'}",
                    *(f"-L{d}" for d in first), f"-L{CORE}", f"-L{REPO / 'variants' / variant}",
                    f"-T{REPO / 'variants' / variant / ld}", "-Wl,--defsym=__stack_size=512",
                    str(src), "-o", str(elf)], check=True, capture_output=True, text=True)
    subprocess.run([str(clang_bin / "llvm-objcopy"), "-O", "binary", str(elf), str(out)], check=True)
    image = out.read_bytes()
    assert int.from_bytes(image[:4], "little") == len(image)
    heads = subprocess.run([str(clang_bin / "llvm-objdump"), "-h", str(elf)], capture_output=True, text=True,
                           check=True).stdout
    # Idx Name Size VMA [LMA] Type: no LMA column where every section has it at its VMA
    loaded = sorted((int(m[4] or m[3], 16), int(m[2], 16), m[1]) for m in re.finditer(
        r"^\s*\d+\s+(\.\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)(?:\s+([0-9a-f]+))?\s+(?:TEXT|DATA)", heads, re.M)
        if int(m[2], 16))
    at = 0
    for lma, size, name in loaded:
        assert lma == at, (name, hex(lma), hex(at), heads)
        at = lma + size
    assert at == len(image), heads
