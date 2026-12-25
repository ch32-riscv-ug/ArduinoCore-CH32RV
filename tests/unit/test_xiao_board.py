"""The Seeed Studio XIAO CH32X035: its PCB's facts, and no USB PD on it."""

import pathlib
import re

REPO = pathlib.Path(__file__).resolve().parents[2]
VARIANT = REPO / "variants/Seeed_XIAO_CH32X035"
PINS = (VARIANT / "pins_arduino.h").read_text(encoding="utf-8")
BOARDS = (REPO / "boards.txt").read_text(encoding="utf-8")
PREFIX = "SEEED_XIAO_X035"

# The schematic V1.00 and Seeed's page (D15: PB1 there, PB5 in the schematic - one lead of the chip).
PADS = ["PA0", "PA1", "PA2", "PA3", "PC19", "PC18", "PB10", "PB11", "PA5", "PA6",
        "PA7", "PC3", "PB0", "PB3", "PB4", "PB1", "PB6", "PB7"]


def test_the_board_is_the_series_board_with_its_own_part():
    for line in ("name=Seeed Studio XIAO CH32X035", "build.variant=Seeed_XIAO_CH32X035",
                 "menu.part.ANY.build.part=CH32X035G8U6", "menu.part.ANY.build.ch32rv_chip=CH32X035G8U6",
                 "menu.part.ANY.upload.maximum_size=63488"):      # the whole flash: no TinyUF2 kept
        assert f"\n{PREFIX}.{line}\n" in BOARDS, line
    menus = lambda b: set(re.findall(rf"^{b}\.menu\.(\w+)", BOARDS, re.M))
    assert menus(PREFIX) == menus("CH32X035") - {"resetpin"}      # the package has no NRST pad
    script = re.search(rf"^{PREFIX}\.menu\.part\.ANY\.build\.ldscript=(.*)$", BOARDS, re.M).group(1)
    assert (VARIANT / script).is_file()


def test_printed_numbers():
    table = re.search(r"^#define CH32RV_BOARD_PINS \{(.*?)\}", PINS, re.M | re.S).group(1)
    assert re.findall(r"P[A-F]\d+", table) == PADS
    assert f"#define CH32RV_BOARD_PIN_COUNT {len(PADS)}" in PINS
    names = dict(re.findall(r"^#define\s+(D\d+)\s+(P[A-F]\d+)\b", PINS, re.M))
    assert names == {f"D{n}": pad for n, pad in enumerate(PADS)}


def test_the_boards_own_names():
    names = dict(re.findall(r"^#define\s+(\w+)\s+(P[A-F]\d+)\b", PINS, re.M))
    assert {k: names[k] for k in ("LED_BUILTIN", "PIN_NEOPIXEL", "USER_BTN", "BAT_EN", "PIN_A4", "PIN_A5", "PIN_A6",
                                  "PIN_WIRE_SDA", "PIN_WIRE_SCL", "PIN_SPI_SS")} == {
        "LED_BUILTIN": "PA4", "PIN_NEOPIXEL": "PB8", "USER_BTN": "PB12", "BAT_EN": "PB9", "PIN_A4": "PC3",
        "PIN_A5": "PB0", "PIN_A6": "PC0", "PIN_WIRE_SDA": "PC19", "PIN_WIRE_SCL": "PC18", "PIN_SPI_SS": "PB3"}
    # Wire's default route is the one through those two pads.
    series = (REPO / "variants/CH32X035/pins_arduino.h").read_text(encoding="utf-8")
    routes = series[series.index("#define CH32RV_I2C1_ROUTES"):]
    route = re.search(r"\{ PC18, PC19, CH32RV_ROUTE_NO_PIN \}, (0x[0-9a-f]+)u", routes).group(1)
    assert f"#define CH32RV_I2C1_REMAP_VAL {route}u" in PINS


def test_no_usb_pd():
    """VBUS and the 5V pin stand 5.5 V: a sketch that could ask a charger for more must not build."""
    assert "#define CH32RV_BOARD_NO_USB_PD 1" in PINS
    header = (REPO / "libraries/CH32RVUsbPd/src/CH32RVUsbPd.h").read_text(encoding="utf-8")
    guard = re.search(r"^#include <Arduino\.h>.*?^#if defined\(CH32RV_BOARD_NO_USB_PD\)\n#error ", header, re.M | re.S)
    assert guard and guard.end() < header.index("class CH32RVUsbPd ")
    source = (REPO / "libraries/CH32RVUsbPd/src/CH32RVUsbPdSource.h").read_text(encoding="utf-8")
    assert '#include "CH32RVUsbPd.h"' in source


def test_wire_takes_the_debug_pads_on_this_board_alone():
    """Its only I2C is on PC18 / PC19: Wire.begin() hands them over without CH32RV.releaseDebugPins()."""
    macro = "CH32RV_BOARD_WIRE_TAKES_DEBUG_PINS"
    assert f"#define {macro} 1" in PINS
    assert [p.parent.name for p in (REPO / "variants").glob("*/pins_arduino.h")
            if macro in p.read_text(encoding="utf-8")] == [VARIANT.name]
    wire = (REPO / "libraries/Wire/src/Wire.cpp").read_text(encoding="utf-8")
    assert re.search(rf"^#ifdef {macro}\n    if \(debug_locked\(_scl_pin\).*\n        ch32rv_release_debug_pins\(\);", wire, re.M)
    assert wire.count("ch32rv_release_debug_pins();") == 1        # nothing else in Wire does
