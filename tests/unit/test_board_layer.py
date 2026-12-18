"""The board layer rule holds in the tree, not just in the document.

docs/dev/board-layer-rules.ja.md draws one line: a variant may define a name only
when its value follows from silicon (series x SKU). A name that is a claim
about how a *board* is wired belongs to a product board, and a Generic board -
which is a silicon series, not a PCB - must not invent one.

Rules that live only in a document come back. Each of these was true when it
was written and none of them was checked, so they are asserted here instead:
every one of them would otherwise regress as a silent success - a placeholder
pad that blinks nothing, or a register map that quietly enters every sketch.
"""
import importlib.util
import pathlib
import re

import pytest

REPO = pathlib.Path(__file__).resolve().parents[2]


def _load_tool(relative, name):
    spec = importlib.util.spec_from_file_location(name, REPO / relative)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


_requirements = _load_tool("tools/generate/sketch_requirements.py", "sketch_requirements")
BadRequirement = _requirements.BadRequirement
requirements = _requirements.requirements

CORE = REPO / "cores" / "arduino"


VARIANTS = sorted((REPO / "variants").glob("*/pins_arduino.h"))
GENERIC_VARIANTS = [p for p in VARIANTS if p.parent.name.startswith("CH32")]
EXAMPLES = sorted((REPO / "libraries").glob("*/examples/**/*.ino"))


def _strip_comments(text: str) -> str:
    """Code only. A header comment naming LED_BUILTIN is documentation."""
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", " ", text)


def test_variants_are_present():
    """A glob that matched nothing would make every test below vacuous."""
    assert len(VARIANTS) >= 20, VARIANTS
    assert len(EXAMPLES) >= 20, EXAMPLES


@pytest.mark.parametrize("header", GENERIC_VARIANTS, ids=lambda p: p.parent.name)
def test_no_variant_defines_led_builtin(header):
    """LED_BUILTIN is a board's claim, and a Generic board is not a board.

    It used to be defined as the lowest-numbered pad common to every part in
    the series - a number with no meaning to the person reading it, on a pad
    with nothing attached. Only a product board, a sketch, or -DLED_BUILTIN on
    the command line may say where an LED is.
    """
    defined = re.findall(r"^\s*#\s*define\s+LED_BUILTIN\b",
                         header.read_text(encoding="utf-8"), re.M)
    assert not defined, (
        f"{header.relative_to(REPO)} defines LED_BUILTIN; see "
        f"docs/dev/board-layer-rules.ja.md")


def _reachable_headers(variant: pathlib.Path) -> set:
    """Every quoted header a sketch pulls in through Arduino.h.

    Quoted includes only: <stdint.h> and friends are the toolchain's business.
    Conditional includes are followed unconditionally, which is the safe
    direction here - the question is whether a path exists at all.
    """
    roots = (CORE, variant.parent, CORE / "api")
    seen, stack = set(), [CORE / "Arduino.h"]
    while stack:
        cur = stack.pop()
        if cur in seen or not cur.is_file():
            continue
        seen.add(cur)
        for name in re.findall(r'^\s*#\s*include\s+"([^"]+)"',
                               cur.read_text(encoding="utf-8"), re.M):
            for root in (cur.parent,) + roots:
                target = (root / name)
                if target.is_file():
                    stack.append(target.resolve())
                    break
    return {p.name for p in seen}


@pytest.mark.parametrize("header", VARIANTS, ids=lambda p: p.parent.name)
def test_the_register_map_stays_out_of_the_sketch(header):
    """Arduino.h must not reach ch32rv_registers.h: a sketch includes it by name (CH32RV.h does not either).

    ch32rv_pins.h repeats CH32RV_GPIO_PORT_BASE rather than including the register
    map, and says so in a comment; wiring_digital.c has a _Static_assert so the
    two constants cannot drift. Nothing checked the include boundary itself,
    so one `#include "internal/ch32rv_registers.h"` in ch32rv_pins.h would put 473 lines of
    register map into every sketch's namespace and no test would notice.
    """
    reachable = _reachable_headers(header)
    assert "Arduino.h" in reachable, "the walk found nothing; check the roots"
    assert "ch32rv_registers.h" not in reachable, (
        f"the register map reaches a sketch through Arduino.h on "
        f"{header.parent.name}; a sketch includes it by name "
        f"(docs/dev/board-layer-rules.ja.md)")


@pytest.mark.parametrize("ino", EXAMPLES, ids=lambda p: p.stem)
def test_examples_guard_led_builtin(ino):
    """An example may use LED_BUILTIN, but never assume it exists.

    Guarded means `#ifdef LED_BUILTIN` (the LED is a nicety) or
    `#ifndef LED_BUILTIN` + `#error` (the LED is the point, as in Blink).
    Without a guard the example simply stops compiling for everyone.
    """
    code = _strip_comments(ino.read_text(encoding="utf-8"))
    if "LED_BUILTIN" not in code:
        return
    assert re.search(r"#\s*if(n?)def\s+LED_BUILTIN", code), (
        f"{ino.relative_to(REPO)} uses LED_BUILTIN without an "
        f"#ifdef/#ifndef guard")


@pytest.mark.parametrize("ino", EXAMPLES, ids=lambda p: p.stem)
def test_example_requirements_parse(ino):
    """A `requires:` line names real capabilities, or the sweep lies.

    An unknown name reads as "no series has this", which skips every board and
    leaves a green run that built nothing. sketch_requirements raises instead;
    this is what makes sure the raise is never reached in CI.
    """
    try:
        requirements(ino.parent)
    except BadRequirement as e:
        pytest.fail(str(e))


def test_derived_example_capabilities():
    """ETHERNET follows the Network library's own series list (not ETH_MAC's
    clock enable, which V303 / V305 have without an Ethernet), SERIAL1 a second
    USART, and a #define requirement the variant's names (M007 has no A0)."""
    caps = _requirements.series_capabilities()
    eth = {s for s, c in caps.items() if "ETHERNET" in c}
    assert eth == {"CH32V208", "CH32V307", "CH32V317", "CH32V407", "CH32V467", "CH32H417"}
    assert "SERIAL1" not in caps["CH32M030"] and "SERIAL1" in caps["CH32X035"]
    unmet = _requirements.unmet
    need = {"caps": [], "defines": ["A0"], "flash": 0, "ram": 0}
    assert unmet(need, "CH32M007") and not unmet(need, "CH32V006")


def test_ethernet_part_profiles():
    """V203's ANY entry (32K / 10K) has no ETH; its RBT6 does, by part number,
    so an Ethernet example gets a profile for that part. V208CBU6's
    `!defined(...)` takes a part away and is not one. The 10M MAC's series
    build those examples at the clock labelled for Ethernet (at the default
    one ETH.begin() is false at compile time and the stack drops out)."""
    assert _requirements.ethernet_parts() == {"CH32V203RBT6": "CH32V203"}
    need = {"caps": ["ETHERNET"], "defines": [], "flash": 0, "ram": 0}
    assert _requirements.unmet(need, "CH32V203")
    assert not _requirements.unmet(need, "CH32V203", "CH32V203RBT6")
    assert _requirements.ethernet_clocks() == {"CH32V203": "120", "CH32V208": "120"}
    text = (REPO / "libraries/Network/examples/HttpGet/sketch.yaml").read_text(encoding="utf-8")
    assert "CH32V203:part=CH32V203RBT6,clock=120" in text and "CH32V208:part=ANY,clock=120" in text


def test_ch32rv_h_brings_in_the_object_and_not_the_register_layer():
    """CH32RV.h is the CH32RV object's header. The register map, the GPIO helpers, the pin encoding and the
    route tables are the core's own and are included by name (docs/reference/public-api.ja.md)."""
    text = _strip_comments((REPO / "libraries/CH32RV/src/CH32RV.h").read_text(encoding="utf-8"))
    includes = re.findall(r'#\s*include\s*[<"]([^>"]+)[>"]', text)
    assert includes == ["Arduino.h", "CH32RVSystem.h"], includes


# The startup variant (gen_exti) -> the device-data family whose AFIO_EXTICR it uses.
EXTICR_FAMILIES = {"v003": "CH32V003", "v00x": "CH32V006", "x035": "CH32X035", "x3x5": "CH32X315",
                   "h417": "CH32H417", "l103": "CH32L103", "v103": "CH32V103", "v205": "CH32V205",
                   "v20x_d6": "CH32V20x", "v20x_d8": "CH32V20x", "v20x_d8w": "CH32V20x", "v307_d8": "CH32V307",
                   "v307_d8c": "CH32V307", "v4x7": "CH32V407"}


def test_exticr_layout_matches_device_data():
    """The generator's AFIO_EXTICR layout (bits per line, lines per register) is the one registers.csv gives:
    EXTI1's width and where EXTI4 starts. X3x5 was listed with X035's 2-bit fields until 2026-11-12 (pin
    interrupts on ports C / D of CH32X315 never fired). M030 is not in registers.csv and keeps its EVT reading."""
    import csv
    table = REPO / ".tools" / "ch32-device-data" / "index" / "registers.csv"
    if not table.exists():
        pytest.skip("ch32-device-data is not fetched (.tools/ch32-device-data)")
    generate = _load_tool("tools/generate/generate.py", "generate_for_exticr")
    fields = {}
    with table.open(encoding="utf-8") as f:
        for r in csv.DictReader(f):
            if r["type"] == "AFIO" and "EXTICR" in r["register"] and r["field"] in ("EXTI1", "EXTI4") \
                    and r["kind"] != "value":
                fields.setdefault(r["family"], {})[r["field"]] = (r["offset"], int(r["bits"].split(":")[1]),
                                                                  int(r["bits"].split(":")[0]))
    wrong = []
    for variant, family in EXTICR_FAMILIES.items():
        f = fields[family]
        width = f["EXTI1"][2] - f["EXTI1"][1] + 1
        per_reg = 4 if f["EXTI4"][0] != f["EXTI1"][0] else 32 // width
        want = (width, per_reg)
        got = generate.EXTICR_LAYOUT.get(variant, generate.EXTICR_LAYOUT_DEFAULT)
        if got != want:
            wrong.append(f"{variant}: {got}, registers.csv ({family}) gives {want}")
    assert not wrong, "; ".join(wrong)
