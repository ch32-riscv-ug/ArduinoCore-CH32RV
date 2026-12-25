#!/usr/bin/env python3
"""Generate boards.txt and linker scripts from ch32-device-data tables.

Reads the normalized CSV tables (parts.csv) and writes, per configured family:
  - boards.txt            (board entry + menu.part entry per part number)
  - variants/<VARIANT>/<ld>  (one MEMORY script per unique flash/sram combination)

Design rules (see docs/dev/board-layer-rules.ja.md):
  - one board per mirror family, menu.part lists every part number
  - deterministic ordering: canonical series order, then part number
  - generated files carry a DO-NOT-EDIT header; the source repo pin (commit,
    sha256 of index/manifest.csv) is recorded once, in
    vendor/ch32-device-data.lock.toml, so that an upstream bump touches one
    file rather than all of them
  - only ch32-device-data's public surface, index/, is read (its R-33:
    catalog/ and evidence/ are working layers, not a contract)
  - no timestamps in output so regeneration is idempotent (CI check mode)

Usage:
  generate.py --tables <ch32-device-data checkout root> --platform <platform dir> [--check]
"""
import argparse
import itertools
import csv
import difflib
import hashlib
import pathlib
import re
import textwrap
import tomllib
import subprocess
import sys

# svd.py sits next to this file; the tests import this module from elsewhere.
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from svd import gen_svd  # noqa: E402

# Per-family generation config. What is left here is either a decision of ours
# or a fact no table holds yet; everything ch32-device-data can answer is read
# from it instead (load_family_facts), so there is no second copy to drift.
#
#   from the tables   CH32RV_GPIO_PORT_WIDTH, CH32RV_HSI_HZ, CH32RV_HPRE_LINEAR,
#                     CH32RV_DM_DATA0_ADDR
#   checked against   flash_latency, SERIES_CONFIG's vectors variant
#     the tables
#   ours              march/mabi (which optional extensions to enable: the
#                     tables call CH32V407 RV32IMACB+Zve64x_zvbb and we build
#                     rv32imac with B - the vector unit only per function,
#                     ch32rv_vector.h), f_cpu (HSI direct today)
#   not in any table  systick64, adc_bits, i2c_has_rtr, and the CSR init values
#                     below - the CSR ones were read from the EVT startup
#                     assembly (no check compares them with it now)
#
# Startup/ISA parameters shared by every series in an EVT family, read from its
# EVT startup assembly.
# CH32RV_HPRE_LINEAR is which of the two AHB-prescaler encodings the family uses,
# read off its own EVT header (RCC_HPRE_DIV2 is 0x10 on one and 0x80 on the
# other); the two tables are written out in cores/arduino/wiring_time.c.
    # CH32V407 and CH32X315 carry flash_latency=0 because neither family has a
    # wait-state field: EVT never writes ACTLR on CH32V407, and CH32X315's
    # ACTLR holds FLASH_ACTLR_SCK_CFG, a flash-clock divider. Both used to be
    # written with a 1 of no traceable origin; check_family_facts rejects that
    # now. Raising CH32X315 past its default sets the divider in the setter's
    # own steps (sequenced_clock).
    # The CH32V006 family is rv32ec_zmmul, not rv32emc. CH32V00XRM p.1: "the
    # 'm' extension in RV32EmC implements the multiplication subset of the M
    # extension" - the V2C multiplies in hardware but cannot divide. Declaring
    # the full M lets GCC emit divu/remu, and the first one a sketch reaches is
    # HardwareSerial::begin's BRR computation, which traps: mcause=2 with mepc
    # on the divu, measured on CH32V006K8U6. Zmmul keeps the hardware multiply
    # and calls __udivsi3 (GCC >= 13). Do not "simplify" this back to rv32emc.
    # 96 MHz rather than the 144 the PLL can reach: ADCPRE divides by at most
    # 8, and f_ADC on these families is 14 MHz, so 144 would leave the ADC at
    # 18 MHz - out of spec with no way to fix it. 96/8 = 12 MHz is inside it,
    # and USB still gets its 48 MHz (PLLCLK/2). Defaults stay in spec.
# hse_hz: the crystal EVT's HSE_VALUE assumes (ch32*.h), which is what the
# _HSE rows of clock_configs.csv multiply up from - and what every bench board
# turned out to carry (2026-10-28: 8 MHz on V307 / V203 / L103, 24 MHz on V003
# / V006). A family with it gets the Clock Source menu (hse_series). V208's
# EVT crystal is 32 MHz with rows of their own. The EVT boards' schematics
# (EVT/PUB/SCHPCB) agree with HSE_VALUE: Y1 8 MHz on every M030 board, 20 MHz
# on the X305 / X315 ones, 25 MHz on the V407 / V467 and H417 ones.
#
# hse_sequenced: the crystal's setting is EVT's own HSE setter, its steps
# written out in EVT's order (clock_init.csv, CH32RV_CLOCK_HSE_SEQUENCE() under
# CH32RV_CLOCK_HSE_SEQ) rather than resolved into a PLL word: X315 takes its
# PLL from the USBHS / USBSS PLL whichever the oscillator, and V407's HSE
# settings at SYSCLK 120 and 240 MHz do (HSE x 9.6 is no multiplier), where
# its HSI ones use the main PLL. The HSI setting stays as it was.
FAMILY = {
    "CH32V003": dict(march="rv32ec_zicsr", mabi="ilp32e", f_cpu="24000000L",
                     defines="-DCH32RV_MSTATUS_INIT=0x1880 -DCH32RV_INTSYSCR_INIT=0x3",
                     systick64=0, flash_latency=0, adc_bits=10, i2c_has_rtr=0, hse_hz=24000000),
    "CH32V006": dict(march="rv32ec_zmmul_zicsr", mabi="ilp32e", f_cpu="24000000L",
                     defines="-DCH32RV_MSTATUS_INIT=0x1880 -DCH32RV_INTSYSCR_INIT=0x3",
                     systick64=0, flash_latency=1, adc_bits=12, i2c_has_rtr=0, hse_hz=24000000),
    "CH32V205": dict(march="rv32imc_zicsr", mabi="ilp32", f_cpu="8000000L",
                     defines="-DCH32RV_MSTATUS_INIT=0x88 -DCH32RV_INTSYSCR_INIT=0x7 "
                             "-DCH32RV_CORECFGR=0x21 -DCH32RV_CSR_BC1=0x1",
                     systick64=0, flash_latency=0, adc_bits=12, i2c_has_rtr=1, hse_hz=8000000),
    "CH32V20x": dict(march="rv32imac_zicsr", mabi="ilp32", f_cpu="96000000L",
                     defines="-DCH32RV_MSTATUS_INIT=0x88 -DCH32RV_INTSYSCR_INIT=0x3 "
                             "-DCH32RV_CORECFGR=0x1f",
                     systick64=1, flash_latency=0, adc_bits=12, i2c_has_rtr=1, hse_hz=8000000),
    "CH32V307": dict(march="rv32imafc_zicsr", mabi="ilp32f", f_cpu="96000000L",
                     defines="-DCH32RV_MSTATUS_INIT=0x6088 -DCH32RV_INTSYSCR_INIT=0x0b "
                             "-DCH32RV_CORECFGR=0x1f",
                     systick64=1, flash_latency=0, adc_bits=12, i2c_has_rtr=1, hse_hz=8000000),
    # CH32V407 / V467: the PLL's output reaches SYSCLK through CFGR2's SYSPLL
    # source, divider and gate, and the flash's own clock divider (SCKMOD) sits
    # behind the FLASH keys - EVT's SetSYSCLK_*_HSI order. The core runs on
    # HCLK = SYSCLK / 2 (DS / RM clock tree: the HB prescaler feeds the core).
    # The rows give every value; what is named here is only which fields.
    "CH32V407": dict(march="rv32imac_zicsr_b", mabi="ilp32", f_cpu="20000000L",
                     defines="-DCH32RV_MSTATUS_INIT=0x688 -DCH32RV_INTSYSCR_INIT=0x07 "
                             "-DCH32RV_CORECFGR=0x21 -DCH32RV_CSR_BC1=0x01 -DCH32RV_CSR805_CLR=0x100",
                     systick64=0, flash_latency=0, adc_bits=12, i2c_has_rtr=1,
                     hse_hz=25000000, hse_sequenced=True,
                     v4x7_clock=dict(syspll_src="RCC_SYSPLLSRC", syspll_gate="RCC_SYSPLL_GATE",
                                     sck_mask="FLASH_CTLR_SCKMOD", sck="FLASH_CTLR_SCKMOD_Div{}")),
    "CH32X035": dict(march="rv32imac_zicsr", mabi="ilp32", f_cpu="48000000L",
                     defines="-DCH32RV_MSTATUS_INIT=0x88 -DCH32RV_INTSYSCR_INIT=0x3 "
                             "-DCH32RV_CORECFGR=0x1f",
                     systick64=1, flash_latency=2, adc_bits=12, i2c_has_rtr=0),
    "CH32X315": dict(march="rv32imafc_zicsr", mabi="ilp32f", f_cpu="20000000L",
                     defines="-DCH32RV_MSTATUS_INIT=0x6088 -DCH32RV_INTSYSCR_INIT=0x07 "
                             "-DCH32RV_CORECFGR=0x123703E1 -DCH32RV_CSR_BC1=0x01",
                     systick64=0, flash_latency=0, adc_bits=12, i2c_has_rtr=0,
                     # The PLL comes from the USBHS / USBSS PLL (CFGR2, CTLR,
                     # CFGR0) and the flash clock divider moves with it: the
                     # setter's own steps are written out in EVT's order
                     # (clock_init.csv), not resolved into fields.
                     sequenced_clock=True, hse_hz=20000000, hse_sequenced=True),
    # CH32V103's table is a jump table and its startup never writes csr 0x804.
    # MPP = 3 (0x1888), not EVT's 0x88: sketches run in M mode on this part.
    # Its QingKe V3A has U mode but no gintenr (csr 0x800 reads 0 and ignores
    # writes, measured on CH32V103R8T6 2026-09-23), so in U mode nothing a
    # sketch can execute masks interrupts - mstatus traps (mcause 2), which hung
    # analogWrite/tone/Servo in the timer's critical sections. EVT's own
    # __disable_irq is "only used for Machine mode" for the same reason. U mode
    # protects nothing here anyway: no PMP is set up, so memory and peripherals
    # are open to it. tests/unit/test_startup_parameters.py pins this deviation.
    "CH32V103": dict(march="rv32imac_zicsr", mabi="ilp32", f_cpu="72000000L",
                     defines="-DCH32RV_MSTATUS_INIT=0x1888 -DCH32RV_MTVEC_MODE=1",
                     systick64=0, flash_latency=0, adc_bits=12, i2c_has_rtr=1, hse_hz=8000000),
    "CH32L103": dict(march="rv32imac_zicsr", mabi="ilp32", f_cpu="8000000L",
                     defines="-DCH32RV_MSTATUS_INIT=0x88 -DCH32RV_INTSYSCR_INIT=0x3 "
                             "-DCH32RV_CORECFGR=0x1f",
                     systick64=1, flash_latency=0, adc_bits=12, i2c_has_rtr=1, hse_hz=8000000),
    "CH32M030": dict(march="rv32imc_zicsr", mabi="ilp32", f_cpu="8000000L",
                     defines="-DCH32RV_MSTATUS_INIT=0x88 -DCH32RV_INTSYSCR_INIT=0x3 "
                             "-DCH32RV_CORECFGR=0x21 -DCH32RV_CSR_BC1=0x1",
                     systick64=0, flash_latency=0, adc_bits=12, i2c_has_rtr=0, hse_hz=8000000),
    # CH32H417: the V3F (hart 0, the core that runs from reset) on its own; the
    # V5F stays asleep. Same QingKe V3F as CH32X315, same CSR values in the EVT
    # startup. The code is copied from flash into the shared SRAM and runs
    # there (CH32RV_LOADCODE, sections_loadcode.ld): the code flash is not
    # zero-wait, and the EVT runs nothing from it but the copy.
    #
    # Its clock is EVT's SetSYSCLK_400M_CoreCLK_V5F_400M_V3F_100M_HSI: SYSCLK =
    # HSI x16 = 400 MHz, the V5F at SYSCLK (HPRE /1) and the V3F - this core,
    # HCLK, F_CPU - at SYSCLK / 4 (FPRE). At HSI's 25 MHz the USBSS DMA cannot
    # keep its 5 Gbit/s link fed: EP0 IN data came back with 32-byte blocks
    # repeated from byte 96 on (bench, 2026-10-21). The device-data row gives
    # the multiplier, the SYSPLL switch, FPRE and the flash SCK divider; what is
    # named here is only which fields those are.
    #
    # Both cores have B (RM 4: I, C, M, A, B, F); Zba/Zbb/Zbs made bit work
    # 4.5-4.7 times faster on either and slowed nothing (bench, 2026-11-11,
    # docs/dev/h417-cores.ja.md). Xw, the V5F's own extension, is not known
    # to this toolchain.
    "CH32H417": dict(march="rv32imafc_zicsr_zba_zbb_zbs", mabi="ilp32f", f_cpu="100000000L",
                     defines="-DCH32RV_MSTATUS_INIT=0x6088 -DCH32RV_INTSYSCR_INIT=0x07 "
                             "-DCH32RV_CORECFGR=0x123703E1 -DCH32RV_CSR_BC1=0x01 "
                             "-DCH32RV_LOADCODE=1",
                     systick64=0, flash_latency=0, adc_bits=12, i2c_has_rtr=1,
                     sysclk=400000000,
                     # The 25 MHz crystal every H41x board carries: USBSS and
                     # USBHS run their PLLs from it. The crystal comes first in
                     # Clock Source (hse_first): HSI is about 1 % off, and the
                     # UHSIF and HSADC rates derived from SYSCLK were off with it.
                     hse_hz=25000000, hse_first=True,
                     h41x_clock=dict(fpre_mask="RCC_FPRE",
                                     syspll_sel="RCC_SYSPLL_SEL", syspll_gate="RCC_SYSPLL_GATE",
                                     actlr_mask="FLASH_ACTLR_SCK_CFG",
                                     actlr="FLASH_ACTLR_LATENCY_HCLK_DIV{}")),
}

# Families whose code runs from RAM: the whole image (vectors, code, read-only
# data, initialised data) is copied there from flash at reset, and nothing but
# the reset jump and the copy runs from flash (CH32RV_LOADCODE,
# cores/arduino/sections_loadcode.ld). Value: (RAM origin, RAM length) - the
# region that then holds code, data and stack together.
#
# CH32H417: the V3F runs zero-wait only from SRAM; its code flash is not
# zero-wait, and the EVT copies everything out of it the same way. The region
# is the 512 KiB "shared code and data area" at 0x20100000 (RM 1.2.1), all of
# it given to the V3F while the V5F sleeps; ITCM / DTCM belong to the V5F.
# The tables carry the area's base (memory_map.csv SRAM) but not its size or
# the boot model, so both are ours.
LOADCODE_RAM = {
    "CH32H417": (0x20100000, 512 * 1024),
}

# Memory only the V5F layout uses (cores/arduino/v5f/sections_loadcode.ld):
# the V5F's 128 KiB ITCM and 256 KiB DTCM (RM 1.2.1, table 4-2). Named in every
# H41x linker script; the V3F layout leaves them alone.
LOADCODE_TCM = {
    "CH32H417": (("ITCM", 0x200A0000, 128 * 1024), ("DTCM", 0x200C0000, 256 * 1024)),
}

# One board per silicon series, so the board name matches the chip marking.
# Whether a series can be flashed is not configured here: it follows from
# whether ch32rv has a name for it (tools/index/ch32rv_chips.csv).
# Series it does not cover are still built - they guard the core against
# ISA/CSR regressions - and are listed like any other board (no "[compile
# only]" in the name since 2026-10-01: the boards are on order, and which
# series are verified lives in docs/reference/support-status, not in board names).
SERIES_CONFIG = {
    "CH32V003": dict(family="CH32V003", vectors="v003"),
    "CH32V002": dict(family="CH32V006", vectors="v00x"),
    "CH32V004": dict(family="CH32V006", vectors="v00x"),
    "CH32V005": dict(family="CH32V006", vectors="v00x"),
    "CH32V006": dict(family="CH32V006", vectors="v00x"),
    "CH32V007": dict(family="CH32V006", vectors="v00x"),
    "CH32M007": dict(family="CH32V006", vectors="v00x"),
    "CH32V103": dict(family="CH32V103", vectors="v103"),
    "CH32V203": dict(family="CH32V20x", vectors="v20x_d6"),
    "CH32V208": dict(family="CH32V20x", vectors="v20x_d8w"),
    "CH32V303": dict(family="CH32V307", vectors="v307_d8"),
    # D8C, not D8: ch32v30x.h says so ("CH32V307x-CH32V305x-CH32V317x") and
    # evt_variants.csv carries the same mapping. CH32V305 is the USB-HS part,
    # and the D8 table leaves USBHS_IRQHandler and USBHSWakeup_IRQHandler
    # reserved, so building it as D8 left its headline peripheral with no
    # vector at all.
    "CH32V305": dict(family="CH32V307", vectors="v307_d8c"),
    "CH32V307": dict(family="CH32V307", vectors="v307_d8c"),
    "CH32V317": dict(family="CH32V307", vectors="v307_d8c"),
    "CH32X033": dict(family="CH32X035", vectors="x035"),
    "CH32X035": dict(family="CH32X035", vectors="x035"),
    "CH32L103": dict(family="CH32L103", vectors="l103"),
    "CH32M103": dict(family="CH32L103", vectors="l103"),
    "CH32V205": dict(family="CH32V205", vectors="v205"),
    "CH32V407": dict(family="CH32V407", vectors="v4x7"),
    "CH32V467": dict(family="CH32V407", vectors="v4x7"),
    "CH32X305": dict(family="CH32X315", vectors="x3x5"),
    "CH32X315": dict(family="CH32X315", vectors="x3x5"),
    "CH32M030": dict(family="CH32M030", vectors="m030"),
    "CH32H415": dict(family="CH32H417", vectors="h417"),
    "CH32H416": dict(family="CH32H417", vectors="h417"),
    "CH32H417": dict(family="CH32H417", vectors="h417"),
}

# CH32V203CCT6 is a CH32V205 die sold under a V203 part number: it ships in the
# CH32V205 EVT repository and needs the V205 startup, so it belongs to that board.
SKU_BOARD_OVERRIDE = {"CH32V203CCT6": "CH32V205"}

INTERRUPTS_CSV = pathlib.Path(__file__).parent / "interrupts" / "interrupts.csv"

def pin_menu_id(kind: str, n: int) -> str:
    """The id of a pin-assignment menu (USARTn, I2Cn, SPIn) - the FQBN option's name. Arduino IDE 2 lists a board's
    menus in the order of their ids, not boards.txt's: the common prefix keeps the pin menus together. The number is
    not zero-padded, the same for every kind (the user, 2026-12-01; IDE 2 then lists USART10 after USART1)."""
    return f"pin_{kind}{n}"


MENU_HEADER = ("menu.part=Part Number\nmenu.clock=CPU Clock\nmenu.clocksrc=Clock Source\nmenu.rtcclock=RTC Clock\nmenu.opt=Optimize\nmenu.float=Floating Point\nmenu.parsefloat=parseFloat\n"
               + "".join(f"menu.{pin_menu_id('usart', n)}=USART{n}\n" for n in range(1, 11))
               + "".join(f"menu.{pin_menu_id('i2c', n)}=I2C{n}\n" for n in range(1, 3))
               + "".join(f"menu.{pin_menu_id('spi', n)}=SPI{n}\n" for n in range(1, 4))
               + "menu.core=CPU Core\n"
               + "menu.v5ferratum=V5F Branch Erratum\n"
               + "menu.vio18=VIO18 Supply\n"
               + "menu.appstart=App Start\n"
               + "menu.ramsplit=Flash / RAM Split\n"
               + "menu.resetpin=Reset Pin\n"
               + "menu.wdtautostart=Watchdog Auto Start\n"
               + "menu.erase=Erase All Flash Before Sketch Upload\n"
               + "menu.unprotect=Remove Read Protection Before Sketch Upload\n"
               + "menu.debuglevel=Core Debug Level\n"
               + "menu.stack=Stack Size\n"
               + "menu.stackcheck=Stack Check\n"
               + "menu.update=Remote Update\n")

# Per-instance menus (ADR-0015): AUTO binds in begin(), Disable links
# nothing, FIX fixes one route at build time. The point is to let a small
# part's board drop what it cannot use, so the menus start on the small series;
# the core and the Wire / SPI libraries read CH32RV_<KIND>n_MODE and treat a
# missing one as AUTO. Every series gets them; a series where they turn out to
# be too many can be left out here (None = all).
PERIPH_MENU_SERIES = None

# kind -> (menu id prefix, macro prefix, roles in route order, instance numbers)
PERIPH_MENU_KINDS = (
    ("usart", "USART", ("TX", "RX"), range(1, 11)),
    ("i2c", "I2C", ("SCL", "SDA"), range(1, 3)),
    ("spi", "SPI", ("SCK", "MISO", "MOSI"), range(1, 4)),
)
# The kinds whose menu also offers Software: the library has a bit-banged bus
# of the same type (SoftWire, SoftSPI). USART has none.
SOFTWARE_KINDS = ("i2c", "spi")


# The variant header's own name for each kind's default pins, for an instance
# with no AFIO field (one fixed route; V205 / X305 / X315, and I2C2 / SPI2 on
# the larger parts): its menu offers that route alone.
VARIANT_PIN_PREFIX = {"usart": "SERIAL", "i2c": "I2C", "spi": "SPI"}


def default_pins(variant: str, kind: str, n: int, roles: tuple):
    """The pad names the variant header gives instance n's default route, or None."""
    names = []
    for role in roles:
        m = re.search(rf"^#define CH32RV_{VARIANT_PIN_PREFIX[kind]}{n}_{role} (P[A-Z]\d+)\b",
                      variant, re.M)
        if not m:
            return None
        names.append(m.group(1))
    return names


def periph_menu(board: str, series: str, parts: list, pins_by_kind: dict,
                remap: dict, forbidden: dict = {}, variant: str = "") -> list[str]:
    """The per-instance menus for one board, and the build.periph_defines line
    that collects them. Empty for a series without the menus."""
    if PERIPH_MENU_SERIES is not None and series not in PERIPH_MENU_SERIES:
        return [f"{board}.build.periph_defines="]
    lines, uses = [], []
    # A FIX entry on a debug pin (SDI) or a strap (NRST / BOOT) of any part says
    # so: choosing it is allowed, but the board loses that function.
    straps = set().union(*(forbidden.get(pn, set()) for pn in parts)) if parts else set()
    for kind, macro, roles, numbers in PERIPH_MENU_KINDS:
        for n in numbers:
            rows = route_table(series, parts, pins_by_kind[kind], remap, kind, roles, n)
            fixed = None
            if not rows:
                fixed = default_pins(variant, kind, n, roles)
                if not fixed:
                    continue
            key = f"build.{kind}{n}_mode"
            uses.append("{" + key + "}")
            pfx = f"{board}.menu.{pin_menu_id(kind, n)}"
            lines.append(f"{pfx}.auto=Auto (default)")
            lines.append(f"{pfx}.auto.{key}=")
            lines.append(f"{pfx}.off=Off")
            lines.append(f"{pfx}.off.{key}=-DCH32RV_{macro}{n}_MODE=0")
            if fixed:
                # No AFIO field: the one route the variant names, no remap to write.
                label = ", ".join(f"{r}:{x}" for r, x in zip(roles, fixed))
                fix = " ".join(f"-DCH32RV_{macro}{n}_FIX_{r}={x}" for r, x in zip(roles, fixed))
                ident = "_".join(x.lower() for x in fixed)
                lines.append(f"{pfx}.{ident}={label}")
                lines.append(f"{pfx}.{ident}.{key}=-DCH32RV_{macro}{n}_MODE=2 {fix} "
                             f"-DCH32RV_{macro}{n}_FIX_V1=0x00000000u "
                             f"-DCH32RV_{macro}{n}_FIX_V2=0x00000000u")
            # A pad set listed under two route numbers (the value that selects
            # it differs by die, V203 UART4 PB0 / PB1) has no single value a
            # board-wide FIX could write: it is left to setPins() and the part
            # number's own table.
            seen = die_ambiguous(series, parts, pins_by_kind[kind], remap, kind, roles, n)
            for value, pads, v1, v2 in rows:
                # Two routes can put the same pins in these roles and differ only
                # in a signal the menu does not name (NSS, CK): one entry, the
                # lower route number, so the list has no identical labels.
                if pads in seen:
                    continue
                seen.add(pads)
                names = [pad_name(*p) for p in pads]
                label = ", ".join(f"{r}:{x}" for r, x in zip(roles, names))
                fix = " ".join(f"-DCH32RV_{macro}{n}_FIX_{r}={x}" for r, x in zip(roles, names))
                warn = " [debug/strap pin]" if any(p in straps for p in pads) else ""
                # The option id names the pins, in role order, so an FQBN says
                # what it selects: ...:pin_i2c1=pc2_pc1 is SCL PC2, SDA PC1.
                ident = "_".join(x.lower() for x in names)
                lines.append(f"{pfx}.{ident}={label}{warn}")
                lines.append(f"{pfx}.{ident}.{key}=-DCH32RV_{macro}{n}_MODE=2 {fix} "
                             f"-DCH32RV_{macro}{n}_FIX_V1=0x{v1:08x}u "
                             f"-DCH32RV_{macro}{n}_FIX_V2=0x{v2:08x}u")
            if kind in SOFTWARE_KINDS:
                # The name this instance backs (Wire, SPI ...) bit-banged on its
                # default pins, with no hardware code linked (ch32rv_instances.h).
                lines.append(f"{pfx}.software=Software")
                lines.append(f"{pfx}.software.{key}=-DCH32RV_{macro}{n}_MODE=3")
    lines.append(f"{board}.build.periph_defines={' '.join(uses)}")
    return lines


# Floating point in printf / scanf is opt-in (ADR-0004, approved 2026-10-01).
# picolibc is built with its integer-only printf and scanf as the default
# (ch32rv-toolchain's build-runtimes.sh); the picolibc entries make its double
# ones the vfprintf / vfscanf (cores/arduino/ch32rv_vf*_libc.c), linked only
# when a sketch formats or parses. Every board gets every entry: the choice
# is per sketch.
# The Floating Point menu: (key, label, fp_flags for every compile, picolibc's
# KB). Float is AVR's way (its double is 32 bits): float
# arithmetic, constants included; print(float), String(float) and %f share the
# core's fixed-point text (cores/arduino/internal/ch32rv_format.h). printf's %f links
# floating point only where the entry says so; without it %f prints as written.
# Stream::parseFloat has a menu of its own (parsefloat): it adds the digits up in
# double (the nearest float, links double arithmetic), in integers (the nearest
# float to 11 digits) or in float (the smallest, the last bit off on one input
# in eight) (cores/arduino/internal/ch32rv_parse_float.h). Its first entry defines
# nothing and parses the way the arithmetic does: integers under Float, double
# under Double - the picolibc entries' way, and with the default Float + %f, the
# default before the menus were split.
# -cl-single-precision-constant: unsuffixed floating constants are float.
_F32 = "-DCH32RV_FP_FLOAT=1 -cl-single-precision-constant"
_PF = "-DCH32RV_PRINTF_FLOAT=1"
_LIBCP = "-DCH32RV_PRINTF_LIBC=1"
_LIBCS = "-DCH32RV_SCANF_LIBC=1"
# (key, label, fp_flags, picolibc's KB). The KB are what one sscanf("%f") +
# snprintf("%f %e %g") sketch grows by over the Double entry (CH32X035,
# 2026-11-12; V003 and V307 within 1 KB of it); 9 KB of them leave a 16 KB
# part little room (V003: 16,328 B of 16,384 for dblfs, 16 B over for
# libcfps). The default (first) is Float with printf's %f on every board: a
# sketch that prints a float is 2.1-2.5 KB smaller than under Double, and one
# that uses neither floats nor printf pays nothing under any entry; only
# printf without floats pays for %f (+1.0 KB on V003, +0.9 KB on X035 and
# V307), and printf is a luxury on a 16 KB part anyway
# (docs/guide/printf-float.ja.md). The rest go smallest first by what each links:
# soft-float before soft-double, printf's %f after what it adds to, picolibc
# last.
RTLIB_MENU = (
    ("float_printf", "Float, printf %f (default)", f"{_F32} {_PF}", 0),
    ("float", "Float", _F32, 0),
    ("double", "Double", "", 0),
    ("double_printf", "Double, printf %f", _PF, 0),
    ("double_libc_printf", "Double, libc printf %f %e %g", _LIBCP, 6),
    ("double_libc_scanf", "Double, libc scanf %f", _LIBCS, 5),
    ("double_printf_scanf", "Double, printf %f, libc scanf %f", f"{_PF} {_LIBCS}", 9),
    ("float_printf_scanf", "Float, printf %f, libc scanf %f", f"{_F32} {_PF} {_LIBCS}", 6),
    ("double_libc_printf_scanf", "Double, libc printf/scanf %f %e %g", f"{_LIBCP} {_LIBCS}", 9),
)
# (key, label, parse_defines). On V003 a parseFloat sketch is 4836 B in float,
# 5848 B in integers and 8012 B in double (2026-10-31).
PARSEFLOAT_MENU = (
    ("auto", "Auto: as Floating Point (default)", ""),
    ("int", "Integers only", "-DCH32RV_PARSE_FLOAT=2"),
    ("float", "Float", "-DCH32RV_PARSE_FLOAT=3"),
    ("double", "Double", "-DCH32RV_PARSE_FLOAT=1"),
)


# CH32H41x: the supply of the high-speed pins (VIO18 - PB0-1, PC0-3, PD0-7,
# PE7-15 and more). The chip's LDO starts at the voltage its XO strap selects,
# which on the evaluation board is 1.2 V, so those pins drive 1.2 V highs until
# something says otherwise. The default leaves the strap alone: a board may
# have 1.8 V parts on VIO18. CH32RV.setVio18Millivolts() changes it at run time.
VIO18_MENU = (
    ("strap", "Keep chip strap (default)", ""),
    ("3v3", "3.3 V", "-DCH32RV_VIO18_MV=3300"),
    ("2v5", "2.5 V", "-DCH32RV_VIO18_MV=2500"),
    ("1v8", "1.8 V", "-DCH32RV_VIO18_MV=1800"),
    ("1v2", "1.2 V", "-DCH32RV_VIO18_MV=1200"),
)


# The Flash / RAM split of CH32V303/V307/V317 (RM 32.4.6, Table 32-4: USER
# option byte [7:5]): of the 320 KB of SRAM, how much holds the zero-wait copy
# of the flash and how much is RAM. Only the parts the RM names have it; the
# rest keep their own linker script and ignore the menu. The linker script
# follows the menu, and ch32rv_ramsplit.c sets the chip to match at boot.
# The size limits are in the menu's entries: arduino-cli reads
# upload.maximum_size as a number, without expanding {...}. Menus merge in the
# order of the menu.* lines, so on CH32V303 the menu's limits also stand for
# CBT6 / RBT6, which have no split - their linker script stays their own and
# still stops an overflow. CH32RV_RAMSPLIT_RAM_KB tells libraries the RAM
# (the Network library sizes lwIP by it).
# (id, label, flash KB, RAM KB, USER value, the USER bits that decide it)
RAMSPLIT_MENU = (
    ("256k_64k", "256 KB flash + 64 KB RAM (factory)", 256, 64, 0xA0, 0xC0),
    ("224k_96k", "224 KB flash + 96 KB RAM", 224, 96, 0x60, 0xC0),
    ("192k_128k", "192 KB flash + 128 KB RAM", 192, 128, 0x20, 0xC0),
    ("288k_32k", "288 KB flash + 32 KB RAM", 288, 32, 0xE0, 0xE0),
    ("128k_192k", "128 KB flash + 192 KB RAM (newer lots only)", 128, 192, 0xC0, 0xE0),
)
RAMSPLIT_PARTS = ("CH32V303RC", "CH32V303VC", "CH32V307RC", "CH32V307WC", "CH32V307VC",
                  "CH32V317VC", "CH32V317WC", "CH32V317SC")
# CH32V407 / V467 (RM p.587, USER bit 6 RAM_CODE_MOD; device-data memory_configs.csv): two
# splits of the code-and-RAM SRAM. The loaded value shows in FLASH_OBR bit 8, as the RM
# says (the EVT's bit 9 is not it: a V407WEU6 with USER 0xBF read OBR 0x03FFFEFC), so the
# boot check reads it the way it reads V30x's. KEU6 (480 KB) has no such split.
RAMSPLIT_MENU_V407 = (
    ("512k_200k", "512 KB flash + 200 KB RAM (factory)", 512, 200, 0x00, 0x40),
    ("576k_136k", "576 KB flash + 136 KB RAM", 576, 136, 0x40, 0x40),
)
RAMSPLIT_PARTS_V407 = ("CH32V407RET6", "CH32V407VET6", "CH32V407WEU6",
                       "CH32V467RET6", "CH32V467VET6", "CH32V467WEU6")

# CH32V203RB and CH32V208 (RM 32.4.6, the same USER [7:5] as V30x's; device-data memory_configs.csv): of the
# 192 KB under the flash's zero-wait copy and the RAM, 128 / 144 / 160 KB of zero-wait flash. The rest of the
# 480K die stays FLASH_FAR (read on V203RBT6 to its end, 2026-12-04).
RAMSPLIT_MENU_V20X = (
    ("128k_64k", "128 KB flash + 64 KB RAM (factory)", 128, 64, 0x00, 0xC0),
    ("144k_48k", "144 KB flash + 48 KB RAM", 144, 48, 0x40, 0xC0),
    ("160k_32k", "160 KB flash + 32 KB RAM", 160, 32, 0x80, 0x80),
)
RAMSPLIT_PARTS_V20X = ("CH32V203RB", "CH32V208")


def ramsplit_entries(series: str) -> tuple:
    if series in ("CH32V407", "CH32V467"):
        return RAMSPLIT_MENU_V407
    if series in ("CH32V203", "CH32V208"):
        return RAMSPLIT_MENU_V20X
    return RAMSPLIT_MENU


def ramsplit_part(pn: str) -> bool:
    return pn.startswith(RAMSPLIT_PARTS + RAMSPLIT_PARTS_V20X) or pn in RAMSPLIT_PARTS_V407


def ramsplit_menu(board: str, series: str, limits: bool) -> list[str]:
    """No key here is one another menu sets: of two menus setting one key, arduino-cli (1.5.1) takes either, and
    not the same one every build. The sizes go to keys of the menu's own (build.ramsplit_*), which the parts that
    have the split refer to; upload.maximum_size / maximum_data_size, which cannot refer to anything, are set here
    only where every part of the board has the split (limits) - elsewhere the Part Number menu sets them, a part
    with the split to the largest of the splits, and the linker script of the split is what stops an overflow."""
    lines = []
    loader = series in UPDATE_LOADER
    for key, label, flash, ram, user, mask in ramsplit_entries(series):
        pfx = f"{board}.menu.ramsplit.{key}"
        lines.append(f"{pfx}={label}")
        lines.append(f"{pfx}.build.ramsplit_ld={key}")
        if limits:
            lines.append(f"{pfx}.upload.maximum_size={flash * 1024}")
            lines.append(f"{pfx}.upload.maximum_data_size={ram * 1024}")
        lines.append(f"{pfx}.build.ramsplit_flash={flash * 1024}")
        lines.append(f"{pfx}.build.ramsplit_ram={ram * 1024}")
        # The code flash past the split's zero-wait part (FLASH_FAR, CH32RV_FLASH_FAR_STORE): the 480K die of
        # V303/V305/V307/V317 RC / VC / WC / SC (CH32V307VCT6 erased and programmed to 0x08077FFF from a sketch, a
        # store at 0x08078000 faults, 2026-12-04), V407 / V467's 992K.
        # V208's whole flash is in no datasheet note: no FLASH_FAR there.
        die = 992 if series in ("CH32V407", "CH32V467") else flash if series == "CH32V208" else 480
        lines.append(f"{pfx}.build.ramsplit_far={(die - flash) * 1024}")
        if loader:
            u = update_layout(series, flash * 1024, die * 1024)
            lines.append(f"{pfx}.build.ramsplit_update_flash={u['area']}")
            lines.append(f"{pfx}.build.ramsplit_update_far={u['far']}")
        lines.append(f"{pfx}.build.ramsplit_user=-DCH32RV_RAMSPLIT_USER={user:#04x}u -DCH32RV_RAMSPLIT_MASK={mask:#04x}u"
                     f" -DCH32RV_RAMSPLIT_RAM_KB={ram}")
    return lines

# The Reset Pin of the series whose reset input is an option byte setting
# (USER [4:3] RST_MODE; X305/X315 USER bit 3 CFGRSTEN), checked at boot by
# ch32rv_option_user.c. Each series defaults to its factory value (RM, device-data
# option_byte_fields.csv): the reset pin on V002-V006 - and so on UIAPduino,
# whose HID bootloader stays only after a reset from that pin - a GPIO on
# V007/M007, X033/X035, M030 and X305/X315 (read 0xFF on the bench's X315).
# The factory entry builds nothing in and leaves the chip as it is set: the
# check and the rewrite cost 276 bytes on V003 (16 KB). Only the other entry
# makes every boot compare and, once, rewrite. Its reset is the factory's on
# V00x (12 ms of the pin ignored); the longest the RM offers on the others
# (X035 12 ms, M030 1 ms; X3x5 has one).
# (USER value with the reset pin, USER value as a GPIO, the bits, factory entry)
RSTPIN = {
    **{s: (0x10, 0x18, 0x18, "reset") for s in ("CH32V002", "CH32V003", "CH32V004", "CH32V005", "CH32V006")},
    **{s: (0x10, 0x18, 0x18, "gpio") for s in ("CH32V007", "CH32M007", "CH32X033", "CH32X035", "CH32M030")},
    **{s: (0x00, 0x08, 0x08, "gpio") for s in ("CH32X305", "CH32X315")},
}


def rstpin_defines(series: str, key: str) -> str:
    reset, gpio, mask, _ = RSTPIN[series]
    return f"-DCH32RV_RSTPIN_USER={reset if key == 'reset' else gpio:#04x}u -DCH32RV_RSTPIN_MASK={mask:#04x}u"


# The option byte menus (Reset Pin, Watchdog) open on "keep": nothing built in,
# the chip as it is set - a sketch that never touches the menu pays nothing.
# Each value is an entry of its own that sets the chip at boot, the factory one
# too, so a chip changed once (by another sketch, by ch32rv) can be brought
# back from the menu (docs/adr/0017-option-byte-menus.ja.md).
KEEP_LABEL = "Keep chip setting (default)"


def rstpin_menu(board: str, series: str) -> list[str]:
    factory = RSTPIN[series][3]
    entries = {"reset": "Reset pin (NRST)", "gpio": "GPIO"}
    lines = [f"{board}.menu.resetpin.keep={KEEP_LABEL}",
             f"{board}.menu.resetpin.keep.build.rstpin_defines="]
    for key in sorted(entries, key=lambda k: k != factory):
        mark = " (factory)" if key == factory else ""
        lines.append(f"{board}.menu.resetpin.{key}={entries[key]}{mark}")
        lines.append(f"{board}.menu.resetpin.{key}.build.rstpin_defines={rstpin_defines(series, key)}")
    return lines


# Whether an upload erases the whole flash first (platform.txt
# upload.erase_args). Disabled first and empty: ch32rv's default rewrites the
# sketch's pages and keeps the flash tail a sketch declared with
# CH32RV_FLASH_STORE, which costs 1 s or so over erasing the whole chip
# (V003 16 KB 3.1 s against 2.3 s, V307 96 KB 5.0 s against 4.0 s; ch32rv
# 0.25). An upload.* property, so changing it rebuilds nothing. DFU and HID
# cannot erase the chip and refuse Enabled; the HID-only UIAPduino board has
# no menu.
# As arduino-esp32's "Erase All Flash Before Sketch Upload": the sketch's own
# pages are rewritten either way, so the question is only the rest
# (CH32RV_FLASH_STORE data among it).
ERASE_MENU = (
    ("none", "Disabled (default)", ""),
    ("all", "Enabled", "--erase chip"),
)


def erase_menu(board: str) -> list[str]:
    lines = []
    for key, label, args in ERASE_MENU:
        lines.append(f"{board}.menu.erase.{key}={label}")
        lines.append(f"{board}.menu.erase.{key}.upload.erase_args={args}")
    return lines


# Whether an upload first turns the chip's read protection off (platform.txt
# upload.unprotect_args, ch32rv 0.38.0 --unprotect). Disabled first and empty:
# ch32rv then stops before writing a read-protected chip (exit 21,
# error[target-protected]) and says how to turn it off. Enabled passes
# --unprotect: protection on is turned off, which erases all of code flash
# (CH32RV_FLASH_STORE data and anything else the sketch kept), then the sketch
# is written; protection off does nothing. Choosing the entry is the consent,
# so ch32rv asks for no --yes. Every route takes it: DFU does nothing (its
# bootloader does not run on a protected chip), HID cannot turn protection off
# and stops with a hint (a debug probe's `ch32rv recover --method unprotect`).
# Disabled by default because those who protect a chip do not want it read,
# and the erase reaches past the sketch. Some boards ship protected (PPVision
# CH32X035); docs/upload-routes says to pick Enabled for that first upload.
UNPROTECT_MENU = (
    ("none", "Disabled (default)", ""),
    ("remove", "Enabled (erases all flash)", "--unprotect"),
)


def unprotect_menu(board: str) -> list[str]:
    lines = []
    for key, label, args in UNPROTECT_MENU:
        lines.append(f"{board}.menu.unprotect.{key}={label}")
        lines.append(f"{board}.menu.unprotect.{key}.upload.unprotect_args={args}")
    return lines


# Core Debug Level, id debuglevel - lower case like every menu id here (platform.txt build.code_debug -> CORE_DEBUG_LEVEL,
# cores/arduino/ch32rv_log.h): which log_e() .. log_v() calls in the core and
# libraries are compiled in. arduino-esp32's menu id, values and labels. None
# first and the default: any level links the printf formatting (about 2.6-2.8
# KB on V003 / V203, measured 2026-12-01) and about 50 bytes per log call,
# too much to impose on a 16 KB part that never reads the log.
DEBUG_LEVEL_MENU = (
    ("none", "None (default)", 0),
    ("error", "Error", 1),
    ("warn", "Warn", 2),
    ("info", "Info", 3),
    ("debug", "Debug", 4),
    ("verbose", "Verbose", 5),
)


def debug_level_menu(board: str) -> list[str]:
    lines = []
    for key, label, level in DEBUG_LEVEL_MENU:
        lines.append(f"{board}.menu.debuglevel.{key}={label}")
        lines.append(f"{board}.menu.debuglevel.{key}.build.code_debug={level}")
    return lines


def stack_default(ram: int, loadcode: bool) -> int:
    """The stack the linker reserves above the heap (platform.txt's
    --defsym=__stack_size). The heap may grow up to the reservation, so a
    deeper stack writes over the heap's top: the OEP probe firmware on H417
    did with 2 KiB (2026-11-14). A sixteenth of the RAM as a power of two,
    512 B to 4 KiB (V003's 2 KB part keeps 512); the families that run from
    RAM (H41x, 512 KiB) 16 KiB."""
    if loadcode:
        return 16384
    size = 512
    while size * 2 <= min(ram // 16, 4096):
        size *= 2
    return size


def stack_menu(board: str, ram: int, loadcode: bool) -> list[str]:
    """Stack Size: the default first, then the powers of two from 512 B up to
    a quarter of the RAM (64 KiB at most). Parts of 4 KiB of RAM or less also
    offer 384 B below the default: a sketch whose large data is global gives
    the reservation to its globals. No 256 B: measured on V003 with Stack Check
    (2026-12-09), Serial's print / printf go 280 B deep, float printf 324 B,
    SoftUsbEcho under traffic 336 B, SoftUsbOledMonitor 512 B; only Blink
    (80), SPI (116) and Wire (184) stayed under 256."""
    default = stack_default(ram, loadcode)
    sizes = [384] if ram <= 4096 and not loadcode else []
    size = 512
    while size <= min(max(ram // 4, default), 65536):
        sizes.append(size)
        size *= 2
    label = lambda n: f"{n // 1024} KB" if n >= 1024 else f"{n} B"
    ident = lambda n: f"{n // 1024}k" if n >= 1024 else f"{n}b"
    lines = [f"{board}.menu.stack.{ident(default)}={label(default)} (default)",
             f"{board}.menu.stack.{ident(default)}.build.stack_size={default}"]
    for n in sizes:
        if n != default:
            lines.append(f"{board}.menu.stack.{ident(n)}={label(n)}")
            lines.append(f"{board}.menu.stack.{ident(n)}.build.stack_size={n}")
    return lines


def stackcheck_menu(board: str) -> list[str]:
    """Stack Check (internal/ch32rv_stack.h): off by default (docs: its cost);
    on, the reservation is filled before setup() and SysTick resets the part
    with getResetReason() panic once the stack reaches its bottom."""
    return [f"{board}.menu.stackcheck.off=Off (default)",
            f"{board}.menu.stackcheck.off.build.stackcheck_defines=",
            f"{board}.menu.stackcheck.on=Reset on overflow",
            f"{board}.menu.stackcheck.on.build.stackcheck_defines=-DCH32RV_STACK_CHECK=1"]


# No Monitor Source menu (removed 2026-11-26, the user): which path ch32rv's
# monitor reads is its own `source` setting, default `auto` (every path the
# sketch uses, merged; docs/guide/debug-output.ja.md). A board menu could only set
# the default, and IDE 2 keeps a port's monitor settings once opened and
# prefers them over the board's (arduino-ide#2988), so a menu change did
# nothing there; arduino-cli picks the source with --config source=... and
# clients that show the monitor's settings pick it per port.

# The Watchdog of the series whose USER option byte writer (ch32rv_option_user.c)
# has run on the chip through Reset Pin or Flash / RAM Split: USER bit 0 IWDG_SW,
# 1 (factory) started by CH32RV.wdtEnable(), 0 running from power-on
# (device-data option_byte_fields.csv, every family with the bit). H41x runs it
# from the LOADCODE path in RAM (crt0), with a fence after each store (the V5F),
# and set and restored the bit on h417qeu6-pico from both cores (2026-11-19).
# V103 has the bit too and gets the menu once the writer has run on it (its two
# bench parts would not take a flash write, 2026-11-03); M030 has none
# (docs/adr/0017-option-byte-menus.ja.md).
IWDG_SERIES = ("CH32V002", "CH32V003", "CH32V004", "CH32V005", "CH32V006", "CH32V007", "CH32M007",
               "CH32X033", "CH32X035", "CH32X305", "CH32X315",
               "CH32V303", "CH32V305", "CH32V307", "CH32V317",
               "CH32V103", "CH32V203", "CH32V208", "CH32L103", "CH32M103", "CH32V205", "CH32V407", "CH32V467",
               "CH32H415", "CH32H416", "CH32H417")


def iwdg_menu(board: str) -> list[str]:
    return [f"{board}.menu.wdtautostart.keep={KEEP_LABEL}",
            f"{board}.menu.wdtautostart.keep.build.iwdg_defines=",
            f"{board}.menu.wdtautostart.off=Off: starts at wdtEnable() (factory)",
            f"{board}.menu.wdtautostart.off.build.iwdg_defines=-DCH32RV_IWDG_USER=0x01u -DCH32RV_IWDG_MASK=0x01u",
            f"{board}.menu.wdtautostart.on=On: runs from power-on",
            f"{board}.menu.wdtautostart.on.build.iwdg_defines=-DCH32RV_IWDG_USER=0x00u -DCH32RV_IWDG_MASK=0x01u"]


# CH32H41x's CPU Core menu: which core runs the sketch. The V5F (400 MHz)
# first, as the default: the V3F, which starts at reset, only wakes it and
# waits (crt0_ch32.S, CH32RV_RUN_V5F), and the code goes to the V5F's ITCM
# (cores/arduino/v5f/sections_loadcode.ld, found first through the extra -L).
# The V3F (100 MHz) entry is the layout the core had before
# (docs/dev/h417-cores.ja.md).
#
# F_CPU is the clock of the core that runs the sketch (the V5F's is SYSCLK /
# HPRE); CH32RV_HCLK_HZ is what the peripherals, SysTick and the timers count,
# the V3F's clock (/ FPRE). Without it (the V3F entry, every other board) the
# two are the same and the core takes HCLK = F_CPU. Both numbers are the CPU
# Clock entry's (build.clock_v5f_hz / clock_hclk_hz, h41x_clock_hz).
HEAP_WRAP_FLAGS = " ".join(f"-Wl,--wrap={name}"
                           for name in ("malloc", "free", "realloc", "memalign", "aligned_alloc", "mallinfo"))

CORE_MENU = (
    ("v5f", "V5F (default)", True),
    ("v3f", "V3F", False),
)


def core_menu(board: str, fam: dict) -> list[str]:
    lines = []
    for key, label, v5f in CORE_MENU:
        lines.append(f"{board}.menu.core.{key}={label}")
        if v5f:
            lines.append(f"{board}.menu.core.{key}.build.f_cpu={{build.clock_v5f_hz}}L")
            lines.append(f"{board}.menu.core.{key}.build.core_run_defines="
                         "-DCH32RV_RUN_V5F=1 -DCH32RV_HCLK_HZ={build.clock_hclk_hz} {build.v5f_erratum_defines}")
            lines.append(f"{board}.menu.core.{key}.build.march={{build.v5f_erratum_march}}")
            lines.append(f"{board}.menu.core.{key}.build.march_xw={{build.v5f_erratum_march_xw}}")
            # The heap's entry points wrapped by the lock across the cores (ch32rv_heap_lock.c): the V3F may
            # allocate too. A jump each until the V3F runs.
            lines.append(f"{board}.menu.core.{key}.build.ld_layout_flags="
                         '"-L{build.core.path}/v5f" -Wl,--enable-non-contiguous-regions '
                         + HEAP_WRAP_FLAGS)
        else:
            lines.append(f"{board}.menu.core.{key}.build.f_cpu={{build.clock_hclk_hz}}L")
            lines.append(f"{board}.menu.core.{key}.build.core_run_defines=")
            lines.append(f"{board}.menu.core.{key}.build.ld_layout_flags=")
    return lines


# V5F Branch Erratum (H41x): the V5F's next-line prediction (corecfgr bit 15) can take the upper half of a 32-bit
# instruction that starts 2 bytes into a word for a compressed jump and go there, when another line's taken 16-bit
# jump at the same offset left its record behind. Code without compressed instructions has no
# such halves: noc builds everything - sketch, core, assembler, and the toolchain's rv32imaf/ilp32f runtimes it
# selects - with the series' -march less C and XW. With them, the prediction off avoids it at about a fifth of the
# speed. The V5F entry of CPU Core reads these properties; the V3F keeps the board's -march.
V5F_ERRATUM_MENU = (
    ("noc", "No compressed code (default)", False, ""),
    ("nlpoff", "Compressed code, next-line prediction off", True, "-DCH32RV_V5F_CORECFGR=0x123733E0"),
    ("none", "Compressed code, prediction on (unsafe)", True, ""),
)


def v5f_erratum_menu(board: str, fam: dict) -> list[str]:
    march = fam["march"]
    base, _, ext = march.partition("_")
    assert base.endswith("c"), march
    no_c = base[:-1] + ("_" + ext if ext else "")
    lines = []
    for key, label, compressed, defines in V5F_ERRATUM_MENU:
        lines.append(f"{board}.menu.v5ferratum.{key}={label}")
        lines.append(f"{board}.menu.v5ferratum.{key}.build.v5f_erratum_march={march if compressed else no_c}")
        lines.append(f"{board}.menu.v5ferratum.{key}.build.v5f_erratum_march_xw={'_xwchc' if compressed else ''}")
        lines.append(f"{board}.menu.v5ferratum.{key}.build.v5f_erratum_defines={defines}")
    return lines


def vio18_menu(board: str) -> list[str]:
    lines = []
    for key, label, flags in VIO18_MENU:
        lines.append(f"{board}.menu.vio18.{key}={label}")
        lines.append(f"{board}.menu.vio18.{key}.build.vio18_defines={flags}")
    return lines


# App Start (a product board on H41x, the series that copy their code into RAM, that asks for it with
# add_menus = ["appstart"]): where in the code flash the image is linked and how much of it is the image's. The
# first entry is the flash's start; the others leave what is in front of them to a bootloader that jumps there -
# the slots of WeAct Studio's Logic Analyzer V2 IAP (24 KB at 0x08000000, three 304 KB slots, 24 KB of settings
# at 0x080EA000). The generic boards have no such bootloader and no such menu. The linker takes them
# as _ch32rv_app_start / _ch32rv_app_size (the MEMORY of the generated .ld); everything that writes or installs
# an image goes by the linked range (_ch32rv_flash_origin), so Update installs into the slot, not over the
# bootloader. An entry the series' smallest flash cannot hold is left out (H416, 480 KB: the first slot only).
APP_START_MENU = (
    ("flash", "0x08000000 (default)", 0x00000, None),
    ("slot0", "0x08006000 (304 KB)", 0x06000, 0x4C000),
    ("slot1", "0x08052000 (304 KB)", 0x52000, 0x4C000),
    ("slot2", "0x0809E000 (304 KB)", 0x9E000, 0x4C000),
)


def app_start_menu(board: str, flash: int) -> list[str]:
    """No upload.maximum_size here: the Part Number menu sets it, and of two menus setting one key neither is sure
    to win. A slot's limit is the linker's: an image past its LENGTH does not link."""
    lines = []
    for key, label, start, size in APP_START_MENU:
        if size is not None and start + size > flash:
            continue
        pfx = f"{board}.menu.appstart.{key}"
        lines.append(f"{pfx}={label}")
        if size is None:
            lines.append(f"{pfx}.build.app_start_flags=")
        else:
            lines.append(f"{pfx}.build.app_start_flags=-Wl,--defsym=_ch32rv_app_start=0x{start:x} "
                         f"-Wl,--defsym=_ch32rv_app_size=0x{size:x}")
    return lines

# Remote Update: a loader in front of the sketch (bootloaders/update-loader, carried by the sketch's own image:
# cores/arduino/ch32rv_update_loader.S) that installs a received sketch, keeps the one before and goes back to it
# when the new one is not confirmed. One rule for every part (update_layout): three records, one erase unit each,
# at the end of the chip's flash; before them the kept sketch and the received one; the sketch behind the loader;
# the three of one size, the sketch's inside the zero-wait part. The series are the ones the loader is built for.
# series -> (the loader's image, its room in flash, the erase unit)
UPDATE_LOADER = {
    **{s: ("update-loader-256", 0x1000, 256)
       for s in ("CH32V203", "CH32V208", "CH32V303", "CH32V305", "CH32V307", "CH32V317")},
    **{s: ("update-loader-4k", 0x1000, 4096) for s in ("CH32V407", "CH32V467")},
    **{s: ("update-loader-h41x", 0x2000, 8192) for s in ("CH32H415", "CH32H417")},
    "CH32H416": ("update-loader-h416", 0x1000, 4096),
}


def update_layout(series: str, flash: int, total: int, base: int = 0) -> dict:
    """Flash offsets for a part with `flash` bytes of zero-wait code flash out of `total`, the loader at `base`.
    far: what is left of the flash past the zero-wait part (FLASH_FAR with the loader)."""
    _, loader, unit = UPDATE_LOADER[series]
    app = base + loader
    apprec = total - 3 * unit
    area = min(flash - app, (apprec - app) // 3) // unit * unit
    backup = apprec - area
    stage = backup - area
    return {"base": base, "app": app, "area": area, "stage": stage, "backup": backup, "apprec": apprec,
            "bdesc": apprec + unit, "journal": apprec + 2 * unit, "far": max(stage - flash, 0), "loader": loader}


def update_menu(board: str, series: str, areas: list[int]) -> list[str]:
    """areas: the sketch's limit for each part and split of the board, for the label. No upload.maximum_size here
    (see ramsplit_menu): the part's linker script stops a sketch past its limit (FLASH's LENGTH), and the sizes the
    sketch is compiled with come from the part or the split (build.update_flash / build.update_far)."""
    lo, hi = min(areas) // 1024, max(areas) // 1024
    size = f"{hi} KB" if lo == hi else f"{lo}-{hi} KB by part"
    off = f"{board}.menu.update.off"
    on = f"{board}.menu.update.on"
    return [f"{off}=Off: the sketch has the whole flash, an update replaces it (default)",
            f"{off}.build.update_defines=",
            f"{off}.build.update_ld_flags=",
            f"{on}=On: loader + sketch up to {size}, the previous sketch kept",
            f"{on}.build.update_defines=-DCH32RV_UPDATE_LOADER -DCH32RV_UPDATE_LOADER_IMAGE={UPDATE_LOADER[series][0]}.bin",
            f"{on}.build.update_ld_flags=-Wl,--defsym=_ch32rv_update_loader=1 -Wl,-u,ch32rv_update_loader_image",
            f"{on}.build.flash_now={{build.update_flash}}",
            f"{on}.build.flash_far_now={{build.update_far}}"]

# Optimisation (platform.txt build.optimize_flags): the level and LTO. -Oz
# with LTO by default: on CH32V003 3-22% smaller than GCC's -Os was
# (docs/dev/toolchain.ja.md). -Os keeps more speed: an interrupt path on
# CH32L103 at 8 MHz took 40 us against -Oz's 55 (2026-11-12), for 8% more
# flash. -O2 and -O3 put speed first and take more flash than either.
# LTO measured on CH32X035 2026-10-21: 9-24% less flash at the same
# speed; -msave-restore a further 4-5% for 7-9% slower ECC. The menu id is
# STM32duino's for the same choice.
# The labels say where each stands against the default in size and speed,
# as measured on 2026-11-24 with ch32rv-toolchain 23.1.6 (V003, X035, V203;
# docs/guide/small-sketch.ja.md): -msave-restore 1-2.5 % smaller from about 5 KB of
# code (ButtonKeyboard -2.3 / -2.5 %), slightly larger below 3 KB; -Os 12-17 %
# larger; no LTO 1.4-2.5 times the size.
# With LTO, the virtual functions nothing calls are dropped as well
# (-fvirtual-function-elimination; it needs -fwhole-program-vtables and the
# classes' hidden LTO visibility, -fvisibility=hidden): a Serial sketch no
# longer links end() / peek() / flush() through the vtable. Measured on
# 2026-11-24: V003 Serial.print 1900 -> 1780 B, I2CScanner (V003) 6096 ->
# 5216 B, ButtonKeyboard (X035) -136 B, EthernetStatus (V307) -204 B.
LTO = "-flto -fwhole-program-vtables -fvirtual-function-elimination -fvisibility=hidden"
OPT_MENU = (
    ("oz", "-Oz LTO: small (default)", f"-Oz {LTO}"),
    ("oz_saverestore", "-Oz LTO save-restore: smallest, slower", f"-Oz {LTO} -msave-restore"),
    ("os", "-Os LTO: faster", f"-Os {LTO}"),
    ("o2", "-O2 LTO: fast", f"-O2 {LTO}"),
    ("o3", "-O3 LTO: fastest", f"-O3 {LTO}"),
    ("oz_nolto", "-Oz no LTO", "-Oz"),
)


# CPU Clock (ESP32's "CPU Frequency": the frequency, then what it allows).
# series -> [(key, SYSCLK MHz, HCLK = F_CPU MHz, label)], the first entry the
# default. Off HSI only, from clock_configs.csv's rows (M030's 72 MHz is its
# fixed 144 MHz PLL over HPRE /2); gen_board refuses an
# entry the tables cannot make, whose AHB ratio the family cannot express
# (an HCLK below HSI is HSI over HPRE, as on V00x and X035), or
# that leaves the ADC above its f_ADC at the largest divider. What a label
# promises is each driver's own clock rule:
#   USB FS on V103 / V20x / V30x / L103: SYSCLK 48, 96 or 144 MHz (USBPRE /1,
#     /2, /3; L103 and V103 /1.5 too, so 72) - ch32rv_usbfs_otg.h and the
#     V103 / USBD drivers. V205 and M030 make USB from a PLL of their own, so
#     it works at every entry.
#   Ethernet on V208 / V203RB: HCLK 60 or 120 MHz (NetworkEthernet10m.cpp);
#     no entry gives both, as no SYSCLK is both a multiple USBPRE takes and
#     one ETHPRE takes.
# The default is the fastest entry that has run on the part and, where the
# series has USB, keeps it (2026-11-12). Entries run from the fastest down.
# V20x / V30x run APB2 at HCLK / 2 at 120 and 144 MHz, where the ADC (PCLK2 /
# 8 at most) would pass its 14 MHz (clock_menu, internal/ch32rv_bus_clock.h). Where USB at a lower clock is not
# known to work the label says so.
_V20X_CLOCKS = [("144", 144, 144, "144MHz (USB)"), ("96", 96, 96, "96MHz (USB)"),
                ("72", 72, 72, "72MHz (no USB)"), ("48", 48, 48, "48MHz (USB)"),
                ("8", 8, 8, "8MHz (HSI, lowest power, no USB)")]
# V305 / V307 / V317 have two USB ports: FS takes 48 MHz from the system PLL
# (USBPRE /1, /2, /3: 48, 96, 144 MHz), HS has a PLL of its own (from HSE)
# and works at every entry. V303 has no USBHS: its entries are V20x's.
_V30X_CLOCKS = [("144", 144, 144, "144MHz (USB FS and HS)"), ("96", 96, 96, "96MHz (USB FS and HS)"),
                ("72", 72, 72, "72MHz (no USB FS)"), ("48", 48, 48, "48MHz (USB FS and HS)"),
                ("8", 8, 8, "8MHz (HSI, lowest power, no USB FS)")]
# V00x / M007: 48 MHz (HSI x 2), the EVTs' default; 24 MHz is HSI alone. 24 MHz stayed the default from the
# fixed clock before this menu (2026-10-22) until 2026-12-01, when the rule above caught up with it.
_V00X_CLOCKS = [("48", 48, 48, "48MHz"), ("24", 24, 24, "24MHz"),
                ("8", 24, 8, "8MHz (lowest power)")]
# L103 / M103: 96 MHz. A WCH-LinkE attaches to the part at 96 / 72 / 48 MHz, and
# so does the OEP probe (P4X, 0.0.67, 2026-12-01: flash 20 times over images at
# 72 / 96 MHz); the RP2350 probe could not on 2026-10-22, not checked since.
_L103_CLOCKS = [("96", 96, 96, "96MHz (USB, not checked)"), ("72", 72, 72, "72MHz (USB, not checked)"),
                ("48", 48, 48, "48MHz (USB, not checked)"), ("8", 8, 8, "8MHz (HSI, lowest power, no USB)")]
_X035_CLOCKS = [("48", 48, 48, "48MHz (USB)"), ("24", 48, 24, "24MHz (USB not checked)"),
                ("12", 48, 12, "12MHz (USB not checked)"), ("8", 48, 8, "8MHz (lowest power, no ADC, USB not checked)")]
CLOCK_MENU = {
    "CH32V003": _V00X_CLOCKS,
    **{s: _V00X_CLOCKS for s in ("CH32V002", "CH32V004", "CH32V005", "CH32V006", "CH32V007", "CH32M007")},
    "CH32V103": [("72", 72, 72, "72MHz (USB)"), ("48", 48, 48, "48MHz (USB)"),
                 ("8", 8, 8, "8MHz (HSI, lowest power, no USB)")],
    "CH32V203": _V20X_CLOCKS[:1] + [("120", 120, 120, "120MHz (Ethernet on V203RB, no USB)")]
                + _V20X_CLOCKS[1:3] + [("60", 120, 60, "60MHz (Ethernet on V203RB, no USB)")] + _V20X_CLOCKS[3:],
    "CH32V208": [("144", 144, 144, "144MHz (USB, no Ethernet)"), ("120", 120, 120, "120MHz (Ethernet, no USB)"),
                 ("96", 96, 96, "96MHz (USB, no Ethernet)"), ("72", 72, 72, "72MHz (no USB, no Ethernet)"),
                 ("60", 120, 60, "60MHz (Ethernet, no USB)"), ("48", 48, 48, "48MHz (USB, no Ethernet)"),
                 ("8", 8, 8, "8MHz (HSI, lowest power, no USB)")],
    "CH32V303": _V20X_CLOCKS,
    **{s: _V30X_CLOCKS for s in ("CH32V305", "CH32V307", "CH32V317")},
    "CH32X033": _X035_CLOCKS, "CH32X035": _X035_CLOCKS,
    "CH32L103": _L103_CLOCKS, "CH32M103": _L103_CLOCKS,
    # V205: 160 MHz, EVT's default (there from HSE). Every entry ran on a
    # CH32V205RCT6 behind a WCH-LinkE (2026-10-28: millis() against the wall
    # clock, one read per reset - a LinkE 2.22 attach to a running V205
    # overwrites s0, ch32rv's finding).
    "CH32V205": [("160", 160, 160, "160MHz (USB)"), ("120", 120, 120, "120MHz (USB)"),
                 ("80", 80, 80, "80MHz (USB)"), ("40", 40, 40, "40MHz (USB)"),
                 ("8", 8, 8, "8MHz (HSI, lowest power, USB)")],
    # V407 / V467: the core runs on HCLK = SYSCLK / 2, up to 200 MHz (EVT's
    # 480 MHz setting gives HCLK 240 MHz, past the datasheet; not offered).
    # EVT's 350 MHz (HCLK 175) is left out too: 175 ticks per microsecond has
    # no power of two to take out, and micros()'s division-free reciprocal
    # (wiring_time.c) cannot stay exact in 32 bits for it.
    # 200 MHz is EVT's default. Every entry ran on a V407WEU6 behind an OEP P4
    # probe (2026-10-27: millis() against the wall clock, loop rate in step
    # with the clock, debug attach; Ethernet at 200 MHz).
    **{s: [("200", 400, 200, "200MHz"), ("120", 240, 120, "120MHz"), ("60", 120, 60, "60MHz"),
           ("20", 20, 20, "20MHz (HSI, lowest power)")] for s in ("CH32V407", "CH32V467")},
    # X315: HSI into the USBHS PLL (480 MHz) over 2, HCLK = the core's clock
    # (EVT SetSYSCLK_240M_CoreCLK_240M_HCLK_240M_HSI). The settings whose HCLK
    # is half the core's are not offered (this core takes F_CPU as every bus
    # clock), nor 312.5 MHz (micros()'s reciprocal, as V407's 175). Both run
    # on a CH32X315MCU6 (2026-10-28: millis() against the wall clock, the loop
    # rate 12x 20 MHz's); 240 MHz the default since (2026-11-12), as V407's 200.
    # X305 is the same die (one datasheet, CH32X315DS0) and takes the same
    # entries; not run on one yet (none on the bench).
    **{s: [("240", 240, 240, "240MHz"), ("20", 20, 20, "20MHz (HSI, lowest power)")]
       for s in ("CH32X305", "CH32X315")},
    # CH32H41x: the second number is HCLK, the V3F's clock (what the
    # peripherals, SysTick and the timers count); the first the V5F's,
    # SYSCLK / HPRE. Which one F_CPU is, the CPU Core menu says. From EVT's
    # SetSYSCLK_400M_CoreCLK_V5F_400M_V3F_100M (FPRE /4) and HPRE, and the
    # oscillator itself (FPRE /1). Not offered: EVT's 480 MHz V5F (past
    # 400 MHz at the default core voltage), its 480 MHz SYSCLK settings (the
    # USBHS PLL as SYSCLK, which USB HS and UHSIF then cannot start from the
    # crystal: from HSI it is about 1 % off), 295 MHz (V3F 73.75 MHz,
    # micros()'s reciprocal, as V407's 175) and 600 MHz (HSE only, no HSI
    # setting to fall back to). 400 / 100 has run on the nanoH417 with both
    # cores and both oscillators (2026-11-14). Only the EVT's settings are
    # offered (the user, 2026-11-17): a V5F 200 / V3F 50 MHz entry made by
    # HPRE / 2 and a 25 / 25 MHz one without the PLL were taken out - the
    # former's window watchdog left no reset flag after an early feed.
    **{s: [("400", 400, 100, "V5F 400MHz, V3F 100MHz")]
       for s in ("CH32H415", "CH32H416", "CH32H417")},
    "CH32M030": [("72", 144, 72, "72MHz (USB)"), ("48", 144, 48, "48MHz (USB)"), ("24", 144, 24, "24MHz (USB)"),
                 ("8", 8, 8, "8MHz (HSI, lowest power, USB)")],
}


# APB1 divided where HCLK would take I2C's peripheral clock past the 4-60 MHz
# its FREQ field allows (every family's reference manual; V00x / M030 8-48):
# on the STM32F1-shaped families, whose RCC_CFGR0 has PPRE1 at [10:8]
# (internal/ch32rv_clock.h): those and V205 / V4x7, whose manuals give the
# same field. X3x5 and H41x have no APB prescaler for their peripherals, and
# M030 caps FREQ at 48 in Wire (Wire.cpp).
I2C_MAX_HZ = 60_000_000

# family -> the RCC clock-enable addresses of its second peripheral bus
# (APB2PCENR, PB2PCENR, HB2PCENR in registers.csv), filled by main(): a timer
# enabled there counts that bus's clock (CH32RV_TIMER_BUS2_MASK).
RCC_BASE = 0x40021000
BUS2_ENABLE = {}


def load_bus2_enables(tables: pathlib.Path) -> dict:
    out: dict = {}
    for r in read_table(tables, "registers.csv", ("family", "type", "register", "offset")):
        if r["type"] == "RCC" and re.fullmatch(r"A?H?P?B2PCENR", r["register"]):
            out.setdefault(r["family"], set()).add(RCC_BASE + int(r["offset"], 16))
    return out


PPRE1_FAMILIES = {"CH32V20x", "CH32V307", "CH32L103", "CH32V103", "CH32V205", "CH32V407"}


def clock_label(label: str, default: bool) -> str:
    """A CPU Clock label in the menus' one style: "144 MHz", USB that has not
    been run at that clock as "USB untested", V30x's 72 MHz (USB HS from its
    own PLL, no USB FS; V305 / V307 / V317) as "USB HS only, no USB FS", the oscillator left out of "lowest
    power" (the Clock Source menu says which), and the default marked."""
    label = re.sub(r"(\d)MHz", r"\1 MHz", label)
    label = label.replace("USB, not checked", "USB untested").replace("USB not checked", "USB untested")
    label = label.replace("no USB FS", "USB HS only, no USB FS").replace("HSI, lowest power", "lowest power")
    return label + " (default)" if default else label


def clock_menu(board: str, series: str, menu: list, fam: dict, fact: dict, clock_for) -> list[str]:
    """The CPU Clock entries: F_CPU and the clock setting for each, checked."""
    lines = []
    max_div = 16 if fact["adc_clk_ctlr3"] else 8
    for key, sysclk_mhz, hclk_mhz, label in menu:
        clk = clock_for(None, sysclk_mhz * 1000000, hclk_mhz * 1000000)
        latency = clk["latency"] if clk["latency"] is not None else fam["flash_latency"]
        # A row with a divider of its own (M030) fixes the HCLK; a row at /1
        # (V20x's 120 MHz) leaves it to this menu's HPRE - V208's 60 MHz for
        # Ethernet is that row over /2. CH32H41x's row divides with FPRE
        # (the V3F and HCLK), which stays; HPRE (the V5F) is the menu's.
        fpre = (clk.get("h41x") or {}).get("fpre_div", 1)
        if clk["hclk"] * fpre != clk["sysclk"] and clk["hclk"] != hclk_mhz * 1000000:
            raise SystemExit(f"ERROR: {series}: CPU Clock {key}: the SYSCLK={sysclk_mhz} MHz row gives "
                             f"HCLK {clk['hclk']} Hz, not {hclk_mhz} MHz")
        sys_mhz = clk["sysclk"] // 1000000
        ratio, rem = divmod(sys_mhz, hclk_mhz * fpre)
        steps = (tuple(range(1, 9)) + (16, 32, 64, 128, 256) if fact["hpre_linear"]
                 else (1, 2, 4, 8, 16, 64, 128, 256, 512))
        if rem or ratio not in steps:
            raise SystemExit(f"ERROR: {series}: CPU Clock {key}: HCLK {hclk_mhz} MHz is not SYSCLK "
                             f"{sys_mhz} MHz over a prescaler step")
        # APB2 at /2 where HCLK would take the ADC past its ceiling even at
        # the largest divider (V20x / V30x at 120 and 144 MHz): only on the
        # families with RCC_CFGR0's PPRE2 field (internal/ch32rv_clock.h).
        ppre2 = 1
        if hclk_mhz * 1000000 / max_div > fact["adc_max_hz"] and not fact["hpre_linear"]:
            ppre2 = 2
        if hclk_mhz * 1000000 / ppre2 / max_div > fact["adc_max_hz"]:
            raise SystemExit(f"ERROR: {series}: CPU Clock {key}: the ADC would run above "
                             f"{fact['adc_max_hz']} Hz at /{max_div}")
        # Below the ADC's floor even at the smallest divider: the label says "no ADC" and the core makes
        # any use of the ADC a build error (wiring_analog.c).
        min_div = 4 if fact["adc_clk_ctlr3"] else 2
        if (hclk_mhz * 1000000 / ppre2 / min_div < fact["adc_min_hz"]) != ("no ADC" in label):
            raise SystemExit(f"ERROR: {series}: CPU Clock {key}: the label must say \"no ADC\" exactly when "
                             f"HCLK / {min_div} is below the ADC's {fact['adc_min_hz']} Hz")
        if latency & ~fact["latency_mask"]:
            raise SystemExit(f"ERROR: {series}: CPU Clock {key}: flash latency {latency} does not fit")
        lines.append(f"{board}.menu.clock.{key}={clock_label(label, key == menu[0][0])}")
        if fam.get("h41x_clock"):
            # Which core's clock F_CPU is, the CPU Core menu says (core_menu).
            if hclk_mhz * 1000000 > H41X_HCLK_MAX_HZ or hclk_mhz * fpre * 1000000 > H41X_V5F_MAX_HZ:
                raise SystemExit(f"ERROR: {series}: CPU Clock {key}: V5F {hclk_mhz * fpre} MHz / HCLK "
                                 f"{hclk_mhz} MHz is past the datasheet's")
            lines += h41x_clock_hz(f"{board}.menu.clock.{key}", hclk_mhz * fpre * 1000000, hclk_mhz * 1000000)
        else:
            lines.append(f"{board}.menu.clock.{key}.build.f_cpu={hclk_mhz * 1000000}L")
        ppre1 = 1
        if SERIES_CONFIG[series]["family"] in PPRE1_FAMILIES:
            while hclk_mhz * 1000000 / ppre1 > I2C_MAX_HZ:
                ppre1 *= 2
        if ppre1 > 4:
            raise SystemExit(f"ERROR: {series}: CPU Clock {key}: APB1 would need /{ppre1} for I2C")
        ppre2_define = (f" -DCH32RV_CLOCK_PPRE2_DIV={ppre2}" if ppre2 != 1 else "") + \
                       (f" -DCH32RV_CLOCK_PPRE1_DIV={ppre1}" if ppre1 != 1 else "")
        lines.append(f"{board}.menu.clock.{key}.build.clock_defines={clock_defines(clk, latency)}{ppre2_define}")
        if series == "CH32V208":
            lines.append(f"{board}.menu.clock.{key}.build.clock_hse_defines={v208_hse_defines(clk)}")
        elif hse_series(series):
            lines.append(f"{board}.menu.clock.{key}.build.clock_hse_defines="
                         f"{hse_defines_for(series, key, clk, latency, fam, clock_for)}")
    return lines


def hse_defines_for(series: str, key: str, clk: dict, latency: int, fam: dict, clock_for) -> str:
    """One CPU Clock entry's crystal setting. An entry off the oscillator
    itself whose frequency the crystal is not (V407's 20 MHz HSI against a
    25 MHz crystal) has none and stays on HSI, as V208's 8 MHz does."""
    if not clk["config"] and clk["sysclk"] != fam["hse_hz"]:
        return ""
    hse = clock_for(None, clk["sysclk"], clk["hclk"], "HSE")
    return clock_hse_defines(series, key, clk, hse, latency, fam)


# CH32H41x's datasheet ceilings at the default core voltage (LDO_VDDK 011,
# DS 5.2: F_CORE1 400 MHz, F_HCLK 160 MHz). EVT's 480 MHz V5F setting raises
# VDDK first ("only suitable for commercial applications ... not exceeding
# 70 C"), which this core does not do.
H41X_V5F_MAX_HZ = 400_000_000
H41X_HCLK_MAX_HZ = 160_000_000


def h41x_clock_hz(prefix: str, v5f_hz: int, hclk_hz: int) -> list[str]:
    """CH32H41x's two clocks as properties the CPU Core menu picks F_CPU
    from: the V5F's (SYSCLK / HPRE) and HCLK, the V3F's (/ FPRE)."""
    return [f"{prefix}.build.clock_v5f_hz={v5f_hz}",
            f"{prefix}.build.clock_hclk_hz={hclk_hz}"]


def hse_series(series: str) -> bool:
    """Whether the series gets the Clock Source menu (FAMILY's hse_hz, or V208's own)."""
    return "hse_hz" in FAMILY[SERIES_CONFIG[series]["family"]]


# CH32V208 (V20x_D8W) carries a 32 MHz crystal, and its PLL entry divides HSE
# by 4 with PLLXTPRE 0 (by 8 with 1; RM V2.5 p.39, not V20x's 1 / 2), so
# HSE / 4 = 8 MHz feeds the PLL exactly as the undivided HSI does: the same
# PLLMUL gives the same SYSCLK, and only PLLSRC changes (EVT system_ch32v20x.c,
# "CH32V20x_D8W-PLL configuration: PLLCLK = HSE/4 * n"). USBPRE is left alone:
# its 11b (HSE / 2 into the PLL, 240 MHz) is the RM's setting for USB and
# Ethernet at once, which no CPU Clock entry offers yet. 10BASE-T asks for
# +-100 ppm, which only the crystal gives; HSI linked too against the bench's
# 10/100 partner (2026-11-03, OEP 30eda0e31451 v208), but out of the spec.
V208_HSE_HZ = 32000000


def v208_hse_defines(hsi: dict) -> str:
    """V208's crystal setting for one CPU Clock entry: its HSI PLL word with
    PLLSRC = HSE and PLLXTPRE = 0 (HSE / 4). An entry without the PLL (8 MHz)
    has no crystal setting and stays on HSI."""
    if not hsi["pll_mask"]:
        return ""
    mask = hsi["pll_mask"] | (1 << 16) | (1 << 17)
    value = (hsi["pll_value"] & ~((1 << 16) | (1 << 17))) | (1 << 16)
    return (f"-DCH32RV_CLOCK_HSE_HZ={V208_HSE_HZ} -DCH32RV_CLOCK_HSE_USE_PLL=1 "
            f"-DCH32RV_CLOCK_HSE_PLL_MASK={mask:#x}u -DCH32RV_CLOCK_HSE_PLL_VALUE={value:#x}u")


def clock_hse_defines(series: str, key: str, hsi: dict, hse: dict, latency: int, fam: dict) -> str:
    """The -D values SystemInit takes the crystal's setting from. Only the
    oscillator and the PLL word change: the same SYSCLK, HCLK and wait states,
    so that a crystal that does not start leaves the part on the HSI setting
    of the same CPU Clock entry (wiring_time.c) at the same F_CPU."""
    hse_latency = hse["latency"] if hse["latency"] is not None else fam["flash_latency"]
    if (hse["sysclk"], hse["hclk"]) != (hsi["sysclk"], hsi["hclk"]) or hse_latency != latency:
        raise SystemExit(f"ERROR: {series}: CPU Clock {key}: the HSE row gives SYSCLK {hse['sysclk']}, "
                         f"HCLK {hse['hclk']}, latency {hse_latency}; the HSI row {hsi['sysclk']}, "
                         f"{hsi['hclk']}, {latency}")
    # Everything SystemInit writes from the HSI setting but the PLL word
    # (FPRE, the SYSPLL switch, the flash clock divider) has to be the
    # crystal's too: one set of those defines serves both.
    for part in ("h41x", "v4x7"):
        if hse.get("config") and not hse.get("sequence") and \
                (hse.get(part) or {}) != (hsi.get(part) or {}):
            raise SystemExit(f"ERROR: {series}: CPU Clock {key}: the HSE row's {part} setting "
                             f"{hse.get(part)} is not the HSI row's {hsi.get(part)}")
    return (f"-DCH32RV_CLOCK_HSE_HZ={fam['hse_hz']} "
            f"-DCH32RV_CLOCK_HSE_USE_PLL={1 if hse['config'] else 0} "
            f"-DCH32RV_CLOCK_HSE_PLL_MASK={hse['pll_mask']:#x}u "
            f"-DCH32RV_CLOCK_HSE_PLL_VALUE={hse['pll_value']:#x}u"
            + (f" -DCH32RV_CLOCK_HSE_SEQ={hse['sequence']}" if hse.get("sequence") else ""))


def clocksrc_menu(board: str, series: str) -> list[str]:
    """Clock Source: the internal oscillator, or the crystal EVT assumes. The
    choice only switches the CPU Clock entry's HSE defines on."""
    if series == "CH32V208" or FAMILY[SERIES_CONFIG[series]["family"]].get("hse_first"):
        # The crystal first: Ethernet's +-100 ppm (and the radio) want it, and
        # every V208 board carries one. CH32H41x: see FAMILY's hse_first.
        mhz = V208_HSE_HZ // 1000000 if series == "CH32V208" else \
            FAMILY[SERIES_CONFIG[series]["family"]]["hse_hz"] // 1000000
        return [f"{board}.menu.clocksrc.crystal=HSE {mhz} MHz crystal (default)",
                f"{board}.menu.clocksrc.crystal.build.clock_src_defines={{build.clock_hse_defines}}",
                f"{board}.menu.clocksrc.internal=HSI internal",
                f"{board}.menu.clocksrc.internal.build.clock_src_defines="]
    mhz = FAMILY[SERIES_CONFIG[series]["family"]]["hse_hz"] // 1000000
    return [f"{board}.menu.clocksrc.internal=HSI internal (default)",
            f"{board}.menu.clocksrc.internal.build.clock_src_defines=",
            f"{board}.menu.clocksrc.crystal=HSE {mhz} MHz crystal",
            f"{board}.menu.clocksrc.crystal.build.clock_src_defines={{build.clock_hse_defines}}"]


# Families whose RTC can count LSE, the 32.768 kHz crystal (clock_sources.csv's
# RTC / LSE rows: RCC BDCTLR's RTCSEL with LSEON / LSERDY). Filled in main().
RTC_LSE_FAMILIES: set = set()


def load_rtc_lse_families(tables: pathlib.Path) -> set:
    return {r["family"] for r in read_table(tables, "clock_sources.csv", ("family", "consumer", "option"))
            if r["consumer"] == "RTC" and r["option"] == "LSE"}


def rtcclock_menu(board: str, series: str) -> list[str]:
    """RTC Clock: LSI measured against the system clock (the default, every
    board), or the 32.768 kHz crystal most EVT boards carry on OSC32_IN /
    OUT (PC14 / PC15)."""
    if SERIES_CONFIG[series]["family"] not in RTC_LSE_FAMILIES:
        return []
    return [f"{board}.menu.rtcclock.internal=LSI internal (default)",
            f"{board}.menu.rtcclock.internal.build.rtc_defines=",
            f"{board}.menu.rtcclock.crystal=LSE 32.768 kHz crystal",
            f"{board}.menu.rtcclock.crystal.build.rtc_defines=-DCH32RV_RTC_LSE=1",
            ""]


# Series -> True where every QingKe core it has carries WCH's XW compressed
# instructions (ch32-device-data cores.csv `xw`, series.csv `core`; a dual-core
# series names both, "QingKe V5F + QingKe V3F"). Filled in main().
SERIES_XW: dict = {}


def load_series_xw(tables: pathlib.Path) -> dict:
    xw = {r["core"]: r["xw"] for r in read_table(tables, "cores.csv", ("core", "xw"))}
    out = {}
    for r in read_table(tables, "series.csv", ("series", "core")):
        cores = [c.strip() for c in r["core"].split("+") if c.strip()]
        unknown = [c for c in cores if xw.get(c) not in ("yes", "no")]
        if unknown:
            raise SystemExit(f"ERROR: {r['series']}: cores.csv has no xw for {unknown}")
        out[r["series"]] = bool(cores) and all(xw[c] == "yes" for c in cores)
    return out


# The board menu's order: V, then X, L, M and H, each by number
# (CH32V002 ... CH32V467, CH32X033 ... CH32X315, CH32L103, CH32M007 ...).
SERIES_LETTERS = "VXLMH"


def series_menu_order(series: str) -> tuple:
    letter, number = series[4], int(series[5:8])
    return (SERIES_LETTERS.index(letter), number)


def intsyscr_hpe(defines: str) -> bool:
    """Whether the startup code turns HPE on: bit 0 of CH32RV_INTSYSCR_INIT."""
    m = re.search(r"-DCH32RV_INTSYSCR_INIT=(0x[0-9a-fA-F]+|\d+)", defines)
    return bool(m) and int(m.group(1), 0) & 1 == 1


def opt_menu(board: str) -> list[str]:
    lines = []
    for key, label, flags in OPT_MENU:
        lines.append(f"{board}.menu.opt.{key}={label}")
        lines.append(f"{board}.menu.opt.{key}.build.optimize_flags={flags}")
    return lines


def rtlib_menu(board: str, min_flash: int) -> list[str]:
    """The C runtime menu for one board. A float entry says what it costs, and
    on a board with a 16 KB part it says that part cannot take it."""
    lines = []
    for key, label, fp_flags, kb_cost in RTLIB_MENU:
        if kb_cost:
            label += f" (+{kb_cost} KB" + (", tight on 16 KB" if min_flash <= 16 * 1024 and kb_cost >= 9 else "") + ")"
        lines.append(f"{board}.menu.float.{key}={label}")
        lines.append(f"{board}.menu.float.{key}.build.fp_flags={fp_flags}")
    return lines


def parsefloat_menu(board: str) -> list[str]:
    lines = []
    for key, label, defines in PARSEFLOAT_MENU:
        lines.append(f"{board}.menu.parsefloat.{key}={label}")
        lines.append(f"{board}.menu.parsefloat.{key}.build.parse_defines={defines}")
    return lines


# The baud rate the serial monitor opens with. Every sketch and example in this
# tree calls Serial.begin(115200), so the monitor that comes up beside them
# says the same thing.
MONITOR_BAUD = 115200

DEVICE_DATA_URL = "https://github.com/ch32-riscv-ug/ch32-device-data.git"
LOCK_REL = "vendor/ch32-device-data.lock.toml"

# Every table the generator reads. read_table() is the only door in, so
# gen_lock() can prove that each of them is inside the surface the lock's
# manifest hash covers: a table read from anywhere else would be an input the
# pin says nothing about.
_READ_TABLES: set = set()

# ch32-device-data's public surface. Everything under index/ is the contract
# (its index/README.md, "Contract for consumers"); catalog/ and evidence/ are
# the repository's working layers and may change shape at any time, so nothing
# is read from them. --tables points at the checkout root.
INDEX_DIR = "index"
MANIFEST_REL = f"{INDEX_DIR}/manifest.csv"


def table_relpath(name: str) -> str:
    """Path of one table, relative to the ch32-device-data checkout root.

    The single place that knows where tables live: every one of them is
    index/<name>.csv, and a name that is not there is a data request to
    upstream, not a reason to read around the surface.
    """
    return f"{INDEX_DIR}/{name}"


def pfic_reset_sctlr(family: str, registers: set) -> bool:
    """Whether the family requests a software reset through PFIC_SCTLR (it has no PFIC_CFGR)."""
    if "CFGR" in registers:
        return False
    if "SCTLR" in registers:
        return True
    raise SystemExit(f"ERROR: {family}: registers.csv has neither PFIC CFGR nor SCTLR")


def read_table(tables: pathlib.Path, name: str, require: tuple = ()) -> list:
    """One ch32-device-data CSV, as a list of dicts.

    `require` names columns this caller reads. Upstream adds columns over time
    (operating_conditions.csv grew `typ` for the oscillators), so a pin that
    predates one produces a KeyError deep in a loader; checking here says which
    table is too old instead.
    """
    _READ_TABLES.add(name)
    try:
        with open(tables / table_relpath(name), newline="",
                  encoding="utf-8") as f:
            rows = list(csv.DictReader(f))
    except FileNotFoundError:
        raise SystemExit(f"ERROR: {name} is not in these tables. The pinned "
                         f"ch32-device-data commit predates it "
                         f"({LOCK_REL}).") from None
    missing = [c for c in require if rows and c not in rows[0]]
    if missing:
        raise SystemExit(f"ERROR: {name} has no {', '.join(missing)} column. "
                         f"The pinned ch32-device-data commit predates it "
                         f"({LOCK_REL}).")
    return rows


def source_commit(tables_dir: pathlib.Path) -> str:
    try:
        out = subprocess.run(["git", "-C", str(tables_dir), "rev-parse", "HEAD"],
                             capture_output=True, text=True, check=True)
        return out.stdout.strip()
    except Exception:
        return "unknown"


def source_is_dirty(tables_dir: pathlib.Path) -> bool:
    """Whether the tables differ from the commit that will be recorded."""
    try:
        out = subprocess.run(["git", "-C", str(tables_dir), "status",
                              "--porcelain", "--", "."],
                             capture_output=True, text=True, check=True)
        return bool(out.stdout.strip())
    except Exception:
        return False


def read_manifest(tables: pathlib.Path) -> dict:
    """index/manifest.csv as {path: sha256}. Paths are relative to index/."""
    with open(tables / MANIFEST_REL, newline="", encoding="utf-8") as f:
        return {r["path"]: r["sha256"] for r in csv.DictReader(f)}


def gen_lock(tables: pathlib.Path, commit: str) -> str:
    """The ch32-device-data pin, the way upstream asks consumers to pin it:
    the commit and the sha256 of index/manifest.csv.

    The commit used to sit in the header of all 55 generated files, which made
    every upstream bump a 55-file diff even when not one generated byte moved.
    It lives here once instead. The manifest lists every file of the public
    surface with its sha256, so its own hash identifies the whole surface at
    once (the lock used to hash each table read, back when the tables were
    scattered over catalog/ and evidence/ and nothing else covered them).

    Call this after generation: _READ_TABLES is only complete by then, and
    every table read must be inside the manifest, or the pin would be silent
    about an input.
    """
    manifest = read_manifest(tables)
    outside = sorted(name for name in _READ_TABLES if name not in manifest)
    if outside:
        raise SystemExit(f"ERROR: {', '.join(outside)} not in {MANIFEST_REL}: "
                         f"read only the public surface (index/)")
    digest = hashlib.sha256((tables / MANIFEST_REL).read_bytes()).hexdigest()
    lines = [
        "# ch32-device-data pin. DO NOT EDIT - machine generated by",
        "# tools/generate/generate.py; run the generator to move the pin.",
        "#",
        "# Unlike the other vendor locks, nothing is copied into this tree: the",
        "# tables stay upstream and only their identity is recorded here.",
        "# tools/index/fetch_tools.py checks out `commit` for the test harnesses",
        "# and verifies `manifest_sha256` against it.",
        "#",
        "# The generator reads only the public surface, index/, and pins it the",
        "# way upstream asks (index/README.md, Contract for consumers):",
        "#   commit          - the ch32-device-data revision",
        "#   manifest_sha256 - sha256 of index/manifest.csv, which lists every",
        "#                     file under index/ with its sha256, so this one",
        "#                     hash identifies the whole surface",
        "",
        "[[source]]",
        'id = "ch32-device-data"',
        f'url = "{DEVICE_DATA_URL}"',
        f'commit = "{commit}"',
        f'manifest_sha256 = "{digest}"',
    ]
    return "\n".join(lines) + "\n"


# What the generated files say about where they came from. Deliberately no
# commit id: it would put the same fact in 55 files and turn every upstream
# bump into a 55-file diff. The id lives in LOCK_REL alone. These headers ship
# to users inside the release archive, which does not carry vendor/, so they
# name the upstream repository rather than only pointing at a file.
SOURCE_LINE = ("source: ch32-riscv-ug/ch32-device-data tables, "
               f"pinned in {LOCK_REL}")


def gen_header() -> str:
    return ("# DO NOT EDIT - machine generated by tools/generate/generate.py\n"
            f"# {SOURCE_LINE}\n"
            "# Regenerate: generate.py --tables <ch32-device-data checkout root> "
            "--platform <platform dir>\n")


def ld_header() -> str:
    return ("/* DO NOT EDIT - machine generated by tools/generate/generate.py\n"
            f" * {SOURCE_LINE} */\n")


def kb(n: int) -> str:
    return str(n // 1024)


def load_interrupts():
    """(entries, forms): variant -> handler list, variant -> "word"|"jump"."""
    table: dict = {}
    forms: dict = {}
    with open(INTERRUPTS_CSV, newline="", encoding="utf-8") as f:
        rows = [r for r in csv.DictReader(
            line for line in f if not line.startswith("#"))]
    for r in rows:
        table.setdefault(r["variant"], []).append(r["handler"] or None)
        forms[r["variant"]] = r["form"]
    return table, forms


def gen_vectors(variant: str, entries: list, form: str, exti: set = frozenset()) -> str:
    """Emit the crt0 vector include for one startup variant. The EXTI vectors attachInterrupt() serves (exti) are
    CH32RV_EXTI / CH32RV_EXTI_JMP: crt0 gives them a weak jump to <handler>_dispatch, which wiring_interrupts.c
    defines strongly, so a library's own strong handler (SerialSoftUSB's EXTI7_0_IRQHandler) still takes the
    vector and the dispatch never depends on which weak definition the link keeps."""
    out = [
        "/* DO NOT EDIT - machine generated by tools/generate/generate.py",
        f" * source: tools/generate/interrupts/interrupts.csv (variant {variant})",
        " * Interrupt vector map. Slot 0 (reset) is emitted by crt0_ch32.S;",
        " * this file starts at slot 1. The map is the EVT startup's, imported",
        " * by tools/generate/import_vectors.py (--check compares it again). */",
    ]
    # A jump-instruction table (CH32V103) needs CH32RV_JMP; crt0 emits `j name`
    # for it and selects mtvec mode 1.
    macro = "CH32RV_JMP" if form == "jump" else "CH32RV_IRQ"
    exti_macro = "CH32RV_EXTI_JMP" if form == "jump" else "CH32RV_EXTI"
    width = max((len(h) for h in entries if h), default=0)
    # Slots 6 and 7 (offset 0x18 of the image) hold the image's name, the part number without "CH32"
    # (crt0_ch32.S, CH32RV_ID). Every series reserves them; one that does not needs another place for the name.
    if entries[5] is not None or entries[6] is not None:
        raise SystemExit(f"vector variant {variant}: slots 6 and 7 are not reserved (the image's name goes there)")
    for slot, handler in enumerate(entries, start=1):
        if slot in (6, 7):
            body = f"    CH32RV_ID {slot - 6}"
            pad = " " * max(1, 9 + width + 1 - len(body) + 4)
            out.append(f"{body}{pad}/* {slot:3d} reserved: the image's name */")
        elif handler is None:
            body = "    CH32RV_RSV"
            pad = " " * max(1, 9 + width + 1 - len(body) + 4)
            out.append(f"{body}{pad}/* {slot:3d} reserved */")
        else:
            body = f"    {exti_macro if handler in exti else macro} {handler}"
            pad = " " * max(1, 9 + width + 1 - len(body) + 4 + 9)
            out.append(f"{body}{pad}/* {slot:3d} */")
    return "\n".join(out) + "\n"


# ---------------------------------------------------------------- pin maps
# ADR-0010: pin = ((port + 2) << 5) | bit, so PA0 = 64 and 0..63 stay free for
# the numbers printed on a product board (cores/arduino/internal/ch32rv_pins.h). The pad
# set is the union over every part number in the series, so one header serves
# the ANY entry and all SKUs.
PORTS = "ABCDEF"
PIN_PORT_FIRST = 2   # CH32RV_PIN_PORT_FIRST
# Pads whose datasheet name is a primary function ("OSC_IN", "LO1"); pinout.csv
# carries the port name in its port/gpio columns when the datasheet gives one.
PAD_PORT_RE = re.compile(r"^P([A-F])(\d+)")
PORT_SIGNAL_RE = re.compile(r"^P([A-F])(\d+)$")
# ADC channels by pinout.csv's normalised columns (spelling=fixed in
# index/columns.csv): peripheral ADC<n>, role IN<channel> - whether the datasheet
# printed ADC_IN3, ADC1_IN3 or A3 (device-data R-36, 2026-10-01).
ADC_PERIPHERAL_RE = re.compile(r"^ADC(\d+)$")
ADC_ROLE_RE = re.compile(r"^IN(\d+)$")

# Pads that are GPIO-shaped in pinout.csv but are not GPIO port bits at all
# (dedicated analog/RF/PHY balls). Excluded from the pin map on purpose.
# NRST is here only for CH32V103, whose pinout.csv marks it gpio but gives it no
# port name. Other families expose their reset pin as a normal pad (PD7 on
# V003), so this is a data gap rather than a hardware difference - if the pin
# turns out to be usable, device-data must name its port before it is exposed.
NON_PORT_PADS = {"ANT", "HO3", "ISP1", "LED0", "LED1",
                 "MDITP", "MDITN", "MDIRP", "MDIRN", "NRST"}

# Register bits that are NOT harmless to write even though no pin carries them
# (ADR-0010 #4 makes unbonded pads harmless; these are the exception).
# Keyed by ch32-device-data errata id, which generate.py verifies still exists.
def load_wide_timers(tables: pathlib.Path) -> dict:
    """family -> {timer numbers whose counter is wider than 16 bits}.

    On such a timer CNT, ATRLR and CHnCVR are one 32-bit register, and a
    16-bit store is replicated into both halves - see ch32rv_registers.h. This
    was a hand-written table (WIDE_TIMERS) until timers.csv arrived upstream;
    the hand-written version had every emitted value right but one basis
    wrong (it called the plain CH32V20x TIM4 wide on the strength of the EVT
    header's union, where the reference manual says 16 bits - the wide one is
    the V205 die that shares that header).
    """
    wide: dict = {}
    for r in read_table(tables, "timers.csv"):
        if int(r["counter_width_bits"] or 16) > 16:
            number = int(r["timer"].removeprefix("TIM"))
            # `condition` narrows some rows to a die variant (TIM5 is 32-bit
            # only on the V20x D8/D8W dies). Ignored on purpose: treating the
            # timer as wide everywhere in the family is the safe direction,
            # because a 32-bit store to a 16-bit timer is harmless (measured
            # on CH32V203C8T6) while the reverse silenced tone() on CH32L103.
            wide.setdefault(r["family"], set()).add(number)
    return wide


def load_timer_capabilities(tables: pathlib.Path) -> dict:
    """family -> timer number -> normalised peripheral capabilities."""
    out: dict = {}
    for r in read_table(tables, "timers.csv",
                        ("family", "timer", "kind", "counter_width_bits",
                         "channels", "complementary", "update_vector")):
        number = int(r["timer"].removeprefix("TIM"))
        out.setdefault(r["family"], {})[number] = {
            "kind": r["kind"],
            "width": int(r["counter_width_bits"] or 16),
            "channels": int(r["channels"] or 0),
            "complementary": bool(r["complementary"]),
            "update_vector": r["update_vector"],
        }
    return out


UNUSABLE_PADS = {
    "x035-pc10-pc17-bonded": {
        "series": ("CH32X033", "CH32X035"),
        "pads": (("C", 10), ("C", 11)),
        # Upstream refined this while the pads were still absent from the
        # tables: the pairs PC10/PC17 and PC11/PC16 each share one physical
        # lead, so the two halves of a pair must never both be outputs.
        # Marking the PC10/PC11 side unusable is the conservative half of
        # that rule, kept even now that they are generated as real pads.
        "note": ("PC10/PC17 and PC11/PC16 are internally bonded pairs "
                 "sharing one lead; never drive both halves of a pair. The "
                 "core marks PC10/PC11 as the never-driven side."),
    },
}

# Errata the core works around in behaviour rather than by leaving pads alone.
# Each is written into the variant header of its series, so someone reading the
# pin map sees why a pin mode does not do what the reference manual says. Keyed
# by ch32-device-data errata id, verified to exist like UNUSABLE_PADS; the note
# says what the core does (the code carries the same id in a comment).
BEHAVIORAL_ERRATA = {
    "x035-usb-pads-open-drain": {
        "series": ("CH32X033", "CH32X035"),
        "note": ("PC16/PC17 are the USB PHY pads; while AFIO_CTLR.USB_PHY_V33 "
                 "is set (reset default) an open-drain output on them drives "
                 "high instead of releasing. The core clears the bit whenever "
                 "either pad becomes an output (ch32rv_gpio_set_config); USB "
                 "init sets it again."),
    },
    "x035-no-gpio-open-drain": {
        "series": ("CH32X033", "CH32X035"),
        "note": ("The GPIO block has no general-purpose open-drain output. "
                 "OUTPUT_OPENDRAIN is emulated: released is a floating input, "
                 "low is push-pull low, and digitalWrite() switches between "
                 "them (wiring_digital.c)."),
    },
}


def load_pin_functions(tables: pathlib.Path) -> tuple:
    """(all rows, function rows) of index/pinout.csv, the latter in a fixed order.

    pinout.csv lists one row per (part, lead, function), and a lead with no
    function still gets a row, so the function rows are the ones with a
    signal. Row order is not part of upstream's contract (the file is laid
    out by lead number today; evidence/pin_functions.csv, which this
    replaced, was sorted by pad), while two rules here do depend on the
    order they see: resolve_pin_candidates() breaks ties by "last in table
    order", the tie-break decided on 2026-08-25, and load_pwm_pins() lets the
    last default-route timer channel on a pad win. Sorting by (part, pad,
    signal, route) pins that order to the one those decisions were made
    against, so an upstream re-sort cannot move a default pin.
    """
    rows = read_table(tables, "pinout.csv",
                      ("part_number", "family", "pad", "kind", "port", "gpio",
                       "signal", "route"))
    functions = [r for r in rows if r["signal"]]
    functions.sort(key=lambda r: (r["part_number"], r["pad"], r["signal"],
                                  r["route"]))
    return rows, functions


def load_pin_tables(tables: pathlib.Path):
    """(pads, adc) keyed by part number.

    pads: part -> sorted [(port, bit)]
    adc:  part -> {channel: (port, bit)} for ADC1 only (see below)
    """
    # One row per (part, lead, function); a lead with no function still gets
    # one row, so the pad list is the distinct (part, pad) pairs and the
    # function list is the rows with a signal.
    pinout, functions = load_pin_functions(tables)

    # (part, pad) -> (port, bit), as pinout.csv reads the pad: the pad's own
    # name with decorations dropped (PA0-WKUP -> A0), or, for a pad named after
    # its primary function (M007/M103's gate-driver pad HO1 is PA3's bond),
    # the port name the datasheet gives in parentheses. Empty for pads that
    # are not GPIO port bits.
    alias = {}
    pinrows = {}
    family = {}
    for r in pinout:
        key = (r["part_number"], r["pad"])
        pinrows.setdefault(key, r["kind"])
        family.setdefault(r["part_number"], r["family"])
        if r["port"] and r["gpio"]:
            alias.setdefault(key, (r["port"], int(r["gpio"])))

    def resolve(part: str, pad: str):
        got = alias.get((part, pad))
        if got is None:
            m = PAD_PORT_RE.match(pad)
            got = (m.group(1), int(m.group(2))) if m else None
        return got

    pads: dict[str, set] = {}
    unresolved = set()
    for (part, pad), kind in pinrows.items():
        if kind not in ("gpio", "analog"):
            continue
        got = resolve(part, pad)
        if got is None:
            if pad not in NON_PORT_PADS:
                unresolved.add((part, pad))
            continue
        pads.setdefault(part, set()).add(got)

    # A<n> is ADC1's channel n. On most series the other ADCs repeat the same
    # channel numbers on the same pads, so A<n> stays unambiguous and there is
    # nothing else to reach. CH32X305 and CH32X315 are the exception: their
    # four ADCs sit on *disjoint* pads (ADC1_IN0 is PA2, ADC2_IN0 is PB6), so
    # 30 of X305's 39 analog pads and 36 of X315's 48 cannot be named by any
    # A<n>. Those are collected separately, keyed by (instance, channel), and
    # reached through CH32RV_PIN_TO_ADC_INSTANCE rather than through a new alias.
    adc: dict[str, dict] = {}
    adc_all: dict[str, dict] = {}
    for r in functions:
        pm_ = ADC_PERIPHERAL_RE.match(r.get("peripheral", ""))
        rm_ = ADC_ROLE_RE.match(r.get("role", ""))
        if not (pm_ and rm_):
            continue
        instance, channel = int(pm_.group(1)), int(rm_.group(1))
        got = resolve(r["part_number"], r["pad"])
        if got is None:
            continue
        prev = adc_all.setdefault(r["part_number"], {}).setdefault(
            (instance, channel), got)
        if prev != got:
            raise SystemExit(f"{r['part_number']}: ADC{instance} channel "
                             f"{channel} maps to both {prev} and {got}")
        if instance != 1:
            continue
        prev = adc.setdefault(r["part_number"], {}).setdefault(channel, got)
        if prev != got:
            raise SystemExit(f"{r['part_number']}: ADC1 channel {channel} maps to "
                             f"both {prev} and {got}")
    return pads, adc, adc_all, unresolved


# CH32H41x has no fixed DMA requests: any of its sixteen channels (DMA1 and DMA2,
# eight each, behind DMAMUX channels 1..16) takes any request (dma.csv: "DMAMUX:
# any channel can take this request"). The USARTs' receive and transmit get
# channels by this table, chosen here so that the libraries' fixed channels
# stay theirs: CH32RVAdcStream's DMA1 channel 1 and CH32RVLogicCapture's DMA2
# channel 8 go to USART8, the last; USART1..7 take the other fourteen in order
# (RX before TX). The claim in ch32rv_dma.c settles a clash at run time.
DMAMUX_UART_CHANNELS = [(1, c) for c in range(2, 9)] + [(2, c) for c in range(1, 8)]
DMAMUX_UART8 = {"RX": (2, 8), "TX": (1, 1)}


# Blocks whose library needs only the base address (their registers' offsets are the library's, from the RM).
BASE_ONLY_BLOCKS = ("ECDC", "GPHA")
REG_BLOCKS: dict = {}


def load_dma_blocks(tables: pathlib.Path) -> dict:
    """family -> {block: base address} from register_blocks.csv (the DMA
    controllers and channels dma_line() reads)."""
    blocks: dict = {}
    for r in read_table(tables, "register_blocks.csv", ("family", "block", "base_address")):
        blocks.setdefault(r["family"], {})[r["block"]] = int(r["base_address"], 16)
    return blocks


def dma_line(blocks: dict, family: str, dma: int, ch: int, request: int, user: str) -> tuple:
    """(dma, channel, channel registers, flag register, flag shift, DMAMUX
    request or 0): one CH32RV_DMA_LINE (internal/ch32rv_dma.h).

    The flags: channels 1..8 at the regular 0x14 stride keep theirs in INTFR,
    four bits each from bit 0. The rest (V30x / V4x7's channels from 8 on, at a
    0x10 stride, and X3x5's 9..11) have them in DMAx_EXTEN's INTFR, four bits
    each from the first such channel (ch32v30x_dma.h DMA2_FLAG_GL8 0x20000001,
    ch32v4x7_dma.h DMA1_FLAG_GL8 0x40000001, ch32x3x5_dma.h DMA1_FLAG_GL9
    0xA0000001)."""
    b = blocks.get(family, {})
    base, cbase = b.get(f"DMA{dma}"), b.get(f"DMA{dma}_Channel{ch}")
    if base is None or cbase is None:
        raise SystemExit(f"ERROR: {family}: register_blocks.csv has no DMA{dma} / "
                         f"DMA{dma}_Channel{ch}, which dma.csv names for {user}")

    def extended(c: int) -> bool:
        cb = b.get(f"DMA{dma}_Channel{c}")
        return c > 8 or cb != base + 0x08 + (c - 1) * 0x14

    if not extended(ch):
        return (dma, ch, cbase, base, 4 * (ch - 1), request)
    first = min(c for c in range(1, 17) if f"DMA{dma}_Channel{c}" in b and extended(c))
    exten = b.get(f"DMA{dma}_EXTEN")
    if exten is None:
        raise SystemExit(f"ERROR: {family}: DMA{dma} channel {ch} keeps its flags in "
                         f"DMA{dma}_EXTEN, which register_blocks.csv does not have")
    return (dma, ch, cbase, exten, 4 * (ch - first), request)


def load_uart_dma(tables: pathlib.Path) -> dict:
    """family -> {USART number: {"RX" | "TX": (dma, channel, channel registers,
    flag register, flag shift, DMAMUX request or 0)}}, from index/dma.csv and
    register_blocks.csv. HardwareSerial's DMA buffers (setRxBufferSize() /
    setTxBufferSize()) run on these (the flags: dma_line())."""
    blocks = load_dma_blocks(tables)

    def line(family: str, dma: int, ch: int, request: int) -> tuple:
        return dma_line(blocks, family, dma, ch, request, "a USART")

    found: dict = {}
    for r in read_table(tables, "dma.csv", ("family", "dma", "channel", "request_id",
                                             "peripheral", "request", "remap")):
        m = re.match(r"^U(?:S)?ART(\d+)_(RX|TX)$", r["request"])
        p = re.match(r"^U(?:S)?ART(\d+)$", r["peripheral"])
        if not (m and p) or r["remap"] not in ("", "default"):
            continue       # X3x5's "remap" rows are another channel map, not the reset one
        key = (r["family"], int(m.group(1)), m.group(2))
        if r["dma"]:
            got = (int(r["dma"].removeprefix("DMA")), int(r["channel"]), 0)
        else:
            got = (0, 0, int(r["request_id"]))
        prev = found.setdefault(key, got)
        if prev != got:
            raise SystemExit(f"ERROR: dma.csv gives {key} both {prev} and {got} "
                             f"(a die variant's rows differ: choose by evt variant here)")
    out: dict = {}
    for (family, index, role), (dma, ch, request) in found.items():
        if request:
            dma, ch = (DMAMUX_UART8[role] if index == 8 else
                       DMAMUX_UART_CHANNELS[2 * (index - 1) + (role == "TX")])
        out.setdefault(family, {}).setdefault(index, {})[role] = line(family, dma, ch, request)
    for family, b in blocks.items():
        if "DMAMUX" in b and family in out:
            out[family]["mux"] = b["DMAMUX"]
    return out


# DMAMUX (CH32H41x): SPIn's receive and transmit channels. Every channel is
# already some USART's (DMAMUX_UART_CHANNELS), so these share: SPI1 / SPI2 take
# USART7's and USART5's (the USARTs a sketch reaches last), SPI3 / SPI4
# USART4's and USART3's. The SPI claims its pair for a transfer only and moves
# the bytes by the CPU when another holds one (libraries/SPI).
DMAMUX_SPI_CHANNELS = {1: ((2, 6), (2, 7)), 2: ((2, 2), (2, 3)),
                       3: ((1, 8), (2, 1)), 4: ((1, 6), (1, 7))}
# family -> {SPI number: {"RX" | "TX": dma_line tuple}} (load_spi_dma).
SPI_DMA: dict = {}
# family -> {ADC number: dma_line tuple} (load_adc_dma).
ADC_DMA: dict = {}
# family -> {block: base address} (load_dma_blocks): every DMA channel, for CH32RV_DMA_CHANNELS.
DMA_BLOCKS: dict = {}


def load_adc_dma(tables: pathlib.Path) -> dict:
    """family -> {ADC number: (dma, channel, channel registers, flag register,
    flag shift, 0)}, from index/dma.csv: the channel each ADC's own request
    reaches, where a series' ADCs have pads of their own (CH32RV_ADC_UNITS)."""
    blocks = load_dma_blocks(tables)
    out: dict = {}
    for r in read_table(tables, "dma.csv", ("family", "dma", "channel", "peripheral", "request", "remap")):
        m = re.match(r"^ADC(\d+)$", r["request"])
        if not m or r["peripheral"] != r["request"] or not r["dma"] or r["remap"] not in ("", "default"):
            continue
        out.setdefault(r["family"], {})[int(m.group(1))] = dma_line(
            blocks, r["family"], int(r["dma"].removeprefix("DMA")), int(r["channel"]), 0, "an ADC")
    return out


def load_spi_dma(tables: pathlib.Path) -> dict:
    """family -> {SPI number: {"RX" | "TX": (dma, channel, channel registers,
    flag register, flag shift, DMAMUX request or 0)}}, from index/dma.csv: the
    SPI library's DMA transfers run on these."""
    blocks = load_dma_blocks(tables)
    found: dict = {}
    for r in read_table(tables, "dma.csv", ("family", "dma", "channel", "request_id",
                                             "peripheral", "request", "remap")):
        p = re.match(r"^SPI(\d+)$", r["peripheral"])
        m = re.match(r"^SPI(?:[/_]I2S)?(\d*)_(RX|TX)$", r["request"])
        if not (m and p) or r["remap"] not in ("", "default", "selectable"):
            continue
        key = (r["family"], int(p.group(1)), m.group(2))
        if r["dma"]:
            got = (int(r["dma"].removeprefix("DMA")), int(r["channel"]), 0)
        else:
            got = (0, 0, int(r["request_id"]))
        # V205's "selectable" requests are on DMA1 or DMA2 by EXTEN_CTLR1,
        # whose reset value (0) puts them on DMA1 (CH32V205RM 30.2.2): that row.
        if r["remap"] == "selectable" and got[0] != 1:
            continue
        prev = found.setdefault(key, got)
        if prev != got:
            raise SystemExit(f"ERROR: dma.csv gives {key} both {prev} and {got}")
    out: dict = {}
    for (family, index, role), (dma, ch, request) in found.items():
        if request:
            if index not in DMAMUX_SPI_CHANNELS:
                raise SystemExit(f"ERROR: {family}: no DMAMUX channels chosen for SPI{index}")
            dma, ch = DMAMUX_SPI_CHANNELS[index][role == "TX"]
        out.setdefault(family, {}).setdefault(index, {})[role] = dma_line(
            blocks, family, dma, ch, request, f"SPI{index}")
    return out


# DMAMUX (CH32H41x): the DAC channels' requests (103, 104) on these channels - every channel is already some
# USART's, so they share (USART6's transmit and USART2's): the claim in ch32rv_dma.c settles a clash at run time.
DMAMUX_DAC_CHANNELS = {1: (2, 5), 2: (1, 5)}
# family -> {DAC channel: dma_line tuple} (load_dac_dma); family -> [(timer, TSEL value)] and the software trigger's
# value (load_dac_triggers).
DAC_DMA: dict = {}
DAC_TRIGGERS: dict = {}


def load_dac_dma(tables: pathlib.Path) -> dict:
    """family -> {1 | 2: dma_line tuple}: the DAC channels' DMA requests (index/dma.csv; CH32RVDac's waves)."""
    blocks = load_dma_blocks(tables)
    out: dict = {}
    for r in read_table(tables, "dma.csv", ("family", "dma", "channel", "request_id", "peripheral", "request")):
        m = re.match(r"^DAC(?:_CH)?([12])$", r["request"])
        if not m:
            continue
        index = int(m.group(1))
        if r["dma"]:
            dma, ch, request = int(r["dma"].removeprefix("DMA")), int(r["channel"]), 0
        else:
            (dma, ch), request = DMAMUX_DAC_CHANNELS[index], int(r["request_id"])
        out.setdefault(r["family"], {})[index] = dma_line(blocks, r["family"], dma, ch, request, f"DAC{index}")
    return out


# DMAMUX (CH32H41x): every timer's update request (TIMn_UP) on this one channel - every channel is already some
# USART's, so it shares (USART3's receive): the claim in ch32rv_dma.c settles a clash at run time, and one PWM
# sequence (CH32RVPwmSequence) runs at a time there.
DMAMUX_TIM_UP_CHANNEL = (1, 6)
# family -> {timer: dma_line tuple} (load_timer_up_dma).
TIM_UP_DMA: dict = {}


def load_timer_up_dma(tables: pathlib.Path) -> dict:
    """family -> {timer number: dma_line tuple}: the timers' update requests (index/dma.csv), on which
    CH32RVPwmSequence moves one compare value per period. A die variant's rows that differ keep the first; V205's
    "selectable" requests the DMA1 row (EXTEN_CTLR1's reset value)."""
    blocks = load_dma_blocks(tables)
    out: dict = {}
    for r in read_table(tables, "dma.csv", ("family", "dma", "channel", "request_id", "peripheral", "request",
                                             "remap")):
        m = re.fullmatch(r"TIM(\d+)_UP", r["request"])
        if not m or r["remap"] not in ("", "default", "selectable"):
            continue
        timer = int(m.group(1))
        if r["dma"]:
            dma, ch, request = int(r["dma"].removeprefix("DMA")), int(r["channel"]), 0
        else:
            (dma, ch), request = DMAMUX_TIM_UP_CHANNEL, int(r["request_id"])
        if r["remap"] == "selectable" and dma != 1:
            continue
        out.setdefault(r["family"], {}).setdefault(
            timer, dma_line(blocks, r["family"], dma, ch, request, f"TIM{timer}_UP"))
    return out


# ADC1 + ADC2 together (dual mode, CH32RVAdcStream): family -> {mode: DUALMOD value} from index/adc_dual_modes.csv,
# with the field's shift. Which parts have the second ADC is parts.csv's adc_units (CH32V103 has the table's rows -
# the shared reference manual's - but no ADC2 block and no count).
ADC_DUAL: dict = {}


def load_adc_dual(tables: pathlib.Path) -> dict:
    """family -> (DUALMOD's shift, {mode: value}) for the modes CH32RVAdcStream uses."""
    out: dict = {}
    for r in read_table(tables, "adc_dual_modes.csv", ("family", "field", "bits", "value", "mode")):
        if r["field"] != "DUALMOD":
            continue
        shift = int(r["bits"].split(":")[1])
        out.setdefault(r["family"], (shift, {}))[1][r["mode"]] = int(r["value"])
    return out


def load_dac_triggers(tables: pathlib.Path) -> dict:
    """family -> ([(timer, TSEL value)], software trigger's value or None) from index/dac_triggers.csv (TSEL1's;
    TSEL2 takes the same values)."""
    out: dict = {}
    for r in read_table(tables, "dac_triggers.csv", ("family", "field", "value", "trigger", "kind")):
        if r["field"] != "TSEL1":
            continue
        timers, soft = out.setdefault(r["family"], ([], [None]))
        m = re.fullmatch(r"TIM(\d+)_TRGO", r["trigger"])
        if r["kind"] == "timer" and m:
            timers.append((int(m.group(1)), int(r["value"])))
        elif r["trigger"] == "SWTRIG":
            soft[0] = int(r["value"])
    return {f: (sorted(t, key=lambda x: x[1]), s[0]) for f, (t, s) in out.items()}


# SDIO (SD_MMC, internal/ch32rv_sdio.h): the signals in the order the core's
# pad table numbers them.
SDIO_SIGNALS = ("CK", "CMD", "D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7")
# DMAMUX (CH32H41x): any channel takes the SDIO request; this one, DMA2
# channel 4, is the channel SDIO has fixed on V30x / V4x7 (the EVT's DMA1
# channel 1 is UART8's transmit one here, DMAMUX_UART8). The claim in
# ch32rv_dma.c settles a clash at run time: SD_MMC then moves the FIFO by the
# CPU.
DMAMUX_SDIO = (2, 4)
# A default route the core selects by itself: one of the pad's conditions
# (pinout.csv's condition column, '|' between alternatives) needs no more than
# the peripheral's own clock (<PERIPHERAL>EN=1) and remaps left at 0 (..._RM=0).
# A default that also needs another block - V30x / V4x7's PB14 / PB15 as SDIO
# D0 / D1 only while the Ethernet MAC is clocked ("SDIOEN=1&ETHMACEN=1";
# CH32V20x_30xDS0 notes 7 / 8, CH32FV2x_V3xRM table 10-44, CH32V407RM table
# 10-43) - is not one: the core does not clock the MAC to move SDIO.
def default_route_selectable(peripheral: str, condition: str) -> bool:
    if not condition:
        return True
    own = f"{peripheral}EN=1"
    return any(all(term == own or re.fullmatch(r"\w+_RM=0", term) for term in alt.split("&"))
               for alt in condition.split("|"))


def load_sdio(tables: pathlib.Path) -> dict:
    """family -> {"base": SDIO's address, "dma": dma_line() tuple or None,
    "remap": [(register, bit)] of the AFIO field or [], "pads": {part:
    {((port, bit), signal index, route)}}} for the families with the SDIO host
    (register_blocks.csv SDIO; dma.csv's SDIO request; pinout.csv's SDIO_*
    signals; routes.csv's afio-sdio-remap field). route is pinout.csv's
    (default, remap-N, af-N)."""
    blocks = load_dma_blocks(tables)
    out: dict = {}
    for family, b in blocks.items():
        if "SDIO" in b:
            out[family] = {"base": b["SDIO"], "dma": None, "remap": [], "pads": {}}
    for r in read_table(tables, "dma.csv", ("family", "dma", "channel", "request_id", "peripheral")):
        if r["peripheral"] != "SDIO" or r["family"] not in out:
            continue
        if r["dma"]:
            got = dma_line(blocks, r["family"], int(r["dma"].removeprefix("DMA")), int(r["channel"]), 0, "SDIO")
        else:
            got = dma_line(blocks, r["family"], *DMAMUX_SDIO, int(r["request_id"]), "SDIO")
        prev = out[r["family"]]["dma"]
        if prev is not None and prev != got:
            raise SystemExit(f"ERROR: dma.csv gives {r['family']}'s SDIO both {prev} and {got}")
        out[r["family"]]["dma"] = got
    series_family = {}
    for family, names in _family_series(tables).items():
        for name in names:
            series_family[name] = family
    for r in read_table(tables, "routes.csv", ("series", "selector", "controller", "bits")):
        if r["selector"] != "afio-sdio-remap" or r["controller"] != "afio":
            continue
        family = series_family.get(r["series"])
        if family not in out:
            continue
        bits = [(reg, int(bit)) for reg, _, bit in (e.partition(":") for e in r["bits"].split(";") if e)]
        if out[family]["remap"] and out[family]["remap"] != bits:
            raise SystemExit(f"ERROR: routes.csv gives {family}'s SDIO remap two layouts")
        out[family]["remap"] = bits
    _, functions = load_pin_functions(tables)
    for r in functions:
        info = out.get(r["family"])
        sig = r["signal"]
        if info is None or not sig.startswith("SDIO_") or sig[5:] not in SDIO_SIGNALS:
            continue
        m = PAD_PORT_RE.match(r["pad"])
        if not m:
            continue
        pad = (m.group(1), int(m.group(2)))
        if r["route"] == "default" and not default_route_selectable("SDIO", r.get("condition", "")):
            continue
        info["pads"].setdefault(r["part_number"], set()).add((pad, SDIO_SIGNALS.index(sig[5:]), r["route"]))
    return out


def load_gpio_speed(tables: pathlib.Path) -> dict:
    """family -> offset of GPIOx_SPEED, for the families whose pads take their
    output speed from a register of its own (two bits a pad; CH32H417RM
    9.3.1.8: 00 10 MHz, 01 50, 10 100, 11 180 MHz, reset 10 MHz) instead of
    the configuration nibble's MODE."""
    out: dict = {}
    for r in read_table(tables, "registers.csv", ("family", "type", "register", "offset")):
        if r["type"] == "GPIO" and r["register"] == "SPEED":
            out[r["family"]] = int(r["offset"], 16)
    return out


# series -> the debug interface's pads (SWDIO / SWIO first, then SWCLK when the
# series has a two-wire interface), from index/debug_interfaces.csv. Set by
# main() before the variants are written; gen_pins() reads it.
DEBUG_PADS: dict = {}


def load_debug_pads(tables: pathlib.Path) -> dict:
    """series -> [pads] of its debug interface. Every series with a row has
    AFIO_PCFR1.SW(J)_CFG at bits 26:24, and 100b there turns the interface off
    until reset (evidence/register_fields.csv) - CH32RV.releaseDebugPins()."""
    out: dict = {}
    for r in read_table(tables, "debug_interfaces.csv", ("series", "swdio_pads", "swclk_pads")):
        out[r["series"]] = [p for p in (r["swdio_pads"], r["swclk_pads"]) if p]
    return out


def load_adc_bases(tables: pathlib.Path) -> dict:
    """family -> {instance: base address}, from index/register_blocks.csv.

    Only the base differs between instances: index/registers.csv gives the same
    offsets for every ADC-bearing family, CH32X315 included, for all eight
    registers analogRead() touches. The X315 rows are `confirmed` against the
    reference manual, which is why this can be generated rather than guessed.
    """
    out: dict = {}
    for r in read_table(tables, "register_blocks.csv"):
        if r.get("type") != "ADC":
            continue
        m = re.match(r"^ADC(\d+)$", r.get("block", ""))
        if not m:
            continue
        out.setdefault(r["family"], {})[int(m.group(1))] = int(
            r["base_address"], 16)
    return out


def load_adc_internal(tables: pathlib.Path) -> dict:
    """family -> {"vrefint" | "temperature_sensor": row} from adc_internal.csv:
    the internal channel's number, its datasheet constants, and the CTLR2 bit
    that switches it on (none: always connected). Rows without a channel
    (CH32M030: searched, not found) are left out."""
    out: dict = {}
    for r in read_table(tables, "adc_internal.csv", ("family", "source", "channel")):
        if not r["channel"]:
            continue
        out.setdefault(r["family"], {})[r["source"]] = r
    return out


# Families whose ADC has an input buffer (CTLR1 bit 26, EVT ADC_BufferCmd) that
# the internal channels need: the EVT's Internal_Temperature examples turn it
# on before reading them, and without it CH32L103 read Vrefint about 40 %
# low (measured 2026-10-15). Not in device-data.
ADC_BUFFER_FAMILIES = {"CH32V006", "CH32V20x", "CH32V205", "CH32V307",
                       "CH32L103", "CH32X315"}


# Families whose ADC needs the EVT's offset correction: Get_CalibrationValue()
# converts the internal VDDA / 2 channel and adds 2048 minus that to every
# result. CH32L103 read VDDA / 2 as 1426 instead of 2048 without it (measured
# 2026-10-15) - every pad about 620 counts low. Channel 18 there
# (ADC_Channel_CalInternal). Not in device-data. V20x / V30x's EVT has a
# Get_CalibrationValue() of another kind (2048 minus ADC_RDATAR read after
# each CAL), which those families leave out: on V203C8T6 it gave +584..+617
# and on V307 +1728, while the raw Vrefint already put VDD at 3.36 / 3.19 V
# on 3.3 V boards (with the offset 2.4 / 2.6 V).
ADC_OFFSET_CAL_CHANNEL = {"CH32L103": 18}

# Families whose calibration needs the EVT's ADC_FIFO_Cmd() first: it sets bit
# 9 of an undocumented FLASH word (0x4002202C, "offset calibration") behind the
# flash and option keys. A CH32L103C8T6 calibrated without it read every
# conversion about 530 counts high (0 V as 536, VDDA / 2 as 2587); with it, 0 V
# as 8-12 and VDDA / 2 as 2041 (measured 2026-12-19). Not in device-data.
ADC_FLASH_OFFSET_CAL = {"CH32L103"}

# The temperature sensor's factory calibration word (EVT TempSensor_Volt_To_Temper; device-data has no column
# for it): low half the sensor's millivolts at the high half's degrees C, and which way the voltage goes. V103's
# rises with temperature (Temper = Refer_Temper + ...), the others' falls - the datasheets give the slope unsigned.
TEMP_CAL = {"CH32V103": (0x1FFFF898, +1), "CH32V20x": (0x1FFFF720, -1), "CH32V307": (0x1FFFF720, -1),
            "CH32L103": (0x1FFFF720, -1), "CH32V205": (0x1FFFF720, -1), "CH32V407": (0x1FFFF7D8, -1),
            "CH32H417": (0x1FFFF76C, -1)}


def adc_internal_defines(info: dict, family: str = "") -> list:
    """The variant lines for analogReadVref() / analogReadTemp()."""
    out = []
    if family in ADC_OFFSET_CAL_CHANNEL:
        out.append("/* ADC offset correction: VDDA / 2 on this channel should read 2048 */")
        out.append(f"#define CH32RV_ADC_CAL_CHANNEL {ADC_OFFSET_CAL_CHANNEL[family]}")
        out.append("")
    if family in ADC_FLASH_OFFSET_CAL:
        out.append("/* The calibration wants FLASH's undocumented offset-calibration bit first (EVT ADC_FIFO_Cmd) */")
        out.append("#define CH32RV_ADC_FLASH_OFFSET_CAL 1")
        out.append("")
    vref = info.get("vrefint")
    temp = info.get("temperature_sensor")
    if not vref:
        return out
    out.append("/* ---- ADC internal channels (device-data adc_internal.csv):")
    out.append(" *      analogReadVref(), analogReadTemp(), CH32RV.getVddMillivolts() ---- */")
    out.append(f"#define CH32RV_ADC_VREFINT_CHANNEL {int(vref['channel'])}")
    mv = vref["vrefint_mv"] or ""
    if not mv and vref["vrefint_mv_min"] and vref["vrefint_mv_max"]:
        mv = str((int(vref["vrefint_mv_min"]) + int(vref["vrefint_mv_max"])) // 2)
    if mv:
        out.append(f"#define CH32RV_ADC_VREFINT_MV {int(float(mv))}")
    if temp and temp["v25_mv"] and temp["avg_slope_uv_c"]:
        out.append(f"#define CH32RV_ADC_TEMP_CHANNEL {int(temp['channel'])}")
        out.append(f"#define CH32RV_ADC_TEMP_V25_MV {int(float(temp['v25_mv']))}")
        out.append(f"#define CH32RV_ADC_TEMP_SLOPE_UV {int(float(temp['avg_slope_uv_c']))}")
        if family in TEMP_CAL:
            addr, sign = TEMP_CAL[family]
            out.append(f"#define CH32RV_ADC_TEMP_CAL_ADDR 0x{addr:08X}u   /* factory word: mV | degrees C << 16 (EVT) */")
            out.append(f"#define CH32RV_ADC_TEMP_RISES {1 if sign > 0 else 0}   /* the voltage goes up with temperature */")
    bit = (temp or vref).get("enable_bit") or vref.get("enable_bit")
    reg = (temp or vref).get("enable_register") or vref.get("enable_register")
    if bit and reg == "CTLR2":
        out.append(f"#define CH32RV_ADC_INTERNAL_ENABLE (1u << {int(bit)})   "
                   f"/* CTLR2.{(temp or vref)['enable_field']} */")
    if family in ADC_BUFFER_FAMILIES:
        out.append("#define CH32RV_ADC_BUFFER_ENABLE (1u << 26)   /* CTLR1.BUFEN */")
    out.append("")
    return out


def load_pvd(tables: pathlib.Path) -> dict:
    """series -> the programmable voltage detector, for CH32RV.setLowVoltageDetect()
    (ch32rv_pvd.c): the falling-edge threshold of each PLS value in mV
    (pvd_levels.csv, the datasheets' V_PVD tables) and, per family, PWR_CTLR's PLS mask,
    whether there is a PVDE bit (CH32X033 / X035 have none: their PVD is always on)
    and PWR_CSR's PVDO bit (registers.csv).

    A series gets the rows that name it alone when there are any (CH32V203 has its
    own sheet's and the CH32V205 sheet's, which covers the V203 parts on the V205
    die), else the rows it shares. A PLS value without a row (CH32L103 lists five
    of eight before device-data cb02bca) is left out at the top; a hole below the
    last is an error. Series without rows (CH32M030, CH32V004: their datasheets
    have no PVD table) get nothing."""
    fields: dict = {}
    for r in read_table(tables, "registers.csv",
                        ("family", "type", "register", "field", "bits", "kind")):
        if r["type"] != "PWR" or r["register"] not in ("CTLR", "CSR"):
            continue
        fields[(r["family"], r["register"], r["field"])] = r["bits"]
    per_family: dict = {}
    for (family, reg, field), bits in fields.items():
        if reg == "CTLR" and field == "PLS" and bits:
            hi, lo = (int(x) for x in bits.split(":"))
            if lo != 5:
                raise SystemExit(f"ERROR: {family}: PWR_CTLR.PLS is at bits {bits}, "
                                 "not from bit 5 as ch32rv_pvd.c writes it")
            per_family.setdefault(family, {})["pls_mask"] = ((1 << (hi - lo + 1)) - 1) << lo
    for family, info in per_family.items():
        info["pvde"] = (family, "CTLR", "PVDE") in fields
        pvdo = fields.get((family, "CSR", "PVDO"))
        if not pvdo:
            raise SystemExit(f"ERROR: {family}: PWR_CTLR has PLS but PWR_CSR no PVDO")
        info["pvdo_bit"] = int(pvdo)
    fam_of_series = {s: f for f, ss in _family_series(tables).items() for s in ss}
    rows: dict = {}
    for r in read_table(tables, "pvd_levels.csv", ("series", "pls", "edge", "typ", "unit")):
        if r["edge"] != "falling" or not r["typ"] or r["unit"] != "V":
            continue
        names = r["series"].split(";")
        for s in names:
            rows.setdefault(s, {}).setdefault(len(names) == 1, {})[int(r["pls"])] = \
                int(round(float(r["typ"]) * 1000))
    out: dict = {}
    for series, by_kind in rows.items():
        levels = by_kind.get(True) or by_kind.get(False)
        family = fam_of_series.get(series)
        if family not in per_family:
            continue
        n = max(levels) + 1
        if sorted(levels) != list(range(n)):
            raise SystemExit(f"ERROR: {series}: V_PVD rows for PLS {sorted(levels)}, a hole below the top")
        if n > (per_family[family]["pls_mask"] >> 5) + 1:
            raise SystemExit(f"ERROR: {series}: {n} V_PVD levels for a narrower PLS")
        out[series] = dict(per_family[family], fall_mv=[levels[i] for i in range(n)])
    return out


def pvd_defines(info: dict) -> list:
    """The variant lines for CH32RV.setLowVoltageDetect() (ch32rv_pvd.c)."""
    if not info:
        return []
    return [
        "/* ---- programmable voltage detector (device-data pvd_levels.csv,",
        " *      registers.csv PWR): CH32RV.setLowVoltageDetect() ---- */",
        f"#define CH32RV_PVD_LEVELS {len(info['fall_mv'])}",
        "#define CH32RV_PVD_FALL_MV {" + ", ".join(f"{mv}u" for mv in info["fall_mv"])
        + "}   /* VDD falling below, by PLS */",
        f"#define CH32RV_PVD_PLS_MASK 0x{info['pls_mask']:02x}u",
        f"#define CH32RV_PVD_PVDE {1 if info['pvde'] else 0}   /* PWR_CTLR bit 4 (none: always on) */",
        f"#define CH32RV_PVD_PVDO_BIT {info['pvdo_bit']}   /* in PWR_CSR */",
        "",
    ]


def load_esig(tables: pathlib.Path) -> dict:
    """family -> {register: address} from index/esig.csv (R-35): FLACAP (16 bit,
    KiB) and UNIID1..3 (32 bit each, UNIID1 the low word)."""
    out: dict = {}
    for r in read_table(tables, "esig.csv"):
        out.setdefault(r["family"], {})[r["register"]] = int(r["address"], 16)
    return out


# The ARGB block's output signal, as pinout.csv spells it: ARGB_OUT on
# CH32V407 (one pad, the default route), ARGB_TX on CH32X315 (three pads,
# alternate function 5 each).
ARGB_SIGNALS = ("ARGB_OUT", "ARGB_TX")


def load_argb(tables: pathlib.Path) -> dict:
    """family -> {"base": ARGB CTLR address, "dma": (controller, channel,
    the channel's CFGR address), "pads": {part: {(port, bit): route}}} for the
    families with the WS2812 block (register_map.csv ARGB, dma.csv's ARGB
    request, pinout.csv's ARGB output). A family missing its DMA channel or
    its pads gets nothing: the core then sends by the CPU, as everywhere."""
    regs = {(r["family"], r["block"], r["register"]): int(r["address"], 16)
            for r in read_table(tables, "register_map.csv", ("family", "block", "register", "address"))}
    out: dict = {}
    for (family, block, register), address in regs.items():
        if block == "ARGB" and register == "CTLR":
            out[family] = {"base": address, "pads": {}}
    for r in read_table(tables, "dma.csv", ("family", "dma", "channel", "peripheral")):
        if r["peripheral"] != "ARGB" or r["family"] not in out or not r["channel"]:
            continue
        cfgr = regs.get((r["family"], f"{r['dma']}_Channel{r['channel']}", "CFGR"))
        if cfgr is None:
            raise SystemExit(f"ERROR: {r['family']}: dma.csv puts ARGB on {r['dma']} channel {r['channel']}, "
                             f"which register_map.csv does not have")
        out[r["family"]]["dma"] = (r["dma"], int(r["channel"]), cfgr)
    _, functions = load_pin_functions(tables)
    for r in functions:
        if r["signal"] not in ARGB_SIGNALS or r["family"] not in out:
            continue
        m = PAD_PORT_RE.match(r["pad"])
        if m:
            out[r["family"]]["pads"].setdefault(r["part_number"], {})[(m.group(1), int(m.group(2)))] = r["route"]
    return {family: info for family, info in out.items() if "dma" in info and info["pads"]}


def load_errata_ids(tables: pathlib.Path) -> set:
    return {r["id"] for r in read_table(tables, "errata.csv")}


# ------------------------------------------------------- facts from the tables
def _family_series(tables: pathlib.Path) -> dict:
    """family -> its series names. families.csv is the only place that says so."""
    return {r["family"]: r["series"].split(";")
            for r in read_table(tables, "families.csv", ("family", "series"))}


# Families whose IWDG runs from HSI through a fixed divider instead of an LSI.
IWDG_HSI_DIVIDER = {"CH32X035": 1024}


def load_family_facts(tables: pathlib.Path, pads: dict, products: list) -> dict:
    """family -> the values FAMILY used to spell out.

    One value per family, and the table has to agree with itself: a family is
    one silicon, so if two of its series disagree about the HSI that is a data
    bug and guessing which one is right would hide it.
    """
    series_of = {f: set(s) for f, s in _family_series(tables).items()}
    fam_of_series = {s: f for f, ss in series_of.items() for s in ss}
    fam_of_part = {r["part_number"]: fam_of_series.get(r["series"])
                   for r in products}

    def one(family: str, what: str, values: set):
        if len(values) != 1:
            raise SystemExit(f"ERROR: {family}: ch32-device-data gives "
                             f"{len(values)} answers for {what}: {sorted(values)}")
        return values.pop()

    # HSI: operating_conditions carries it as a typical value, because the
    # datasheets specify the oscillator as "typ plus ACC_HSI percent" and have
    # no min/max for it. The CH32V00x rows are qualified by HSI_LP, whose 0
    # branch is the normal-speed one; the low-power rows are kHz and belong to
    # a mode we do not drive.
    hsi: dict = {}
    for r in read_table(tables, "operating_conditions.csv",
                        ("series", "symbol", "condition", "typ", "unit")):
        if r["symbol"] != "F_HSI" or r["unit"] != "MHz" or not r["typ"]:
            continue
        if r["condition"] not in ("", "HSI_LP = 0"):
            continue
        for s in r["series"].split(";"):
            f = fam_of_series.get(s)
            if f:
                hsi.setdefault(f, set()).add(int(float(r["typ"]) * 1e6))

    # LSI: the watchdog's clock. Several datasheets give slightly different
    # typicals for the same family (V203 alone has three rows: its own sheet,
    # an RBT6-qualified one, and the V205 sheet's), and the oscillator is
    # loosely specified anyway (min..max spans a factor of two on some parts),
    # so the *largest* unqualified typical is taken: assuming a fast LSI makes
    # a requested watchdog timeout come out shorter than asked, never longer,
    # and "shorter than asked" is the survivable direction for a watchdog.
    # X033/X035 publish no F_LSI because they have no LSI: their reference
    # manual's clock tree feeds AWU and IWDG from HSI / 1024 (CH32X035RM
    # 3.3.3.3: IWDG forces HSI on), 46.875 kHz at 48 MHz - which the EVT's
    # "prescaler 32, reload 4000 = 2.7 s" agrees with. IWDG_HSI_DIVIDER says so,
    # and CH32RV_LSI_HZ there is that clock.
    lsi: dict = {}
    for r in read_table(tables, "operating_conditions.csv",
                        ("series", "symbol", "condition", "typ", "unit")):
        if r["symbol"] != "F_LSI" or not r["typ"] or r["condition"]:
            continue
        if r["unit"].lower() != "khz":
            continue
        for s in r["series"].split(";"):
            f = fam_of_series.get(s)
            if f:
                hz = int(float(r["typ"]) * 1e3)
                lsi[f] = max(lsi.get(f, 0), hz)

    # Which families have an independent watchdog at all, and where. Eleven
    # do; CH32M030 does not (its header has no IWDG block), and a wdtEnable()
    # that key-writes into a hole while returning true would be a lie there.
    iwdg: dict = {}
    # And the random number generator: the families that have one (CH32V30x,
    # V40x, H41x), for an entropy source that is not a guess (TLS keys).
    rng: dict = {}
    for r in read_table(tables, "memory_map.csv",
                        ("family", "region", "base_address")):
        if r["region"] == "IWDG" and r["base_address"]:
            iwdg.setdefault(r["family"], set()).add(int(r["base_address"], 16))
        if r["region"] == "RNG" and r["base_address"]:
            rng.setdefault(r["family"], set()).add(int(r["base_address"], 16))

    # Where a software reset is requested. Most families take it in PFIC_CFGR
    # (0x48: key 0xBEEF in the top half, SYSRST in bit 7); CH32M030 and
    # CH32V205 have no CFGR and reset through PFIC_SCTLR's SYSRESET (0xD10,
    # bit 31) only. The CFGR write there lands on nothing, and CH32RV.restart()
    # spun in its loop (measured 2026-11-05 on a CH32M030G8R7: no answer after
    # the flash test's restart). A family with neither register is an error.
    pfic_regs: dict = {}
    for r in read_table(tables, "registers.csv",
                        ("family", "type", "register", "kind")):
        if r["type"] == "PFIC" and r["kind"] == "register":
            pfic_regs.setdefault(r["family"], set()).add(r["register"])

    # AHB prescaler encoding. The two schemes agree on /1 and differ on /2,
    # which is the cheapest question that separates them: 0x10 counts (/2 is
    # field 1) and 0x80 is a power-of-two field. Reading /2 wrong runs the part
    # at twice the clock every timing calculation assumes.
    hpre: dict = {}
    adcpre: set = set()
    for r in read_table(tables, "clock_prescalers.csv",
                        ("family", "field", "divider", "value")):
        if r["field"] == "HPRE" and r["divider"] == "2":
            hpre.setdefault(r["family"], set()).add(int(r["value"]))
        if r["field"] == "ADCPRE":
            adcpre.add(r["family"])

    # Where the ADC clock divider lives. Most families divide HCLK in
    # RCC_CFGR0 ADCPRE; CH32X035 has no such field and divides in the ADC's
    # own CTLR3 CLK_DIV instead. Writing ADCPRE there lands on reserved bits
    # and leaves the ADC at its reset /4 - 12 MHz at 48 MHz against an 8 MHz
    # limit (measured 2026-09-30 through the probe). The core needs to be told
    # which register to write, so a family without ADCPRE but with CLK_DIV
    # gets CH32RV_ADC_CLK_CTLR3=1; one with neither is an error, not a guess.
    adc_ctlr3: set = set()
    for r in read_table(tables, "registers.csv",
                        ("family", "type", "register", "field", "kind")):
        if (r["type"] == "ADC" and r["register"] == "CTLR3"
                and r["field"] == "CLK_DIV" and r["kind"] == "field"):
            adc_ctlr3.add(r["family"])

    # Where AFIO's remap registers sit. Not at one offset everywhere: the
    # CH32V006 family (V002/V004/V005/V006/V007/M007) has EXTICR at 0x08 and
    # PCFR1 at 0x0C, where every other family has PCFR1 at 0x04 (CH32V00XRM
    # AFIO register list). Writing the remap to 0x04 there changes nothing -
    # measured 2026-10-14 on a CH32V006K8U6: USART1 route 3 only reached PC0
    # through 0x0C. A family the table is silent on keeps the core's default.
    #
    # The same table places the first EXTICR word and, on the per-pin-AF
    # families, GPIOA_AFLR (one AFLR/AFHR pair per port from there). The core
    # assumes EXTICR at 0x08 and AFLR at 0x20 for PA..PE; CH32H417 has its AF
    # registers from 0x04 for PA..PF and EXTICR from 0x3C (RM AFIO list).
    #
    # Every offset comes from register_map.csv, one row a register: registers.csv
    # has a kind=register row only for a register without bit definitions, so a
    # PCFR1 whose fields device-data reads (since its header fix of 2026-11-17)
    # has no such row there.
    afio_off: dict = {}
    afio_ports: dict = {}
    for r in read_table(tables, "register_map.csv",
                        ("family", "type", "register", "offset")):
        if r["type"] == "RCC" and r["register"] == "RSTSCKR" and r["offset"]:
            afio_off.setdefault((r["family"], "RSTSCKR"), set()).add(int(r["offset"], 16))
        if r["type"] != "AFIO" or not r["offset"]:
            continue
        reg = r["register"]
        if reg in ("PCFR1", "PCFR2"):
            afio_off.setdefault((r["family"], reg), set()).add(int(r["offset"], 16))
        elif reg in ("EXTICR", "EXTICR1", "EXTICR[0]"):
            afio_off.setdefault((r["family"], "EXTICR"), set()).add(int(r["offset"], 16))
        elif reg == "GPIOA_AFLR":
            afio_off.setdefault((r["family"], "AFLR"), set()).add(int(r["offset"], 16))
        m = re.fullmatch(r"GPIO([A-Z])_AFLR", reg)
        if m:
            afio_ports.setdefault(r["family"], set()).add(m.group(1))

    # Flash wait states: the LATENCY field is two bits on most families, three
    # on CH32M030 and four on CH32V205, and absent where the flash needs no
    # wait states (CH32V20x/V307/V407 never write ACTLR, so the field is left
    # alone rather than written with a 0 that may mean something else).
    # CH32X315 and CH32H417 spell the field FLASH_ACTLR_SCK_CFG and it is a
    # flash-clock divider, not a wait count, so it is deliberately not read
    # here; that divider is a separate, unsupported mechanism.
    latency_mask: dict = {}
    for r in read_table(tables, "clock_symbols.csv",
                        ("family", "symbol", "role", "value")):
        if r["symbol"] == "FLASH_ACTLR_LATENCY" and r["role"] == "mask":
            latency_mask.setdefault(r["family"], set()).add(int(r["value"]))

    # ADC clock ceiling. Hard-coding one number was wrong in both directions:
    # 14 MHz is the CH32V103/V20x/V30x figure, which left CH32X035 running its
    # ADC at 12 MHz against an 8 MHz limit, and needlessly halved it on
    # CH32L103 (48), CH32V205 (64) and CH32X315 (80).
    #
    # Several families give a different ceiling per supply voltage - CH32V003
    # is 6/12/24 MHz at 2.8/3.2/4.5 V and CH32X035 is 6/8 MHz around 3.2 V - and
    # the core cannot know the board's VDD, so the lowest is taken. A slower
    # conversion is a cost; running the ADC out of spec is a wrong reading.
    adc_hz: dict = {}
    # And its floor, the highest of the rows: CH32X035's ADC wants 3 MHz, which HCLK 8 MHz at its smallest
    # divider (/4) cannot give - the conversion never ends (2026-11-13).
    adc_min_hz: dict = {}
    for r in read_table(tables, "operating_conditions.csv",
                        ("series", "symbol", "min", "max", "unit")):
        if r["symbol"] != "f_ADC" or not r["max"] or r["unit"] != "MHz":
            continue
        for s in r["series"].split(";"):
            f = fam_of_series.get(s)
            if f:
                hz = int(float(r["max"]) * 1e6)
                adc_hz[f] = min(adc_hz.get(f, hz), hz)
                if r["min"]:
                    adc_min_hz[f] = max(adc_min_hz.get(f, 0), int(float(r["min"]) * 1e6))

    # Where the debug module's data0/data1 sit in the hart's address space -
    # the two words the debug-output libraries write through (SerialSDI in
    # WCH's framing, SerialDMDATA in ch32fun's). There is no single value: the
    # V2 families put them at 0xE00000F4, most V3 families at 0xE0000340, and
    # V4 (plus V103, which is V3A) at 0xE0000380. SerialSDI used to default to
    # 0x380 and had to be overridden by hand on CH32V003; upstream's
    # debug_data.csv now states it per family, so the board says it instead.
    dm_data0: dict = {}
    for r in read_table(tables, "debug_data.csv",
                        ("family", "dm_data0_addr", "dm_data1_addr")):
        if not r["dm_data0_addr"] or not r["dm_data1_addr"]:
            continue          # CH32H417: no EVT define and the manual does not fix it
        data0 = int(r["dm_data0_addr"], 16)
        data1 = int(r["dm_data1_addr"], 16)
        if data1 != data0 + 4:
            raise SystemExit(f"ERROR: {r['family']}: debug_data.csv puts data1 "
                             f"at {data1:#x}, which is not data0 + 4")
        dm_data0[r["family"]] = data0

    # Port width: the widest pad the parts of this family actually have. Taken
    # from the resolved pad set rather than pinout.csv so it is the same set the
    # pin map is built from - a pad excluded there must not widen the port.
    width: dict = {}
    for part, got in pads.items():
        f = fam_of_part.get(part)
        if f:
            width[f] = max(width.get(f, 0), max(b for _, b in got) + 1)

    facts = {}
    for family in FAMILY:
        if family not in series_of:
            raise SystemExit(f"ERROR: families.csv has no {family}")
        enc = one(family, "the HPRE /2 encoding", set(hpre.get(family, ())))
        if enc not in (0x10, 0x80):
            raise SystemExit(f"ERROR: {family}: HPRE /2 is {enc:#x}, which is "
                             "neither of the two known encodings")
        masks = set(latency_mask.get(family, ()))
        facts[family] = dict(
            hsi_hz=one(family, "the HSI frequency", set(hsi.get(family, ()))),
            hpre_linear=1 if enc == 0x10 else 0,
            port_width=one(family, "the GPIO port width",
                           {width[family]} if family in width else set()),
            latency_mask=one(family, "the flash LATENCY mask", masks) if masks
            else 0,
            adc_max_hz=adc_hz.get(family, 0),
            adc_min_hz=adc_min_hz.get(family, 0),
            adc_clk_ctlr3=(1 if family not in adcpre and family in adc_ctlr3
                           else 0),
            adc_clk_known=family in adcpre or family in adc_ctlr3,
            lsi_hz=lsi.get(family, 0) or (
                one(family, "the HSI frequency", set(hsi.get(family, ())))
                // IWDG_HSI_DIVIDER[family] if family in IWDG_HSI_DIVIDER else 0),
            pfic_reset_sctlr=pfic_reset_sctlr(family, pfic_regs.get(family, set())),
            iwdg_base=one(family, "the IWDG base",
                          set(iwdg[family])) if family in iwdg else 0,
            rng_base=one(family, "the RNG base",
                         set(rng[family])) if family in rng else 0,
            dm_data0=dm_data0.get(family, 0),
            afio_pcfr1=one(family, "the AFIO PCFR1 offset",
                           afio_off[(family, "PCFR1")])
            if (family, "PCFR1") in afio_off else None,
            afio_pcfr2=one(family, "the AFIO PCFR2 offset",
                           afio_off[(family, "PCFR2")])
            if (family, "PCFR2") in afio_off else None,
            afio_exticr=one(family, "the AFIO EXTICR offset",
                            afio_off[(family, "EXTICR")])
            if (family, "EXTICR") in afio_off else None,
            afio_aflr=one(family, "the AFIO GPIOA_AFLR offset",
                          afio_off[(family, "AFLR")])
            if (family, "AFLR") in afio_off else None,
            afio_af_ports=len(afio_ports.get(family, ())),
            # RCC_RSTSCKR (reset flags, LSION): 0x24 but on CH32H417, 0x28.
            rcc_rstsckr=one(family, "the RCC RSTSCKR offset", afio_off[(family, "RSTSCKR")])
            if (family, "RSTSCKR") in afio_off else None,
        )
    return facts


def load_die_macros(tables: pathlib.Path) -> tuple:
    """(series -> default macro, part -> macro) for the families that have die
    variants. The macro is what clock_configs.csv's conditions are written
    against, so it is kept whole here rather than reduced to a suffix."""
    part_series = {r["part_number"]: r["series"]
                   for r in read_table(tables, "parts.csv")}
    by_part, by_series = {}, {}
    for r in read_table(tables, "evt_variants.csv",
                        ("family", "macro", "part_number", "default")):
        if not re.search(r"_D\d\w*$", r["macro"]):
            continue
        by_part[r["part_number"]] = r["macro"]
        if r["default"] == "yes":
            by_series[part_series.get(r["part_number"])] = r["macro"]
    for part, macro in by_part.items():
        by_series.setdefault(part_series.get(part), macro)
    return by_series, by_part


def load_die_variants(tables: pathlib.Path) -> dict:
    """part number -> startup variant, for the parts that need a different one
    from the rest of their series.

    A series is normally one die, so one board is one vector table. CH32V203 is
    not: eleven of its twelve part numbers are CH32V20x_D6 and CH32V203RBT6 is
    CH32V20x_D8, and the two tables stop agreeing at slot 61, where D6 has
    UART4 and D8 has ETH. Building that one part as D6 gives it the wrong
    interrupt numbers, so its menu entry overrides build.vector_variant.

    Which macro a part number carries is evt_variants.csv's answer, read out of
    the EVT device header; the variant *names* are ours, so only the suffix
    crosses over.
    """
    variant_suffix = re.compile(r"_(D\d\w*)$")
    part_series = {r["part_number"]: r["series"]
                   for r in read_table(tables, "parts.csv")}
    suffix_of: dict = {}
    default_of: dict = {}
    for r in read_table(tables, "evt_variants.csv",
                        ("family", "macro", "part_number", "default")):
        m = variant_suffix.search(r["macro"])
        series = part_series.get(r["part_number"])
        if not (m and series):
            continue
        suffix_of[r["part_number"]] = m.group(1).lower()
        if r["default"] == "yes":
            default_of[series] = m.group(1).lower()

    out = {}
    for part, suffix in suffix_of.items():
        series = part_series[part]
        cfg = SERIES_CONFIG.get(series)
        if cfg is None:
            continue
        base, _, own = cfg["vectors"].rpartition("_")
        if not base or suffix == own:
            continue                      # same die as the board it sits on
        out[part] = f"{base}_{suffix}"
    return out


# The compile-time branches EVT's setters carry. Anything not listed makes the
# generator stop rather than guess: picking the wrong branch of a clock setter
# is a part that boots at the wrong speed, or not at all.
COND_DIE = re.compile(r"^(?:ifdef|if defined)\s*\(?\s*(\w+)\s*\)?$")


def _condition_matches(condition: str, die: str | None):
    """(matches, is_else) for one clock_configs row, given the series' die macro."""
    condition = condition.strip()
    if not condition:
        return True, False
    if condition == "else":
        return False, True
    if condition == "if (PLL_Source == HSI)":
        return True, False        # HSI is the source this core uses
    m = COND_DIE.match(condition)
    if m:
        return m.group(1) == die, False
    raise SystemExit(f"ERROR: clock_configs.csv has a condition the generator "
                     f"does not understand: {condition!r}")


def load_clock(tables: pathlib.Path) -> tuple:
    """(configs, symbols, prescalers) in the shapes the resolver below wants."""
    configs = read_table(tables, "clock_configs.csv",
                         ("family", "config", "source", "condition", "domains",
                          "hpre", "fpre", "pll", "flash_latency", "flash_sck_div",
                          "flash_writes", "outside_rcc"))
    symbols: dict = {}
    for r in read_table(tables, "clock_symbols.csv",
                        ("family", "symbol", "role", "address", "value")):
        # A name listed as a mask and also as a poll (CH32H417's RCC_PLLSRC)
        # keeps its mask row: the resolver finds the field a value sits in
        # through the mask rows.
        key = (r["family"], r["symbol"])
        if symbols.get(key, {}).get("role") != "mask":
            symbols[key] = r
    prescalers = {(r["family"], r["field"], r["divider"]): int(r["value"])
                  for r in read_table(tables, "clock_prescalers.csv",
                                      ("family", "field", "divider", "value"))}
    return configs, symbols, prescalers


def load_register_addresses(tables: pathlib.Path) -> dict:
    """(family, "BLOCK->REGISTER") -> address, as clock_configs.csv's
    flash_writes names a register."""
    return {(r["family"], f"{r['block']}->{r['register']}"): int(r["address"], 16)
            for r in read_table(tables, "register_map.csv", ("family", "block", "register", "address"))}


def flash_writes(family: str, configs: list, registers: dict) -> tuple:
    """The FLASH writes a family's clock settings make around the flash clock
    divider (CH32V407: the KEYR / MODEKEYR unlock pairs before SCKMOD, the
    CTLR |= relock after), as ([(addr, value)] before, [(addr, bits)] after).
    Every setting has to make the same writes: SystemInit has one sequence."""
    seen = {r["flash_writes"] for r in configs if r["family"] == family and r["source"] == "HSI"
            and r["flash_writes"]}
    if not seen:
        return [], []
    if len(seen) != 1:
        raise SystemExit(f"ERROR: {family}: clock_configs.csv rows make different flash_writes: {sorted(seen)}")
    before, after = [], []
    for item in filter(None, seen.pop().split(";")):
        name, op, value = (item.partition("|=") if "|=" in item else item.partition("="))
        addr = registers.get((family, name))
        if addr is None:
            raise SystemExit(f"ERROR: {family}: register_map.csv has no {name}")
        if op == "=" and not after:
            before.append((addr, int(value, 0)))
        elif op == "|=":
            after.append((addr, int(value, 0)))
        else:
            raise SystemExit(f"ERROR: {family}: flash_writes {item!r} is a plain write after a |= one")
    return before, after


def _row_hclk(row: dict) -> int:
    """The HCLK a clock_configs.csv row produces: HCLK= (CoreCLK[V3F] on
    CH32H41x) where the setter divides, else SYSCLK= itself."""
    domains = dict(d.split("=", 1) for d in row["domains"].split(";") if "=" in d)
    for key in ("HCLK", "CoreCLK[V3F]", "SYSCLK"):
        if key in domains:
            return int(domains[key])
    return 0


def resolve_clock(family: str, hz: int, die: str | None, hsi_hz: int,
                  configs: list, symbols: dict, prescalers: dict,
                  hclk: int | None = None, source: str = "HSI") -> dict:
    """What SystemInit has to write to run this family's SYSCLK at hz off HSI.

    Returns the numbers, not the symbol names: the same name is a different
    value on different silicon (CH32V307's RCC_PLLMULL18 is 0x003C0000 and
    RCC_PLLMULL18_EXTEN is 0), so resolving here is the only place the die is
    still known.

    The wait states come from the same row, because they belong to the clock
    rather than to the family: CH32V103 wants 0 at 8 MHz and 2 at 72, and
    getting that wrong is a part that cannot fetch its own code.
    """
    # SetSysClockToHSE runs the system clock off the crystal itself and says no
    # SYSCLK=: it is the crystal's frequency.
    osc_hz = FAMILY[family]["hse_hz"] if source == "HSE" else hsi_hz
    want = [r for r in configs
            if r["family"] == family and r["source"] == source
            # An exact match: a substring test took "SYSCLK=80000000" (the
            # 80 MHz PLL setting) for 8 MHz on CH32V205.
            and (r["domains"].split(";")[0] == f"SYSCLK={hz}"
                 or (source == "HSE" and not r["domains"] and hz == osc_hz))]
    # One SYSCLK, several setters: CH32V003's 24 MHz row and its 8 MHz row
    # (HSI over HPRE /3) share SYSCLK=24000000. The HCLK asked for picks the
    # row; an undivided row serves a menu entry that divides it further here
    # (CH32V20x's 120 MHz row for V208's 60 MHz).
    if hclk is not None and len(want) > 1:
        exact = [r for r in want if _row_hclk(r) == hclk]
        want = exact or [r for r in want if _row_hclk(r) == hz]
    if not want and (hz == hsi_hz if source == "HSI" else hz == osc_hz):
        # The reset default: no setter configures it because nothing has to
        # be written. CH32V20x and CH32V30x sit here until raised. The crystal
        # itself as SYSCLK where EVT has no setter for it (CH32H41x: its
        # SetSysClock has none, and HSE is a SYSCLK source all the same, RM
        # 3.3.5.1) is the same: SW = HSE and nothing else.
        direct = dict(sysclk=hz, hclk=hz, pll_mask=0, pll_value=0, exten_addr=0,
                      exten_bits=0, latency=None, config=None)
        h41x = FAMILY[family].get("h41x_clock")
        if h41x:
            # FPRE at /1 (the reset value): written and checked all the same,
            # so the V3F's clock is this setting's whatever ran before.
            fpre = symbols.get((family, h41x["fpre_mask"]))
            if fpre is None or (family, "FPRE", "1") not in prescalers:
                raise SystemExit(f"ERROR: {family}: no {h41x['fpre_mask']} or FPRE /1 in the tables")
            direct["h41x"] = dict(fpre_mask=int(fpre["value"]), fpre_value=prescalers[(family, "FPRE", "1")],
                                  fpre_div=1)
        return direct
    if not want and source == "HSE":
        raise SystemExit(f"ERROR: {family}: ch32-device-data lists no HSE clock "
                         f"configuration for SYSCLK={hz}")
    if not want:
        raise SystemExit(f"ERROR: {family}: ch32-device-data lists no HSI clock "
                         f"configuration for SYSCLK={hz}")
    chosen = [r for r in want if _condition_matches(r["condition"], die)[0]]
    if not chosen:
        chosen = [r for r in want if _condition_matches(r["condition"], die)[1]]
    if len(chosen) != 1:
        raise SystemExit(f"ERROR: {family}: {len(chosen)} clock configurations "
                         f"match SYSCLK={hz} for die {die}: "
                         f"{[r['config'] for r in chosen]}")
    row = chosen[0]

    # SYSCLK= is the real system clock; where the setter's HPRE is not /1 the
    # row also gives HCLK= (CoreCLK[V3F] on CH32H41x), as clock_configs.csv
    # has it from ch32-device-data 51660a0. Before that revision the M030,
    # X035, V003 and V006 setters' own number (the HCLK) was written as
    # SYSCLK=, and reading it as such put the fixed HSI x 18 = 144 MHz PLL on
    # the CH32M030 undivided (the part's maximum is 72 MHz: an illegal-
    # instruction trap in SystemInit's SWS wait, G8R7 on the bench
    # 2026-10-22). A row that divides without saying what it divides to is
    # refused rather than guessed.
    domains = dict(d.split("=", 1) for d in row["domains"].split(";") if "=" in d) or {"SYSCLK": str(osc_hz)}
    true_sysclk = int(domains["SYSCLK"])
    row_hpre = int(row["hpre"] or 1)
    if "HCLK" in domains:
        hclk = int(domains["HCLK"])
    elif "CoreCLK[V3F]" in domains:
        hclk = int(domains["CoreCLK[V3F]"])
    elif row_hpre == 1:
        hclk = true_sysclk
    else:
        raise SystemExit(f"ERROR: {family}: {row['config']} has hpre {row_hpre} but no HCLK= "
                         "in its domains; the tables are older than ch32-device-data 51660a0")
    if not row["pll"] and true_sysclk != osc_hz:
        raise SystemExit(f"ERROR: {family}: {row['config']} has no PLL but SYSCLK={true_sysclk} "
                         f"is not the oscillator ({osc_hz})")
    if row["pll"] and (FAMILY[family].get("sequenced_clock")
                       or (source == "HSE" and FAMILY[family].get("hse_sequenced"))):
        # The setter's steps do the whole switch (gen_clock_init emits them as
        # CH32RV_CLOCK_SEQUENCE() under this number). The core is clocked by
        # CoreCLK, the buses by HCLK, and this core has one F_CPU for both.
        core = int(domains.get("CoreCLK", hclk))
        if core != hclk:
            raise SystemExit(f"ERROR: {family}: {row['config']} runs the core at {core} Hz and HCLK at "
                             f"{hclk} Hz; this core needs them equal")
        # The fields of the row's PLL names that sit in CFGR0, for
        # ch32rv_clock_is_ours() only: a WCH-LinkE attach leaves SW on the PLL
        # with another PLLDIV (CFGR0 0x0006000a on X315, 120 MHz), and without
        # them that read as ours (2026-10-28, X315MCU6: millis() at half speed).
        cfgr0 = 0x40021004
        masks = sorted((s for (f, s), r in symbols.items() if f == family and r["role"] == "mask"
                        and int(r["address"], 16) == cfgr0), key=len, reverse=True)
        mask = value = 0
        for name in filter(None, row["pll"].split(";")):
            sym = symbols.get((family, name.removesuffix("=0")))
            if sym is None or int(sym["address"], 16) != cfgr0:
                continue
            owner = next((m for m in masks if name.startswith(m)), None)
            if owner is None:
                raise SystemExit(f"ERROR: {family}: no mask symbol owns {name}")
            mask |= int(symbols[(family, owner)]["value"])
            if not name.endswith("=0"):
                value |= int(sym["value"])
        return dict(sysclk=true_sysclk, hclk=hclk, pll_mask=mask, pll_value=value, exten_addr=0, exten_bits=0,
                    latency=None, config=row["config"],
                    sequence=sequenced_configs(family, configs, source).index(row["config"]) + 1)

    # The value is the OR of the named constants; the mask to clear first is
    # the OR of the fields they sit in, found by longest-prefix against the
    # family's own mask symbols. Clearing a fixed 0x003F0000 would be wrong on
    # CH32V205 (five-bit multiplier), CH32V407 (different position) and
    # CH32V307 (PLL2MUL and PLL3MUL share the register).
    fields = sorted((s for (f, s), r in symbols.items()
                     if f == family and r["role"] == "mask"),
                    key=len, reverse=True)
    value = mask = 0
    h41x = FAMILY[family].get("h41x_clock")
    v4x7 = FAMILY[family].get("v4x7_clock")
    names = list(filter(None, row["pll"].split(";")))
    # CH32H41x's SYSPLL switch is a sequence of its own (SystemInit, after the
    # PLL locks), not part of the PLL word: the row names it, and it is
    # checked to be there rather than written with the rest.
    sequenced = ({h41x["syspll_sel"] + "=0", h41x["syspll_gate"]} if h41x
                 else {v4x7["syspll_gate"]} if v4x7 else set())
    if sequenced - set(names):
        raise SystemExit(f"ERROR: {family}: {row['config']} lacks {sorted(sequenced - set(names))}")
    pll_addrs = set()
    # CH32V407: the SYSPLL source and divider sit in CFGR2, written after the
    # PLL locks; they are kept apart from the PLL word.
    syspll_addr = int(symbols[(family, v4x7["syspll_src"])]["address"], 16) if v4x7 else None
    syspll_mask = syspll_value = 0
    syspll_src_value = None
    for name in names:
        if name in sequenced:
            continue
        if v4x7 and (family, name) in symbols and int(symbols[(family, name)]["address"], 16) == syspll_addr:
            sym = symbols[(family, name)]
            # RCC_SYSPLLSRC is listed as the poll mask only; it is the field all the same.
            owner = (v4x7["syspll_src"] if name.startswith(v4x7["syspll_src"] + "_")
                     else next((f for f in fields if name.startswith(f)), None))
            if owner is None:
                raise SystemExit(f"ERROR: {family}: no mask symbol owns {name}")
            syspll_value |= int(sym["value"])
            syspll_mask |= int(symbols[(family, owner)]["value"])
            if name.startswith(v4x7["syspll_src"] + "_"):
                syspll_src_value = int(sym["value"])
            continue
        # NAME=0: clear the field and write nothing into it.
        name, clear_only = (name[:-2], True) if name.endswith("=0") else (name, False)
        sym = symbols.get((family, name))
        if sym is None:
            raise SystemExit(f"ERROR: {family}: clock_symbols.csv does not "
                             f"resolve {name}")
        if not clear_only:
            value |= int(sym["value"])
        pll_addrs.add(int(sym["address"], 16))
        owner = next((f for f in fields if name.startswith(f)), None)
        if owner is None:
            raise SystemExit(f"ERROR: {family}: no mask symbol owns {name}")
        mask |= int(symbols[(family, owner)]["value"])

    exten_addr = exten_bits = 0
    for name in row["outside_rcc"].split():
        if "->" in name:
            continue                       # the register, named by its bits below
        sym = symbols.get((family, name))
        if sym is None:
            raise SystemExit(f"ERROR: {family}: clock_symbols.csv does not "
                             f"resolve {name}")
        addr = int(sym["address"], 16)
        if exten_addr and exten_addr != addr:
            raise SystemExit(f"ERROR: {family}: outside_rcc spans two registers")
        exten_addr, exten_bits = addr, exten_bits | int(sym["value"])

    # CH32H41x: the PLL lives in RCC_PLLCFGR rather than CFGR0, is switched in
    # by SYSPLL_SEL / SYSPLL_GATE there, and the core this sketch runs on (the
    # V3F) is clocked by FPRE, not HPRE. One register for the whole PLL word,
    # or SystemInit's single masked write would be wrong.
    h41x_defs = None
    if h41x:
        if len(pll_addrs) != 1:
            raise SystemExit(f"ERROR: {family}: PLL fields span {sorted(map(hex, pll_addrs))}")

        def sym(name, role):
            # One row per name survives load_clock; where a name has several
            # roles (mask / value / poll) they carry the same bits.
            r = symbols.get((family, name))
            if r is None:
                raise SystemExit(f"ERROR: {family}: clock_symbols.csv does not resolve {name} ({role})")
            return int(r["value"]), int(r["address"], 16)

        fpre_div = row["fpre"]
        if (family, "FPRE", fpre_div) not in prescalers:
            raise SystemExit(f"ERROR: {family}: clock_prescalers.csv has no FPRE /{fpre_div}")
        fpre_mask, _ = sym(h41x["fpre_mask"], "mask")
        fpre_value = prescalers[(family, "FPRE", fpre_div)]
        sel_mask, _ = sym(h41x["syspll_sel"], "mask")
        gate, _ = sym(h41x["syspll_gate"], "value")
        actlr_mask, actlr_addr = sym(h41x["actlr_mask"], "mask")
        actlr_value, _ = sym(h41x["actlr"].format(row["flash_sck_div"]), "value")
        h41x_defs = dict(pll_addr=pll_addrs.pop(), fpre_mask=fpre_mask, fpre_value=fpre_value,
                         fpre_div=int(fpre_div), syspll_sel_mask=sel_mask, syspll_gate=gate,
                         actlr_addr=actlr_addr, actlr_mask=actlr_mask, actlr_value=actlr_value)

    v4x7_defs = None
    if v4x7 and row["pll"]:
        if syspll_src_value is None:
            raise SystemExit(f"ERROR: {family}: {row['config']} names no {v4x7['syspll_src']}_* source")
        if len(pll_addrs) != 1:
            raise SystemExit(f"ERROR: {family}: PLL fields span {sorted(map(hex, pll_addrs))}")
        src = symbols[(family, v4x7["syspll_src"])]
        gate = symbols[(family, v4x7["syspll_gate"])]
        sck_mask = symbols.get((family, v4x7["sck_mask"]))
        sck = symbols.get((family, v4x7["sck"].format(row["flash_sck_div"])))
        if sck_mask is None or sck is None:
            raise SystemExit(f"ERROR: {family}: clock_symbols.csv does not resolve the flash clock divider "
                             f"/{row['flash_sck_div']}")
        v4x7_defs = dict(syspll_addr=syspll_addr, syspll_mask=syspll_mask, syspll_value=syspll_value,
                         syspll_poll_mask=int(src["value"]), syspll_poll_value=syspll_src_value,
                         syspll_gate=int(gate["value"]),
                         actlr_addr=int(sck_mask["address"], 16), actlr_mask=int(sck_mask["value"]),
                         actlr_value=int(sck["value"]))

    return dict(sysclk=true_sysclk, hclk=hclk, pll_mask=mask, pll_value=value,
                exten_addr=exten_addr, exten_bits=exten_bits,
                latency=int(row["flash_latency"]) if row["flash_latency"]
                else None,
                config=row["config"] if row["pll"] else None,
                h41x=h41x_defs, v4x7=v4x7_defs)


# EVT's SystemInit starts by putting RCC back to a known state, and that turns
# out to be load-bearing rather than tidy: PLLSRC and PLLMULL are read-only
# while PLLON is set, so a PLL left running by whatever ran before silently
# swallows the new configuration. Measured on CH32V103, where a leftover
# HSE x9 survived a reflash and the core's own PLL write did nothing.
#
# The steps are family-specific (CH32V103 clears CFGR0 with 0xf8ff0000 and
# CH32V20x with 0xf0ff0000; CH32X035 needs three and CH32X315 sixteen), so
# they are generated rather than written out once.
CLOCK_INIT_ACTIONS = ("set", "clear", "write", "poll")


def sequenced_configs(family: str, configs: list, source: str = "HSI") -> list:
    """The settings with a PLL off one oscillator, of a sequenced_clock family
    (HSI) or an hse_sequenced one (HSE), in a fixed order: CH32RV_CLOCK_SEQ
    (CH32RV_CLOCK_HSE_SEQ) is the position in this list plus one."""
    return sorted(r["config"] for r in configs
                  if r["family"] == family and r["source"] == source and r["pll"])


def load_clock_init(tables: pathlib.Path) -> tuple:
    """(family -> the SystemInit steps, (family, function) -> every
    function's steps), in order."""
    out: dict = {}
    functions: dict = {}
    for r in read_table(tables, "clock_init.csv",
                        ("family", "function", "step", "action", "address",
                         "value", "condition")):
        functions.setdefault((r["family"], r["function"]), []).append(r)
        if r["function"] == "SystemInit":
            out.setdefault(r["family"], []).append(r)
    for steps in list(out.values()) + list(functions.values()):
        steps.sort(key=lambda r: int(r["step"]))
    return out, functions


def _clock_steps(family: str, steps: list, symbols: dict) -> tuple:
    """clock_init.csv steps as macro lines, and the ones left out."""
    out, skipped = [], []
    for r in steps:
        action, value = r["action"], r["value"]
        if action not in CLOCK_INIT_ACTIONS:
            # SystemInit's HSI calibration load on CH32V003, a trim call in
            # some setters. The field it writes is not in clock_symbols.csv,
            # so it cannot be emitted; leaving it out matches what the core
            # did before.
            skipped.append(f"step {r['step']} ({action})")
            continue
        addr, v = int(r["address"], 16), int(value)
        reg = f"CH32RV_REG32({addr:#010x}u)"
        if action == "set":
            out.append(f"    {reg} |= {v:#010x}u; \\")
        elif action == "clear":
            out.append(f"    {reg} &= {v:#010x}u; \\")
        elif action == "write":
            out.append(f"    {reg} = {v:#010x}u; \\")
        else:                                   # poll: wait while the condition holds
            cond = r["condition"].strip()
            op = "==" if cond.startswith("==") else "!="
            want = cond[2:].strip() if cond[:2] in ("==", "!=") else cond
            if want.startswith("0x") or want.isdigit():
                target = int(want, 0)
            else:
                sym = symbols.get((family, want))
                if sym is not None:
                    target = int(sym["value"])
                elif op == "!=" and v and not (v & (v - 1)):
                    # A one-bit mask leaves one reading: wait for that bit to
                    # be set. CH32X315 polls "!= RCC_HSIRDY" with mask 0x2 and
                    # clock_symbols.csv does not carry RCC_HSIRDY, so the mask
                    # is the only thing that says which bit - and for a ready
                    # flag the target cannot be anything else.
                    target = v
                    print(f"NOTE: {family}: clock_init.csv polls for {want}, "
                          f"which clock_symbols.csv does not resolve; the "
                          f"one-bit mask {v:#x} fixes the target",
                          file=sys.stderr)
                else:
                    raise SystemExit(f"ERROR: {family}: clock_init.csv polls "
                                     f"for {want} against mask {v:#x}, and "
                                     f"clock_symbols.csv does not resolve it")
            out.append(f"    while (({reg} & {v:#010x}u) {op} {target:#010x}u) {{}} \\")
    return out, skipped


def gen_clock_init(family: str, steps: list, symbols: dict, flash: tuple = ([], []),
                   sequences: list = ()) -> str:
    """The reset sequence for one family, as a macro SystemInit expands, and
    the FLASH writes around the flash clock divider where the family makes
    them (CH32RV_CLOCK_FLASH_UNLOCK / _RELOCK). For a sequenced_clock family,
    each setter's steps too, as CH32RV_CLOCK_SEQUENCE() under the
    CH32RV_CLOCK_SEQ number the CPU Clock entry passes."""
    out = [
        "/* DO NOT EDIT - machine generated by tools/generate/generate.py",
        f" * {SOURCE_LINE}",
        " *",
        f" * {family}: what EVT's SystemInit writes before configuring the",
        " * clock. Order matters, and so does doing it at all - PLLSRC and",
        " * PLLMULL cannot be changed while PLLON is set, so a PLL left running",
        " * by a previous program would otherwise keep its configuration.",
        " */",
        "#pragma once",
        "",
        "#define CH32RV_CLOCK_INIT_RESET() do { \\",
    ]
    lines, skipped = _clock_steps(family, steps, symbols)
    out += lines
    out.append("} while (0)")
    before, after = flash
    if before or after:
        out += ["", "/* Around the flash clock divider (SCKMOD): the keys first, the relock after. */",
                "#define CH32RV_CLOCK_FLASH_UNLOCK() do { \\"]
        out += [f"    CH32RV_REG32({a:#010x}u) = {v:#010x}u; \\" for a, v in before]
        out += ["} while (0)", "#define CH32RV_CLOCK_FLASH_RELOCK() do { \\"]
        out += [f"    CH32RV_REG32({a:#010x}u) |= {v:#010x}u; \\" for a, v in after]
        out.append("} while (0)")
    for number, name, fsteps, macro in sequences:
        lines, fskipped = _clock_steps(family, fsteps, symbols)
        if fskipped:
            raise SystemExit(f"ERROR: {family}: {name}: clock_init step(s) the generator cannot "
                             f"emit: {', '.join(fskipped)}")
        hse = macro == "HSE_"
        out += ["", f"/* {name}, in EVT's order: from HSI with the reset above done"
                + ("; HSE is on and ready (SystemInit started it). */" if hse else ". */"),
                f"#if CH32RV_CLOCK_{macro}SEQ == {number}",
                f"#define CH32RV_CLOCK_{macro}SEQUENCE() do {{ \\"] + lines + ["} while (0)", "#endif"]
    if skipped:
        # index 7 is the closing */, so the note has to go before it
        out.insert(7, f" * NOT emitted because the generator cannot represent it: {', '.join(skipped)}.")
        print(f"WARNING: {family}: clock_init step(s) not emitted: "
              f"{', '.join(skipped)}", file=sys.stderr)
    return "\n".join(out) + "\n"


def check_family_facts(tables: pathlib.Path, facts: dict) -> list:
    """Values we still write by hand, against what the tables say. Returns
    complaints rather than raising, so one run reports all of them."""
    bad = []

    # The EVT header picks its register set and its vector table with the same
    # macro, so evt_variants.csv decides which startup variant a series needs.
    # The variant *names* are ours, so this compares rather than derives: the
    # suffix after the last underscore has to be the macro's own suffix.
    # evt_variants.csv holds two kinds of macro: die variants (CH32V20x_D8W)
    # and plain device selectors (CH32V002). Only the first kind picks a
    # startup file, and WCH spells those as a D followed by a digit.
    variant_suffix = re.compile(r"_(D\d\w*)$")
    part_series = {r["part_number"]: r["series"]
                   for r in read_table(tables, "parts.csv")}
    by_series: dict = {}
    for r in read_table(tables, "evt_variants.csv",
                        ("family", "macro", "part_number", "default")):
        m = variant_suffix.search(r["macro"])
        s = part_series.get(r["part_number"])
        if m and s:
            by_series.setdefault(s, {}).setdefault(
                (m.group(1).lower(), r["default"] == "yes"), []
            ).append(r["part_number"])
    for series, cfg in sorted(SERIES_CONFIG.items()):
        found = by_series.get(series)
        if not found:
            continue                      # no die variants in this family
        # The header's uncommented macro is what a part gets unless told
        # otherwise, so that is the one a whole-series board has to match.
        default = [k for k in found if k[1]] or list(found)
        suffix = sorted(default)[0][0]
        got = cfg["vectors"].rsplit("_", 1)
        if len(got) != 2 or got[1] != suffix:
            bad.append(f"{series}: vectors={cfg['vectors']!r} but "
                       f"evt_variants.csv says the part numbers are {suffix.upper()}")
        # SKUs on a different die variant are not a problem here: gen_board
        # gives them their own build.vector_variant (load_die_variants).

    # Flash latency at the clock we boot at. Only checkable where EVT ships a
    # setter for exactly that frequency off HSI; most families reach their
    # default by not configuring anything, so there is nothing to compare to.
    # An ADC with no ceiling would be clocked by a guess.
    for family in FAMILY:
        if not facts[family]["adc_max_hz"]:
            bad.append(f"{family}: operating_conditions.csv gives no f_ADC")
        if not facts[family]["adc_clk_known"]:
            bad.append(f"{family}: neither clock_prescalers.csv (ADCPRE) nor "
                       "registers.csv (ADC CTLR3 CLK_DIV) says where the "
                       "ADC clock divider is")

    # A wait-state count that does not fit its field would be silently
    # truncated, which is the failure that only shows up at speed.
    for family, fam in FAMILY.items():
        mask = facts[family]["latency_mask"]
        if fam["flash_latency"] & ~mask:
            bad.append(f"{family}: flash_latency={fam['flash_latency']} does not "
                       f"fit FLASH_ACTLR_LATENCY (mask {mask:#x})")

    configs = read_table(tables, "clock_configs.csv")
    for family, fam in FAMILY.items():
        hz = int(fam["f_cpu"].rstrip("L"))
        want = {r["flash_latency"] for r in configs
                if r["family"] == family and r["source"] == "HSI"
                and not r["pll"] and _row_hclk(r) == hz
                and r["flash_latency"]}
        if want and want != {str(fam["flash_latency"])}:
            bad.append(f"{family}: flash_latency={fam['flash_latency']} but the "
                       f"{hz // 1000000} MHz HSI configs say {sorted(want)}")
    return bad


def pad_name(port: str, bit: int) -> str:
    return f"P{port}{bit}"


# Normalize the USART signal spellings used by device-data:
# V003 says UTX/URX, M030 says UART_TX/UART_RX, X033/X035 say TX1/RX1,
# everyone else says USART1_TX/USART1_RX. Map them onto (index, "TX"|"RX").
UART_SIGNAL_RE = [
    (re.compile(r"^USART(\d+)_(TX|RX)$"), lambda m: (int(m.group(1)), m.group(2))),
    (re.compile(r"^UART(\d+)_(TX|RX)$"),  lambda m: (int(m.group(1)), m.group(2))),
    (re.compile(r"^(TX|RX)(\d+)$"),       lambda m: (int(m.group(2)), m.group(1))),
    (re.compile(r"^U(TX|RX)$"),            lambda m: (1, m.group(1))),
    (re.compile(r"^UART_(TX|RX)$"),        lambda m: (1, m.group(1))),
]
# The flow-control pads (setPins()' CTS / RTS, setHwFlowCtrlMode()) and the
# synchronous clock (CK, UsartSPI's SCK), in the same spellings. They are not
# route roles: a route is chosen by TX / RX, and CTS / RTS / CK are looked up
# on the route that was (remap families: the same field value moves them;
# per-pin families: each pad has its own function number). One table per
# role, so a USART whose RTS is bonded and CTS is not still gets RTS - and the
# RS485 DE pin, which any GPIO can be, needs neither.
UART_FLOW_SIGNAL_RE = [
    (re.compile(r"^US?ART(\d+)_(CTS|RTS|CK)$"), lambda m: (int(m.group(1)), m.group(2))),
    (re.compile(r"^(CTS|RTS|CK)(\d+)$"),        lambda m: (int(m.group(2)), m.group(1))),
    (re.compile(r"^U(CTS|RTS|CK)$"),             lambda m: (1, m.group(1))),
    (re.compile(r"^UART_(CTS|RTS|CK)$"),         lambda m: (1, m.group(1))),
]
# Route preference: the first one present wins. Families that expose no
# "default" route (V205/X305/X315) only carry af-N alternate-function numbers.
# USART instances the core can drive (ch32rv_registers.h names their bases).
# 6..10 are V205's USART6..8, V30x's UART6..8 and V407 / V467's USART6..10;
# their clock-enable bits come from device-data like the others.
SERIAL_BASES = {n: f"CH32RV_USART{n}_BASE" for n in range(1, 11)}
# Every remap the tables name is loaded: a later one is only ranked after the
# earlier ones for the default, but it must exist for setRoute() and the FIX
# menu - V003's USART1 has four routes, and CH32V407KEU6's USART3 exists only
# on remap-2 (PA13/PA14, the SWD pins: never a default, still selectable).
ALL_REMAPS = tuple(f"remap-{i}" for i in range(1, 10))
# The af-N families (V205, X305, X315) select a function per pin: AFIO's
# GPIOx_AFLR / AFHR hold one 4-bit number per pad, and route af-N in
# device-data is "these pads, each set to function N" (checked against the
# EVT's GPIO_PinAFConfig calls: V205 USART2 PA2 / PA3 is af-2 and AF2). Every
# number is loaded so setPins() and the FIX menu can reach all of them; the
# ones the *_ROUTE_ORDER tuples name first still rank first for a default.
ALL_AFS = tuple(f"af-{i}" for i in range(16))
PER_PIN_AF_SERIES = {"CH32V205", "CH32X305", "CH32X315", "CH32H415", "CH32H416", "CH32H417"}
UART_ROUTE_ORDER = ("default", "main", "af-1", "af-2", "remap-1") + ALL_REMAPS[1:]
UART_ROUTE_ORDER += tuple(a for a in ALL_AFS if a not in UART_ROUTE_ORDER)

# I2C signal naming is not normalized either: V003/X033/X035 say bare SCL/SDA,
# M030/V002/V006/V407 say I2C_SCL/I2C_SDA, everyone else says I2C1_SCL. The
# single-instance families all mean instance 1. SMBA is not a role the core
# uses, so it is not matched at all.
I2C_SIGNAL_RE = [
    (re.compile(r"^I2C(\d+)_(SCL|SDA)$"), lambda m: (int(m.group(1)), m.group(2))),
    (re.compile(r"^I2C_(SCL|SDA)$"),      lambda m: (1, m.group(1))),
    (re.compile(r"^(SCL|SDA)$"),          lambda m: (1, m.group(1))),
]
# Only the instances the register map covers. Both sit on APB1; families with
# one I2C simply have no I2C2 pins in device-data, so nothing is emitted.
I2C_BASES = {1: "CH32RV_I2C1_BASE", 2: "CH32RV_I2C2_BASE"}
# X033/X035 reach remap-5, and the af-N families (V205/X305/X315) carry only
# alternate-function numbers - listed so the chooser can see them and say so.
I2C_ROUTE_ORDER = ("default", "main", "af-3", "af-7") + ALL_REMAPS
I2C_ROUTE_ORDER += tuple(a for a in ALL_AFS if a not in I2C_ROUTE_ORDER)

# SPI, same three spellings. NSS is deliberately not a role: Arduino drives
# chip select as an ordinary GPIO, so requiring the peripheral's own NSS pad
# would throw away routes that are perfectly usable.
# NSS is matched so that PIN_SPI_SS can be named, but it is deliberately not
# one of the roles a route is chosen by: Arduino drives chip select as an
# ordinary GPIO, and requiring the peripheral's NSS pad would throw away routes
# that are perfectly usable. X315 spells it SCS.
SPI_SIGNAL_RE = [
    (re.compile(r"^SPI(\d+)_(SCK|MISO|MOSI|NSS)$"), lambda m: (int(m.group(1)), m.group(2))),
    (re.compile(r"^SPI(\d+)_SCS$"),                 lambda m: (int(m.group(1)), "NSS")),
    (re.compile(r"^SPI_(SCK|MISO|MOSI|NSS)$"),       lambda m: (1, m.group(1))),
    (re.compile(r"^(SCK|MISO|MOSI|NSS)$"),           lambda m: (1, m.group(1))),
]
SPI_BASES = {1: "CH32RV_SPI1_BASE", 2: "CH32RV_SPI2_BASE", 3: "CH32RV_SPI3_BASE"}

# The op-amps' pads (CH32RVOpamp): unit, role (P / N / OUT) and the index a
# selection field gives it, from the families' spellings: OPA1_CH0P / _CH0N /
# _OUT0 (V20x, V30x), OPA1_P0 / _N0 / _OUT0 (H41x), OPA1_CHP0 / _CHN0 / _OUT1
# (V205), OPA_P0 / _N0 / _OUT0 (V00x, V407, L103's _O0), OPP0 / OPN0 / OPO (V003).
OPA_SIGNAL_RE = [
    (re.compile(r"^OPA(\d)_CH(\d)([PN])$"), lambda m: (int(m.group(1)), m.group(3), int(m.group(2)))),
    (re.compile(r"^OPA(\d)_CH([PN])(\d)$"), lambda m: (int(m.group(1)), m.group(2), int(m.group(3)))),
    (re.compile(r"^OPA(\d)_([PN])(\d)$"), lambda m: (int(m.group(1)), m.group(2), int(m.group(3)))),
    (re.compile(r"^OPA(\d)_OUT(\d)$"), lambda m: (int(m.group(1)), "O", int(m.group(2)))),
    (re.compile(r"^OPA_([PN])(\d)$"), lambda m: (1, m.group(1), int(m.group(2)))),
    (re.compile(r"^OPA_(?:OUT|O)(\d)$"), lambda m: (1, "O", int(m.group(1)))),
    (re.compile(r"^OP([PN])(\d)$"), lambda m: (1, m.group(1), int(m.group(2)))),
    (re.compile(r"^OPO$"), lambda m: (1, "O", 0)),
    (re.compile(r"^O(\d)([PN])(\d)$"), lambda m: (int(m.group(1)), m.group(2), int(m.group(3)))),
    (re.compile(r"^O(\d)O(\d)$"), lambda m: (int(m.group(1)), "O", int(m.group(2)))),
]
# family -> [(slave, itr, master)] (index/timer_itr.csv; a master that is no timer - USB, ETH - left out).
TIMER_ITR: dict = {}


def load_timer_itr(tables: pathlib.Path) -> dict:
    out: dict = {}
    for r in read_table(tables, "timer_itr.csv", ("family", "slave", "itr", "master")):
        for master in r["master"].split(";"):
            s, m = re.fullmatch(r"TIM(\d+)", r["slave"]), re.fullmatch(r"TIM(\d+)", master.strip())
            if s and m:
                out.setdefault(r["family"], []).append((int(s.group(1)), int(r["itr"]), int(m.group(1))))
    return out


# The op-amps' and comparators' register layouts, by series (from the reference manuals): the initializers of
# CH32RVOpamp's / CH32RVComparator's Layout, so the libraries name no family.
OPA_LAYOUT_CSV = pathlib.Path(__file__).parent / "opa" / "opa_layout.csv"
CMP_LAYOUT_CSV = pathlib.Path(__file__).parent / "opa" / "cmp_layout.csv"
OPA_LAYOUT_FIELDS = ("reg u", "step", "key u", "at", "shift", "units", "mode", "psel", "nsel", "fb", "gain",
                     "gain_code", ("min_gain1", "min_gain2", "min_gain3"), "mask u")
CMP_LAYOUT_FIELDS = ("reg u", "key u", "status u", "at", "shift", "units", "mode", "nsel", "psel", "out_none", "opa",
                     "ref", ("hyst1", "hyst2", "hyst3"), "mask u", "en_bit", "hyst_bit", "hyst_at", "hyst_high1",
                     "hyst_high2", "vref_at", "wake_at", "wake_by")
# Where each comparator's output can go inside the chip (the reference manuals' MODE values), by series:
# CH32RVComparator.setOutputTarget()'s table.
CMP_TARGETS_CSV = pathlib.Path(__file__).parent / "opa" / "cmp_targets.csv"


def cmp_targets(series: str) -> list:
    """[(unit, timer, channel, value)]: timer 0x81 / 0x82 LPTIM1 / 2, channel 0 the timer's break input."""
    with open(CMP_TARGETS_CSV, newline="", encoding="utf-8") as f:
        return [(int(r["unit"]), int(r["timer"]), int(r["channel"]), int(r["value"]))
                for r in csv.DictReader(f) if r["series"] == series]


def opa_layout(path: pathlib.Path, series: str, fields: tuple) -> str | None:
    """The series' row as a C initializer: an empty cell is 0xFF (no such field), "u" columns unsigned."""
    with open(path, newline="", encoding="utf-8") as f:
        row = next((r for r in csv.DictReader(f) if r["series"] == series), None)
    if row is None:
        return None

    def cell(name):
        name, _, unsigned = name.partition(" ")
        v = row[name].strip()
        return (v or "0xFF") + ("u" if unsigned and v else "")
    parts = ["{ " + ", ".join(cell(n) for n in f) + " }" if isinstance(f, tuple) else cell(f) for f in fields]
    return "{ " + ", ".join(parts) + " }"


# The op-amps' and comparators' selection values, from device-data (index/opa_cmp_selects.csv, read from the
# reference manuals, measured where they disagree): family -> [(block "OPA" / "CMP", unit, role "P" / "N" / "O",
# value, (port, bit))]. A field's unit is its number (PSEL2: 2; none: 1); a register is a comparator's where
# opa_cmp_registers.csv says so (L103 / X035 / V00x keep theirs in OPA_CTLR2) or it names CMP.
OPA_CMP_SELECTS: dict = {}


def load_opa_cmp_selects(tables: pathlib.Path) -> dict:
    blocks = {}
    for r in read_table(tables, "opa_cmp_registers.csv", ("family", "register", "unit")):
        blocks[(r["family"], r["register"])] = r["unit"]
    out: dict = {}
    for r in read_table(tables, "opa_cmp_selects.csv", ("family", "register", "field", "value", "target")):
        m = re.fullmatch(r"(PSEL|NSEL|MODE)(\d?)", r["field"])
        if not m:
            continue
        reg = r["register"]
        block = blocks.get((r["family"], reg)) or blocks.get((r["family"], reg.removeprefix("OPA_"))) \
            or ("CMP" if "CMP" in reg else "OPA" if reg.startswith("OPA") else None)
        if block not in ("OPA", "CMP"):
            continue
        role = {"PSEL": "P", "NSEL": "N", "MODE": "O"}[m.group(1)]
        rm = re.search(r"CMP(\d)", reg)                  # M030's CMP3_CFGR: the register names the unit
        unit = int(m.group(2) or (rm.group(1) if rm else 1))
        for target in r["target"].split(";"):
            pm = re.fullmatch(r"P([A-K])(\d{1,2})", target.strip())
            if pm:
                out.setdefault(r["family"], []).append(
                    (block, unit, role, int(r["value"]), (pm.group(1), int(pm.group(2)))))
    return out


# part -> {(port, bit): the pad's AF as a comparator's output (0: none named)} over the pads device-data gives
# a comparator: which parts have one, and the output's AF on the per-pin AF families (V205, H41x).
CMP_PADS: dict = {}


def load_cmp_pads(tables: pathlib.Path) -> dict:
    out: dict = {}
    _, functions = load_pin_functions(tables)
    for r in functions:
        if not re.fullmatch(r"CMP\d?", r["peripheral"]) or not r["port"]:
            continue
        pads = out.setdefault(r["part_number"], {})
        af = int(r["af"]) if r.get("af", "").isdigit() and r["role"].startswith("OUT") else 0
        key = (r["port"], int(r["gpio"]))
        pads[key] = max(pads.get(key, 0), af)
    return out


# part -> {(unit, role, index): (port, bit)} (main(); gen_pins reads it).
OPA_PINS: dict = {}


# The USB PD CC pads: each one's PORT_CCx register (its Rd, the ~5.1 kOhm pull-down the chips switch on at
# reset, CCx_PD bit 1) and the USBPD block's clock. part -> [((port, bit), address, width, clock address, mask)].
USBPD_CC: dict = {}
# PIOC (the RISC8B I/O processor, CH32RVPioc): part -> {(role 0 IO0 / 1 IO1, (port, bit), value)}, the value the AF
# number (per-pin families) or the remap field's (X035); family -> (SFR base, IRQ number).
PIOC_PADS: dict = {}
# The advanced timers' second dead time (asymmetric dead time): family -> (register offset, DT_VLU2's shift, the bit
# that puts it on OCxREF's rising edge, the one for the falling edge), from registers.csv's TIM fields DT_VLU2 and
# DTP_MODE (H417 names it DT_MODE) / DTN_MODE. Only where the register's offset is known.
TIM_DT2: dict = {}
# MCO (CH32RV.setClockOutput()): family -> (field shift, width, [(name, value)]) from registers.csv's RCC CFGR0 MCO
# field and its values; part -> {(pad, af)} from pinout's RCC MCO rows.
MCO_FIELD: dict = {}
MCO_PADS: dict = {}
PIOC_BLOCK: dict = {}
# Where each family's PIOC runs its program from: 4 KiB of SRAM the core copies the image into (device-data
# memory_map's PIOC_SRAM: H417 a region of its own, X035 the top 4 KiB of the 20 KiB RAM, V205 the bottom 4 KiB).
PIOC_SRAM: dict = {}
# Where that SRAM sits in the sketch's RAM, for the linker (sections.ld): "high" the top 4 KiB of RAM (X035: the stack
# moves below it), "low" the bottom 4 KiB (V205: .data and the rest move above it); none: a region of its own (H41x).
PIOC_SRAM_PLACE = {"CH32X035": "high", "CH32V205": "low"}
# The remap field that routes the PIOC's pads on the remap families: family -> (register, bit), from routes.csv.
PIOC_REMAP: dict = {}


# The ADC's injected group: its JEXTSEL field and what each value starts it from (adc_triggers.csv, group
# "injected"). family -> {"shift", "bits", "software", "timers": {value: (timer, event)}} (event 0: TRGO, n: CCn).
ADC_JTRIGGERS: dict = {}
# The regular group's the same way (EXTSEL, SWSTART): CH32RVAdcStream's beginTimer() (ch32rv_adc_trigger.h).
ADC_TRIGGERS: dict = {}
# The series with the streamlined timer (CH32V00XRM chapter 13: "applies only to CH32V006, CH32V007, and CH32M007")
# and its base by family (register_map.csv's TIM3 TIM3_CTLR).
SLTIM_SERIES = ("CH32V006", "CH32V007", "CH32M007")
SLTIM_BASE: dict = {}
# Its compares 3 and 4 ask the DMA (dma.csv TIM3_CH3 / TIM3_CH4): family -> {compare: dma_line tuple}. M007's reach
# three channels each, V006's and V007's the lowest of the three (the manual's notes 1 and 2): the lowest.
SLTIM_DMA: dict = {}


def load_sltim_dma(tables: pathlib.Path) -> dict:
    blocks = load_dma_blocks(tables)
    rows: dict = {}
    for r in read_table(tables, "dma.csv", ("family", "dma", "channel", "request")):
        m = re.fullmatch(r"TIM3_CH([34])", r["request"])
        if m and r["family"] in SLTIM_BASE and r["dma"]:
            at = (int(r["dma"].removeprefix("DMA")), int(r["channel"]))
            have = rows.setdefault(r["family"], {})
            have[int(m.group(1))] = min(at, have.get(int(m.group(1)), at))
    return {f: {n: dma_line(blocks, f, d, ch, 0, f"TIM3_CH{n}") for n, (d, ch) in lines.items()}
            for f, lines in rows.items()}


def load_adc_jtriggers(tables: pathlib.Path, group: str = "injected", field: str = "JEXTSEL",
                       software: str = "JSWSTART") -> dict:
    out: dict = {}
    seen: dict = {}
    for r in read_table(tables, "adc_triggers.csv", ("family", "group", "field", "bits", "value", "trigger")):
        if r["group"] != group or r["field"] != field:
            continue
        hi, _, lo = r["bits"].partition(":")
        f = out.setdefault(r["family"], {"shift": int(lo or hi), "bits": int(hi) - int(lo or hi) + 1,
                                         "software": None, "timers": {}})
        v = int(r["value"])
        seen.setdefault((r["family"], v), set()).add(r["trigger"])
        if r["trigger"] == software:
            f["software"] = v
            continue
        m = re.fullmatch(r"TIM(\d+)_(TRGO|CC(\d))", r["trigger"])
        if m:
            f["timers"][v] = (int(m.group(1)), 0 if m.group(2) == "TRGO" else int(m.group(3)))
    for (family, v), triggers in seen.items():      # a value with two meanings (a remap picks): neither
        if len(triggers) > 1 and v in out[family]["timers"]:
            del out[family]["timers"][v]
    return out


def load_usbpd_cc(tables: pathlib.Path) -> dict:
    regs = {(r["family"], r["block"], r["register"]): (int(r["address"], 16), int(r["width_bits"]))
            for r in read_table(tables, "register_map.csv", ("family", "block", "register", "address", "width_bits"))
            if r["type"] == "USBPD" and r["register"] in ("PORT_CC1", "PORT_CC2")}
    clocks = {(r["family"], r["peripheral"]): (int(r["address"], 16), int(r["mask"], 16))
              for r in read_table(tables, "clock_enables.csv", ("family", "peripheral", "address", "mask"))}
    out: dict = {}
    _, functions = load_pin_functions(tables)
    for r in functions:
        if r["peripheral"] != "USBPD" or not re.fullmatch(r"CC[1-4]", r["role"]) or not r["port"]:
            continue
        n = int(r["role"][2])
        # Two blocks (M030): CC1 / CC2 on USBPD0, CC3 / CC4 on USBPD1; else the one USBPD.
        block = ("USBPD0" if n <= 2 else "USBPD1") if (r["family"], "USBPD0", "PORT_CC1") in regs else "USBPD"
        reg = regs.get((r["family"], block, f"PORT_CC{2 - n % 2}"))
        clock = clocks.get((r["family"], block))
        if reg and clock:
            out.setdefault(r["part_number"], set()).add(((r["port"], int(r["gpio"])),) + reg + clock)
    return out


def load_mco(tables: pathlib.Path) -> tuple:
    """(MCO_FIELD, MCO_PADS): CFGR0's MCO field, its named sources, and the MCO pad of each part."""
    field: dict = {}
    values: dict = {}
    for r in read_table(tables, "registers.csv", ("family", "type", "register", "field", "kind", "of_field", "bits",
                                                  "value")):
        if r["type"] != "RCC" or r["register"] != "CFGR0":
            continue
        if r["kind"] == "field" and r["field"] == "MCO" and ":" in r["bits"]:
            hi, lo = (int(x) for x in r["bits"].split(":"))
            field[r["family"]] = (lo, hi - lo + 1)
        elif r["kind"] == "value" and r["of_field"] == "MCO" and r["value"] and r["field"] != "MCO_NOCLOCK":
            values.setdefault(r["family"], []).append((r["field"][4:], int(r["value"], 0)))
    out = {f: (lo, width, sorted(values.get(f, []), key=lambda v: v[1])) for f, (lo, width) in field.items()
           if values.get(f)}
    pads: dict = {}
    for r in read_table(tables, "pinout.csv", ("part_number", "pad", "port", "gpio", "peripheral", "role", "route",
                                               "af")):
        if r["peripheral"] == "RCC" and r["role"] == "MCO" and r["port"]:
            pads.setdefault(r["part_number"], set()).add(((r["port"], int(r["gpio"])), int(r["af"]) if r["af"] else 0))
    return out, pads


def load_tim_dt2(tables: pathlib.Path) -> dict:
    """TIM_DT2: the second dead time's register and bits per family (registers.csv)."""
    fields: dict = {}
    for r in read_table(tables, "registers.csv", ("family", "type", "register", "offset", "field", "bits")):
        if r["type"] == "TIM" and r["field"] in ("DT_VLU2", "DT_MODE", "DTP_MODE", "DTN_MODE"):
            fields.setdefault(r["family"], {})[r["field"]] = (r["register"], r["offset"], r["bits"])
    out = {}
    for family, f in fields.items():
        rising = f.get("DTP_MODE") or f.get("DT_MODE")
        if "DT_VLU2" not in f or not rising or "DTN_MODE" not in f:
            continue
        reg, offset, bits = f["DT_VLU2"]
        if not offset or rising[0] != reg or f["DTN_MODE"][0] != reg:
            continue
        out[family] = (int(offset, 16), int(bits.split(":")[-1]), int(rising[2]), int(f["DTN_MODE"][2]))
    return out


def load_pioc(tables: pathlib.Path) -> tuple:
    """(PIOC_PADS, PIOC_BLOCK): the PIOC's IO0 / IO1 pads per part, from pinout's PIOC rows (the AF number, or the
    remap value), and each family's SFR base (memory_map) and interrupt (interrupts)."""
    rows = read_table(tables, "pinout.csv", ("part_number", "family", "pad", "port", "gpio", "peripheral", "role",
                                             "route", "value", "af"))
    pads: dict = {}
    for r in rows:
        if r["peripheral"] != "PIOC" or r["role"] not in ("IO0", "IO1") or not r["port"]:
            continue
        value = r["af"] if r["af"] else r["value"]
        if value == "":
            continue
        pads.setdefault(r["part_number"], set()).add((int(r["role"][2]), (r["port"], int(r["gpio"])), int(value)))
    base = {r["family"]: int(r["base_address"], 16)
            for r in read_table(tables, "memory_map.csv", ("family", "region", "base_address"))
            if r["region"] == "PIOC"}
    irq = {r["family"]: int(r["number"])
           for r in read_table(tables, "interrupts.csv", ("family", "number", "name")) if r["name"] == "PIOC"}
    block = {f: (b, irq[f]) for f, b in base.items() if f in irq}
    for r in read_table(tables, "memory_map.csv", ("family", "region", "base_address")):
        if r["region"] == "PIOC_SRAM":
            PIOC_SRAM[r["family"]] = int(r["base_address"], 16)
    for r in read_table(tables, "routes.csv", ("series", "selector", "controller", "register", "bits", "peripheral")):
        m = re.fullmatch(r"(PCFR\d):(\d+)", r["bits"])
        if r["peripheral"] == "PIOC" and r["controller"] == "afio" and m:
            PIOC_REMAP[r["series"]] = (m.group(1), int(m.group(2)))
    return pads, block


def load_opa_pins(tables: pathlib.Path) -> dict:
    _, functions = load_pin_functions(tables)
    out: dict = {}
    for r in functions:
        for pattern, extract in OPA_SIGNAL_RE:
            m = pattern.match(r["signal"])
            if m:
                out.setdefault(r["part_number"], {})[extract(m)] = (r["port"], int(r["gpio"]))
                break
    return out


# CAN (bxCAN): RX and TX of one route. CAN1_RX on most families, CAN_RX on
# the single-CAN ones (instance 1).
CAN_SIGNAL_RE = [
    (re.compile(r"^CAN(\d+)_(RX|TX)$"), lambda m: (int(m.group(1)), m.group(2))),
    (re.compile(r"^CAN_(RX|TX)$"),      lambda m: (1, m.group(1))),
]
CAN_BASES = {1: "0x40006400u", 2: "0x40006800u"}
CAN_ROUTE_ORDER = ("default", "main") + ALL_REMAPS
CAN_ROUTE_ORDER += tuple(a for a in ALL_AFS if a not in CAN_ROUTE_ORDER)
# part -> {(can index, route): {"RX": .., "TX": ..}} (main(); gen_pins reads it).
CAN_PINS: dict = {}
# Set by main(): part -> {(I2S index, route): {"CK"|"WS"|"SD"|"MCK": pad}}.
# I2Sn is SPIn in I2S mode, on pads of its own naming (WS is the SPI's NSS,
# SD its MOSI) and with a master clock pad the SPI does not have.
I2S_PINS: dict = {}
I2S_SIGNAL_RE = [
    (re.compile(r"^I2S(\d+)_(CK|WS|SD|MCK)$"), lambda m: (int(m.group(1)), m.group(2))),
]
I2S_ROUTE_ORDER = ("default", "main") + tuple(f"af-{n}" for n in range(16)) + ALL_REMAPS
# Set by main(): part -> {(QSPI index, route): {"SCK"|"SCSN"|"SIO0".."SIO3"|"SCSXN"|"SIOX0".."SIOX3": pad}}
# (V205, H41x; the unnumbered QSPI_* names are QSPI1). SCSN / SIOn are the first flash's lines, SCSXN / SIOXn the second's.
QSPI_PINS: dict = {}
QSPI_SIGNAL_RE = [
    (re.compile(r"^QSPI(\d*)_(SCK|SCSN|SCSXN|SIO[0-3]|SIOX[0-3])$"), lambda m: (int(m.group(1) or 1), m.group(2))),
]
# Set by main(): part -> {(1, route): {"R0".."B7"|"CLK"|"HSYNC"|"VSYNC"|"DE": pad}} (CH32RVLtdc).
LTDC_PINS: dict = {}
LTDC_SIGNAL_RE = [
    (re.compile(r"^LTDC_(R[0-7]|G[0-7]|B[0-7]|CLK|HSYNC|VSYNC|DE)$"), lambda m: (1, m.group(1))),
]
LTDC_ROLES = tuple(f"{c}{n}" for c in "RGB" for n in range(8)) + ("CLK", "HSYNC", "VSYNC", "DE")
# Set by main(): part -> {(1, route): {"CKIN0"|"CKIN1"|"DATIN0"|"DATIN1"|"CKOUT": pad}} (CH32RVDfsdm).
DFSDM_PINS: dict = {}
DFSDM_SIGNAL_RE = [
    (re.compile(r"^DFSDM_(CKIN[01]|DATIN[01]|CKOUT)$"), lambda m: (1, m.group(1))),
]
DFSDM_ROLES = ("CKIN0", "CKIN1", "DATIN0", "DATIN1", "CKOUT")
# Set by main(): part -> {(1, route): {"SCK_A"|"FS_A"|"SD_A"|"MCLK_A"|"SCK_B"|...: pad}} (the I2S library's SAI).
SAI_PINS: dict = {}
SAI_SIGNAL_RE = [
    (re.compile(r"^SAI_((?:SCK|FS|SD|MCLK)_[AB])$"), lambda m: (1, m.group(1))),
]
SAI_ROLES = ("SCK_A", "FS_A", "SD_A", "MCLK_A", "SCK_B", "FS_B", "SD_B", "MCLK_B")
# Set by main(): part -> {(1, route): {"D0".."D11"|"PCLK"|"HSYNC"|"VSYNC": pad}} (CH32RVDvp).
DVP_PINS: dict = {}
DVP_SERIES: set = set()   # the series some part of which has a DVP (index/capabilities.csv): V303 / V305 have its pads in the pin tables, not the port
DVP_SIGNAL_RE = [
    (re.compile(r"^DVP_(D\d+|PCLK|HSYNC|VSYNC)$"), lambda m: (1, m.group(1))),
]
DVP_ROLES = tuple(f"D{n}" for n in range(12)) + ("PCLK", "HSYNC", "VSYNC")
QSPI_ROLES = ("SCK", "SCSN", "SIO0", "SIO1", "SIO2", "SIO3", "SCSXN", "SIOX0", "SIOX1", "SIOX2", "SIOX3")
# Set by main(): part -> {(LPTIM index, route): {"CH1"|"CH2"|"ETR"|"OUT": pad}} (H41x names the output OC,
# L103 its remapped one LPT_OUT).
LPTIM_PINS: dict = {}
LPTIM_SIGNAL_RE = [
    (re.compile(r"^LPTIM(\d*)_(CH1|CH2|ETR|OUT|OC)$"),
     lambda m: (int(m.group(1) or 1), "OUT" if m.group(2) == "OC" else m.group(2))),
    (re.compile(r"^LPT_OUT$"), lambda m: (1, "OUT")),
]

# DAC. One pad per channel, no remap to speak of - the output is wired to a
# fixed pin - so this is only about naming the pad analogWrite() should treat
# as a converter rather than as a PWM pin.
DAC_SIGNAL_RE = [
    (re.compile(r"^DAC(\d+)_OUT$"), lambda m: (int(m.group(1)), "OUT")),
]
DAC_ROUTE_ORDER = ("default", "main")
SPI_ROUTE_ORDER = ("default", "main", "af-4", "af-5") + ALL_REMAPS
SPI_ROUTE_ORDER += tuple(a for a in ALL_AFS if a not in SPI_ROUTE_ORDER)


# AFIO remap. device-data gives the controlling field per series and selector;
# the bit list can be non-contiguous (CH32V003 USART1_REMAP is bits 2 and 21),
# so a value is spread over the listed positions, least significant bit first.
REMAP_SELECTOR_RE = re.compile(r"^afio-(u(?:s)?art|i2c|spi|can|lptim|dvp)(\d*)-(?:rm|remap)$")
CH32RV_AFIO_PCFR1_OFFSET = 0x04


def load_remap_fields(tables: pathlib.Path) -> dict:
    """(series, "usart" | "i2c", index) -> [(register, bit)], LSB first.

    A field is not always one run of bits in one register: on L103/M103 the
    USART1 selector is PCFR1 bit 2 plus PCFR2 bits 19-20, and on V20x/V30x it
    is PCFR1 bit 2 plus PCFR2 bit 26. device-data qualifies every bit with its
    register for exactly that reason, so keep the qualification - dropping it
    and writing PCFR1 alone selects a different route without saying so.
    """
    # routes.csv has one row per (selector, value, pad), so a selector's
    # register and bits repeat; only the first row per (series, selector) is
    # decoded and the rest are checked to agree with it.
    rows = read_table(tables, "routes.csv",
                      ("series", "selector", "controller", "bits"))
    out: dict = {}
    seen: dict = {}
    for r in rows:
        m = REMAP_SELECTOR_RE.match(r["selector"])
        if not m or r["controller"] != "afio":
            continue
        key = (r["series"], r["selector"])
        if key in seen:
            if seen[key] != r["bits"]:
                raise SystemExit(f"{r['series']} {r['selector']}: routes.csv "
                                 f"gives the selector two bit layouts, "
                                 f"{seen[key]!r} and {r['bits']!r}")
            continue
        seen[key] = r["bits"]
        bits = []
        for entry in r["bits"].split(";"):
            if not entry:
                continue
            register, _, bit = entry.partition(":")
            if not bit:
                raise SystemExit(
                    f"{r['series']} {r['selector']}: the bits column is "
                    f"{r['bits']!r}, which names no register. device-data "
                    f"changed shape; see "
                    "the register-qualified route schema")
            bits.append((register, int(bit)))
        if bits:
            kind = m.group(1) if m.group(1) in ("i2c", "spi", "can", "lptim", "dvp") else "usart"
            out[(r["series"], kind, int(m.group(2) or 1))] = bits
    return out


def remap_mask_value(bits: list, value: int) -> dict:
    """{register: (mask, value)} for one route, from an LSB-first bit list."""
    out: dict = {}
    for i, (register, bit) in enumerate(bits):
        mask, val = out.get(register, (0, 0))
        mask |= 1 << bit
        if (value >> i) & 1:
            val |= 1 << bit
        out[register] = (mask, val)
    return out


def route_af_value(route: str):
    """N for an af-N route (the per-pin function number), else None."""
    m = re.match(r"^af-(\d+)$", route or "")
    return int(m.group(1)) if m else None


def route_value(series: str, route: str):
    """What selects `route` on this series: the AFIO remap value, or on the
    per-pin families the function number. None if the core cannot select it."""
    if series in PER_PIN_AF_SERIES:
        return route_af_value(route)
    return route_remap_value(route)


def route_remap_value(route: str):
    """AFIO field value for a pinout.csv route, or None if the route is not
    an AFIO remap (the af-N families use a per-pin selector instead)."""
    if route in ("default", "main"):
        return 0
    if route.startswith("remap-"):
        return int(route.split("-", 1)[1])
    return None


def load_forbidden_pads(tables: pathlib.Path) -> dict:
    """part -> pads a generated default must never claim.

    The debug pins (SDI: SWCLK/SWDIO) and the system straps (NRST, BOOT):
    putting Wire or Serial there by default would cut the debug connection or
    fight the boot circuit the moment begin() runs. index/pinout.csv names
    them per part with normalised port/gpio columns (it replaced the old
    pin_roles.csv when upstream split its tables; port/gpio are its columns).
    """
    forbidden: dict = {}
    for r in read_table(tables, "pinout.csv"):
        if r["peripheral"] == "SDI" or (
                r["peripheral"] == "SYS"
                and r["role"] in ("NRST", "BOOT0", "BOOT1")):
            if r.get("port") and r.get("gpio"):
                forbidden.setdefault(r["part_number"], set()).add(
                    (r["port"], int(r["gpio"])))
    return forbidden


# part -> pads that are the part's USB D- / D+ (any USB controller but PD's CC
# lines). Not kept off the defaults: on V205, V407 / V467 and X305 / X315 they
# are the standard Serial / Wire pads too, and whether a sketch uses USB is not
# known when the variant is generated. The headers say so instead (usb_note).
USB_PADS: dict = {}


def load_usb_pads(tables: pathlib.Path) -> dict:
    usb: dict = {}
    for r in read_table(tables, "pinout.csv"):
        if (r["peripheral"].startswith("USB") and r["peripheral"] != "USBPD"
                and r["role"] in ("DM", "DP") and r.get("port") and r.get("gpio")):
            usb.setdefault(r["part_number"], set()).add((r["port"], int(r["gpio"])))
    return usb


def usb_note(pads, parts) -> list:
    """A comment when a default pad is also a USB D- / D+ on some of `parts`:
    begin() there takes the pad from USB, so a sketch using both names other
    pins (setPins / begin(pins))."""
    shared = sorted({pad for pad in pads for pn in parts if pad in USB_PADS.get(pn, ())})
    if not shared:
        return []
    on = [pn for pn in parts if any(pad in USB_PADS.get(pn, ()) for pad in shared)]
    where = "every part" if len(on) == len(parts) else ", ".join(on)
    lines = textwrap.wrap(f"{' / '.join(pad_name(*p) for p in shared)} also USB D- / D+ ({where}): "
                          "with USB in use, name other pins.",
                          width=72, initial_indent="/* ", subsequent_indent=" * ")
    lines[-1] += " */"
    return lines


def resolve_pin_candidates(by_board: dict, kinds: list, forbidden: dict = {}):
    """Collapse each role's candidate list to one pad, per board.

    Where the tables offer several pads for one (instance, route, role) - 200
    combinations at the current pin - prefer a pad bonded on every part of
    the board, so the ANY menu entry's promise holds (this is what brings
    CH32V205's I2C2 back: PB10/PB11 exist on all four parts, the PC13/PC14
    alternative does not); among equally-covering candidates, the last in
    table order - the old behaviour, kept as the tie-break until upstream's
    preferred-pad mark exists ("table order" is the (pad, signal, route)
    sort load_pin_functions() applies, not the CSV's row order, which
    upstream does not promise). A plain "lowest pad number" would be stable
    but wrong: V307's SPI3_MOSI offers PB5 and PA15, and PA15 is also
    SPI3_NSS.

    The debug/strap-pad exclusion deliberately does NOT happen here: it
    applies only to what gets chosen as a *default* (choose_routes). The
    setRoute()/setPins() tables keep those routes, because selecting one
    explicitly is a legitimate act on a board that has disabled SWD or NRST.
    It only orders the candidates: a pad that is no part's debug or strap pad
    comes before one that is, so a forbidden tail does not cost the role its
    default when another candidate is fine (CH32X305's SPI1 MOSI offers PA14,
    PA6 and PD2, and PD2 is its strap pad: X305 had no SPI1 default, where
    X315 - whose WCU6 has no PD2 - had PA5 / PD3 / PA6; 2026-11-12).

    Decided with the maintainer on 2026-08-25. Mutates the pin dicts in
    place so every consumer keeps seeing a single pad per role.
    """
    for parts_rows in by_board.values():
        parts = [r["part_number"] for r in parts_rows]
        for pins in kinds:
            keys = sorted({k for pn in parts for k in pins.get(pn, {})})
            for key in keys:
                roles = sorted({role for pn in parts
                                for role in pins.get(pn, {}).get(key, {})})
                for role in roles:
                    per_part = {pn: pins[pn][key][role] for pn in parts
                                if role in pins.get(pn, {}).get(key, {})}
                    merged: list = []
                    for cands in per_part.values():
                        for c in cands:
                            if c not in merged:
                                merged.append(c)
                    uniform = [c for c in merged
                               if all(c in cands for cands in per_part.values())]
                    pool = uniform or merged
                    allowed = [c for c in pool
                               if not any(c in forbidden.get(pn, ()) for pn in parts)]
                    chosen = (allowed or pool)[-1]
                    for pn, cands in per_part.items():
                        pins[pn][key][role] = (chosen if chosen in cands
                                               else cands[-1])

    # Parts outside every configured board still hold candidate lists; give
    # them the plain table-order tail so nothing downstream meets a list.
    for pins in kinds:
        for part_pins in pins.values():
            for roles in part_pins.values():
                for role, value in list(roles.items()):
                    if isinstance(value, list):
                        roles[role] = value[-1]


def load_clock_enables(tables: pathlib.Path) -> dict:
    """family -> {peripheral: (RCC enable register address, mask)}.

    Which register turns a block on, and which bit, is a per-family fact:
    CH32V006 has USART2 on the APB2 register at bit 13 and TIM3 at bit 2,
    where the F1-style families have USART2 on APB1 bit 17 and TIM3 at bit 1.
    The core used to carry one hand-written set for all families, and those
    two were wrong for the whole V00x line - uncaught because no V00x board
    was on the bench. clock_enables.csv (requested for exactly this) makes
    the variant carry the right pair per peripheral.
    """
    out: dict = {}
    for r in read_table(tables, "clock_enables.csv",
                        ("family", "peripheral", "address", "mask")):
        out.setdefault(r["family"], {})[r["peripheral"]] = (
            int(r["address"], 16), int(r["mask"], 16))
    return out


def load_pin_routes(tables: pathlib.Path, signal_res: list,
                    route_order: tuple, kind: str = "", alts=None) -> dict:
    """part -> {(instance index, route): {role: (port, bit)}}.

    The roles of one peripheral are kept per route: several families expose an
    instance only through alternate-function routes, and pairing a TX from one
    route with an RX from another would name two pins that cannot be active at
    the same time. The same is true of SCL and SDA.

    **One (instance, route, role) can name several pads, and that is normal.**
    Reverse lookup is one-to-many for 984 of 22453 combinations, measured
    upstream on 2026-08-25: 860 of them af-N, 101 default, 23 remap-N. On the
    af-N families the selector is per pin, so several pads offering the same
    role are alternatives rather than a contradiction; only a remap-N route is
    exclusive, because one field value moves a whole set of pads at once.

    So a second pad is not an error here. The last one is kept, as it always
    has been, and the others are recorded in `alts` so that the choice is
    visible instead of silent: main() reports them and gen_pins() writes them
    into the variant header beside the pin it picked.
    """
    _, functions = load_pin_functions(tables)
    out: dict = {}
    for r in functions:
        for pattern, extract in signal_res:
            m = pattern.match(r["signal"])
            if m:
                index, role = extract(m)
                break
        else:
            continue
        if r["route"] not in route_order:
            continue
        m = PAD_PORT_RE.match(r["pad"])
        if not m:
            continue
        pad = (m.group(1), int(m.group(2)))
        roles = out.setdefault(r["part_number"], {}).setdefault(
            (index, r["route"]), {})
        candidates = roles.setdefault(role, [])
        if pad not in candidates:
            candidates.append(pad)
        if alts is not None and len(candidates) > 1:
            seen = alts.setdefault(
                (kind, r["part_number"], index, r["route"], role), [])
            for one in candidates:
                if one not in seen:
                    seen.append(one)
    return out


def load_uart_pins(tables: pathlib.Path, alts=None) -> dict:
    """part -> {(usart index, route): {"TX": ..., "RX": ...}}."""
    return load_pin_routes(tables, UART_SIGNAL_RE, UART_ROUTE_ORDER,
                           "uart", alts)


def load_uart_flow_pins(tables: pathlib.Path, alts=None) -> dict:
    """part -> {(usart index, route): {"CTS": ..., "RTS": ..., "CK": ...}}."""
    return load_pin_routes(tables, UART_FLOW_SIGNAL_RE, UART_ROUTE_ORDER,
                           "uart", alts)


def load_i2c_pins(tables: pathlib.Path, alts=None) -> dict:
    """part -> {(i2c index, route): {"SCL": ..., "SDA": ...}}."""
    return load_pin_routes(tables, I2C_SIGNAL_RE, I2C_ROUTE_ORDER,
                           "i2c", alts)


def load_spi_pins(tables: pathlib.Path, alts=None) -> dict:
    """part -> {(spi index, route): {"SCK": ..., "MISO": ..., "MOSI": ...}}."""
    return load_pin_routes(tables, SPI_SIGNAL_RE, SPI_ROUTE_ORDER,
                           "spi", alts)


def load_can_pins(tables: pathlib.Path, alts=None) -> dict:
    """part -> {(can index, route): {"RX": ..., "TX": ...}}."""
    return load_pin_routes(tables, CAN_SIGNAL_RE, CAN_ROUTE_ORDER, "can", alts)


def load_dac_pins(tables: pathlib.Path, alts=None) -> dict:
    """part -> {(dac channel, route): {"OUT": (port, bit)}}."""
    return load_pin_routes(tables, DAC_SIGNAL_RE, DAC_ROUTE_ORDER,
                           "dac", alts)


def choose_routes(series: str, parts: list, pins: dict, remap: dict, kind: str,
                  roles: tuple, route_order: tuple, indices=None,
                  forbidden: dict = {}) -> dict:
    """Pick one route per peripheral instance for the whole series.

    Route order comes first, coverage second. Picking by coverage looked
    better on paper - a remap route often reaches more packages - but boards
    are wired to the reset-default pins: every board on the bench is, and so
    are the WCH and the old community cores. A default that needs an AFIO
    remap would be wrong on the hardware people actually have.

    Parts that do not bond the chosen pins, or have one of them as their own
    debug or strap pad, get their own default by the same rule from what they
    do bond, or none (emit_misfit_defaults); ANY keeps the series one.
    """
    chosen: dict = {}
    present = {i for pn in parts for (i, _r) in pins.get(pn, {})}
    for index in sorted(present):
        if indices is not None and index not in indices:
            continue
        best = None
        for route in route_order:
            pads_by_part = {}
            for pn in parts:
                entry = pins.get(pn, {}).get((index, route))
                if entry and set(roles) <= set(entry):
                    pads = tuple(entry[role] for role in roles)
                    # A debug or strap pad is never a *default*: Wire.begin()
                    # landing on SWDIO cuts the debug connection, and SPI SCK
                    # on a package whose NRST sits on that pad (V006 E8R6
                    # puts NRST on PC5) resets the chip. Per part, because
                    # that is a per-package fact - the part is treated like
                    # one that does not bond the pad, and drops out of this
                    # route's coverage. The route itself stays available in
                    # the setRoute() tables, where choosing it is an explicit
                    # act (2026-08-25 decision).
                    if any(pad in forbidden.get(pn, ()) for pad in pads):
                        continue
                    pads_by_part[pn] = pads
            if not pads_by_part:
                continue
            variants = set(pads_by_part.values())
            if len(variants) != 1:
                continue   # the route moves between packages: unusable for ANY
            coverage = len(pads_by_part)
            # A route the core cannot actually select is worse than any it
            # can: non-default routes need an AFIO field, and device-data does
            # not have one for every series (X033/X035 USART1, for example),
            # while the af-N families use a different mechanism.
            value = route_remap_value(route)
            programmable = value == 0 or (value is not None and
                                          (series, kind, index) in remap)
            if series in PER_PIN_AF_SERIES:
                programmable = route_af_value(route) is not None
            score = (programmable, -route_order.index(route), coverage)
            if best is None or score > best[0]:
                best = (score, coverage, route, next(iter(variants)))
        if best:
            chosen[index] = best[1:]
    return chosen


# Every AFIO-selectable route, for the setRoute()/setPins() tables. Wider than
# the *_ROUTE_ORDER tuples above, which exist to rank one default: here the
# point is to list everything the core can actually select, so af-N is absent
# (no AFIO field) and the remap numbers run as far as any series goes.
ROUTE_TABLE_ORDER = ("default", "main") + ALL_REMAPS


def route_table(series: str, parts: list, pins: dict, remap: dict, kind: str,
                roles: tuple, index: int) -> list:
    """[(route number, (pads in role order), PCFR1 value, PCFR2 value)].

    Empty when device-data has no AFIO field for the instance: without the
    field the core cannot select a route, and a table it cannot act on would
    only invite setRoute() to lie.
    """
    if series in PER_PIN_AF_SERIES:
        return af_route_table(series, parts, pins, kind, roles, index)
    bits = remap.get((series, kind, index))
    if not bits:
        return []
    rows = []
    for route in ROUTE_TABLE_ORDER:
        value = route_remap_value(route)
        if value is None:
            continue
        pads_by_part = {}
        for pn in parts:
            entry = pins.get(pn, {}).get((index, route))
            if entry and set(roles) <= set(entry):
                pads_by_part[pn] = tuple(entry[r] for r in roles)
        # A route whose pads move between packages (V203 USART4 value 0: PB0 /
        # PB1 on the small die, PC10 / PC11 on RB) gives one row per pad set:
        # the ANY table is the union, and naming pads the chip at hand does
        # not have is the sketch's mistake (ADR-0015).
        mv = remap_mask_value(bits, value)
        for pads in sorted(set(pads_by_part.values())):
            rows.append((value, pads,
                         mv.get("PCFR1", (0, 0))[1], mv.get("PCFR2", (0, 0))[1]))
    return rows


# Set by main(): family -> internal ADC channels (load_adc_internal).
ADC_INTERNAL: dict = {}
# series -> PVD levels and register layout (load_pvd).
PVD: dict = {}

# Set by main(): the USARTs' CTS / RTS pads, shaped like the uarts dict
# (load_uart_flow_pins).
UART_FLOW: dict = {}

# Set by main(): every pad device-data offers per (kind, part, index, route,
# role), where load_pin_routes() kept only one in the pin dicts.
ROUTE_ALTS: dict = {}
ALT_KIND = {"usart": "uart"}


def af_route_table(series: str, parts: list, pins: dict, kind: str,
                   roles: tuple, index: int) -> list:
    """route_table() for the per-pin families: [(N, pads, N, 0)].

    The pads of one role are alternatives there, not a contradiction, so every
    combination is a row: TX on PA2 or PD5 with RX on PA3 or PD6. The row's
    value is the function number the core writes into each pad's AFR nibble.
    The chosen (collapsed) pads come first so a route lookup by number finds
    the variant's default. Pads of different function numbers are not mixed:
    one row, one number."""
    rows = []
    numbers = sorted({route_af_value(r) for pn in parts
                      for (i, r) in pins.get(pn, {})
                      if i == index and route_af_value(r) is not None})
    for af in numbers:
        route = f"af-{af}"
        first, rest = [], set()
        for pn in parts:
            entry = pins.get(pn, {}).get((index, route))
            if not entry or not set(roles) <= set(entry):
                continue
            chosen = tuple(entry[r] for r in roles)
            if chosen not in first:
                first.append(chosen)
            cands = [ROUTE_ALTS.get((ALT_KIND.get(kind, kind), pn, index, route, r))
                     or [entry[r]] for r in roles]
            rest.update(itertools.product(*cands))
        for pads in first + sorted(rest - set(first)):
            rows.append((af, pads, af, 0))
    return rows


def emit_pad_table(out: list, series: str, parts: list, remap: dict, pins: dict, kind: str, remap_kind: str,
                   index: int, prefix: str, roles: tuple, need: set, title: str) -> bool:
    """CH32RV_<prefix>_PADS: { role (its place in roles), pad, value, value2 } for every pad of the
    instance, for a library that picks the pads it is given.

    On the per-pin families value is the pad's own function number and pads of any routes go
    together (PA14 af-1 with PA4 af-6 for I2S3 on CH32H417: one-number route rows could not say
    that). On the AFIO families value / value2 are what the route the pad is on writes into PCFR1 /
    PCFR2 (the instance's field, remap_kind's), and the pads used together have to share them - a
    pad on two routes is listed once for each. Nothing when the roles in `need` are not all there."""
    if not any(i == index for pn in parts for (i, _r) in pins.get(pn, {})):
        return False
    rows = set()
    per_pin = series in PER_PIN_AF_SERIES
    bits = remap.get((series, remap_kind, index))
    for pn in parts:
        for (i, route), entry in pins.get(pn, {}).items():
            if i != index:
                continue
            if per_pin:
                v1, v2 = route_af_value(route), 0
                if v1 is None:
                    continue
            elif route in ("default", "main"):
                v1 = v2 = 0
                if bits:
                    mv = remap_mask_value(bits, 0)
                    v1, v2 = mv.get("PCFR1", (0, 0))[1], mv.get("PCFR2", (0, 0))[1]
            else:
                rv = route_remap_value(route)
                if rv is None or not bits:
                    continue
                mv = remap_mask_value(bits, rv)
                v1, v2 = mv.get("PCFR1", (0, 0))[1], mv.get("PCFR2", (0, 0))[1]
            for n, role in enumerate(roles):
                if role not in entry:
                    continue
                for pad in ROUTE_ALTS.get((kind, pn, index, route, role)) or [entry[role]]:
                    rows.add((n, pad, v1, v2))
    if not need <= {n for n, *_ in rows}:
        return False
    numbered = ", ".join(f"{n} {r}" for n, r in enumerate(roles))
    out.append(f"/* {title}: role ({numbered}), pad, then")
    if per_pin:
        out.append(" * its function number and 0 (pads of any route go together). */")
    else:
        out.append(" * the PCFR1 / PCFR2 values of its route (the pads of one route go together). */")
    out.append(f"#define CH32RV_{prefix}_PAD_COUNT {len(rows)}")
    out.append(f"#define CH32RV_{prefix}_PADS {{ \\")
    for n, pad, v1, v2 in sorted(rows, key=lambda r: (r[0], r[2], r[3], r[1])):
        out.append(f"    {{ {n}, {pad_name(*pad)}, 0x{v1:08x}u, 0x{v2:08x}u }}, \\")
    out.append("}")
    return True

def emit_i2s(out: list, series: str, parts: list, remap: dict, index: int) -> None:
    """I2Sn's pads (SPIn in I2S mode, its AFIO field the SPI's), for the I2S library."""
    emit_pad_table(out, series, parts, remap, I2S_PINS, "i2s", "spi", index, f"I2S{index}",
                   ("CK", "WS", "SD", "MCK"), {0, 1, 2},
                   f"I2S{index} (SPI{index} in I2S mode), for the I2S library")

def emit_routes(out: list, prefix: str, roles: tuple, rows: list) -> None:
    """The CH32RV_<prefix>_ROUTES initializer for ch32rv_route_t[]."""
    if not rows:
        return
    out.append(f"/* {prefix} routes for setRoute()/setPins(): "
               f"route number, then {', '.join(roles)} */")
    out.append(f"#define CH32RV_{prefix}_ROUTE_COUNT {len(rows)}")
    out.append(f"#define CH32RV_{prefix}_ROUTES {{ \\")
    for value, pads, v1, v2 in rows:
        names = [pad_name(*p) for p in pads]
        names += ["CH32RV_ROUTE_NO_PIN"] * (3 - len(names))
        out.append(f"    {{ {value}, {{ {', '.join(names)} }}, "
                   f"0x{v1:08x}u, 0x{v2:08x}u }}, \\")
    out.append("}")


def die_ambiguous(series: str, parts: list, pins: dict, remap: dict, kind: str,
                  roles: tuple, index: int) -> set:
    """Pad sets that no single route value selects on every part that has
    them (V203 UART4: PB0 / PB1 is value 0 on the small die and value 1 on
    RBT6). A pad set two values both select on each part - V003 SPI1, whose
    routes 0 and 1 differ only in NSS - is not ambiguous: either value works."""
    values = {}
    for pn in parts:
        per_part = {}
        for value, pads, _v1, _v2 in route_table(series, [pn], pins, remap, kind, roles, index):
            per_part.setdefault(pads, set()).add(value)
        for pads, vals in per_part.items():
            values.setdefault(pads, []).append(vals)
    return {pads for pads, sets in values.items() if not set.intersection(*sets)}


def routes_conflict(rows: list, ambiguous: set) -> bool:
    """True when the union table cannot serve every part: one route number on
    two pad sets (the pads move between packages), or a pad set whose value
    depends on the die."""
    by_value = {}
    for value, pads, _v1, _v2 in rows:
        by_value.setdefault(value, set()).add(pads)
    return any(len(v) > 1 for v in by_value.values()) or bool(ambiguous)


def misfits(series: str, parts: list, pins: dict, kind: str, roles: tuple,
             index: int, route, forbidden: dict) -> list:
    """Parts that have the instance but not on the series-wide default route:
    the route's pads are not all bonded there, or one is the part's own debug
    or strap pad (V006 E8R6: SPI1's PC5 is its NRST). With such a part
    selected, the series default would put begin() on pads that do nothing or
    that reset the chip."""
    if route is None:
        return []
    out = []
    for pn in parts:
        mine = pins.get(pn, {})
        if not any(i == index and set(roles) <= set(e) for (i, _r), e in mine.items()):
            continue                      # ABSENT: no instance at all
        entry = mine.get((index, route))
        if not entry or not set(roles) <= set(entry) or \
                any(entry[r] in forbidden.get(pn, ()) for r in roles):
            out.append(pn)
    return out


def own_default(series: str, pn: str, pins: dict, remap: dict, kind: str,
                roles: tuple, route_order: tuple, index: int, forbidden: dict):
    """(route, pads) a misfit part gets as its default: the series rule
    applied to that part alone, and only a route the core can select; None
    when nothing is left."""
    pick = choose_routes(series, [pn], pins, remap, kind, roles,
                         route_order, {index}, forbidden).get(index)
    if pick is None:
        return None
    value = (route_af_value(pick[1]) if series in PER_PIN_AF_SERIES
             else route_remap_value(pick[1]))
    return None if value is None else pick[1:]


def misfit_comment(name: str, route: str, where: str, mis: list) -> list:
    """The header comment of an instance with misfit parts."""
    return ([f"/* {name}: route {route}, {where}. Not on"]
            + textwrap.wrap(", ".join(mis) + ": they have their own default "
                            "(the same rule, from what they bond) or none.",
                            width=72, initial_indent=" * ", subsequent_indent=" * ")
            + [" */"])


def emit_misfit_defaults(out: list, prefix: str, roles: tuple, series: str,
                         parts: list, pins: dict, remap: dict, kind: str,
                         index: int, route_order: tuple, forbidden: dict,
                         route: str, pads: tuple, mis: list) -> None:
    """The default pins and remap value of an instance whose series-wide
    default route is not on every part that has it (misfits): those parts get
    their own, chosen by the same rule from what they bond (none when nothing
    is left - begin() then has to name the pins), and every other part and
    ANY get the series default."""
    bits = remap.get((series, kind, index))
    regs = set(remap_mask_value(bits, 0)) if bits else set()

    def define(route_, pads_) -> None:
        for role, pad in zip(roles, pads_):
            out.append(f"#define CH32RV_{prefix}_{role} {pad_name(*pad)}")
        if series in PER_PIN_AF_SERIES:
            out.append(f"#define CH32RV_{prefix}_REMAP_VAL  0x{route_af_value(route_):08x}u")
            return
        mv = remap_mask_value(bits, route_remap_value(route_)) if bits else {}
        if "PCFR1" in regs:
            out.append(f"#define CH32RV_{prefix}_REMAP_VAL  0x{mv['PCFR1'][1]:08x}u")
        if "PCFR2" in regs:
            out.append(f"#define CH32RV_{prefix}_REMAP2_VAL 0x{mv['PCFR2'][1]:08x}u")

    groups: dict = {}
    for pn in mis:
        groups.setdefault(own_default(series, pn, pins, remap, kind, roles,
                                      route_order, index, forbidden), []).append(pn)
    first = True
    for pick, members in groups.items():
        cond = " || ".join(f"defined(CH32RV_PART_{m})" for m in members)
        out.append(f"{'#if' if first else '#elif'} {cond}")
        first = False
        if pick:
            out.append(f"/* route {pick[0]}: the series default is not on this part */")
            out.extend(usb_note(pick[1], members))
            define(*pick)
        else:
            out.append("/* no default on this part: begin() has to name the pins */")
    out.append("#else")
    out.extend(usb_note(pads, [pn for pn in parts if pn not in mis]))
    define(route, pads)
    out.append("#endif")


def emit_instance_routes(out: list, prefix: str, roles: tuple, series: str,
                         parts: list, pins: dict, remap: dict, kind: str,
                         index: int, route_order: tuple, forbidden: dict,
                         series_default: bool, mark_absent: bool = True) -> bool:
    """The instance's route table, and for an instance without a series-wide
    default, its default pins and remap value per part.

    One table for the series where that is unambiguous. Where the pads move
    between packages, a selected part number gets its own table (and its own
    default, chosen by the same rule as the series-wide one), and ANY gets the
    union - in which a pad set listed under two route numbers resolves to the
    first. Returns True when the remap value of the default was emitted here."""
    union = route_table(series, parts, pins, remap, kind, roles, index)
    # A selected part that does not bond the instance at all does not have it:
    # ch32rv_instances.h leaves it out, so its name does not exist either.
    absent = [pn for pn in parts
              if not any(i == index and set(roles) <= set(entry)
                         for (i, _r), entry in pins.get(pn, {}).items())]
    if absent and mark_absent:
        cond = " || ".join(f"defined(CH32RV_PART_{m})" for m in absent)
        out.append(f"#if {cond}")
        out.append(f"#define CH32RV_{prefix}_ABSENT 1   /* not on this part */")
        out.append("#endif")
    if series in PER_PIN_AF_SERIES and series_default:
        emit_routes(out, prefix, roles, union)
        return False
    if not routes_conflict(union, die_ambiguous(series, parts, pins, remap, kind, roles, index)) \
            and series_default:
        emit_routes(out, prefix, roles, union)
        return False
    bits = remap.get((series, kind, index))
    groups: dict = {}
    for pn in parts:
        rows = tuple(route_table(series, [pn], pins, remap, kind, roles, index))
        default = None
        if not series_default:
            pick = choose_routes(series, [pn], pins, remap, kind, roles,
                                 route_order, {index}, forbidden).get(index)
            if pick and series in PER_PIN_AF_SERIES and route_af_value(pick[1]) is not None:
                _cov, route, pads = pick
                default = (pads, route_af_value(route), 0)
            elif pick and route_remap_value(pick[1]) is not None:
                _cov, route, pads = pick
                mv = remap_mask_value(bits, route_remap_value(route)) if bits else {}
                default = (pads, mv.get("PCFR1", (0, 0))[1], mv.get("PCFR2", (0, 0))[1])
        groups.setdefault((rows, default), []).append(pn)
    first = True
    regs = set(remap_mask_value(bits, 0)) if bits else set()

    def vals(v1: int, v2: int) -> None:
        if series in PER_PIN_AF_SERIES:
            out.append(f"#define CH32RV_{prefix}_REMAP_VAL  0x{v1:08x}u")
            return
        if "PCFR1" in regs:
            out.append(f"#define CH32RV_{prefix}_REMAP_VAL  0x{v1:08x}u")
        if "PCFR2" in regs:
            out.append(f"#define CH32RV_{prefix}_REMAP2_VAL 0x{v2:08x}u")

    for (rows, default), members in groups.items():
        cond = " || ".join(f"defined(CH32RV_PART_{m})" for m in members)
        out.append(f"{'#if' if first else '#elif'} {cond}")
        first = False
        if not series_default:
            if default:
                pads, v1, v2 = default
                for role, pad in zip(roles, pads):
                    out.append(f"#define CH32RV_{prefix}_{role} {pad_name(*pad)}")
            vals(*((default[1], default[2]) if default else (0, 0)))
        emit_routes(out, prefix, roles, list(rows))
    out.append("#else   /* ANY, or a board that sets no part: the series union */")
    if not series_default:
        vals(0, 0)
    emit_routes(out, prefix, roles, union)
    out.append("#endif")
    return not series_default


def without_default(series: str, parts: list, pins: dict, remap: dict, kind: str,
                    roles: tuple, chosen: dict, indices) -> dict:
    """Instances with routes but no series-wide default route (their pads move
    between packages), as chosen-style entries with route None: the variant
    still declares them, so a sketch that names pins can use them."""
    extra = {}
    present = {i for pn in parts for (i, _r) in pins.get(pn, {})}
    for index in sorted(present - set(chosen)):
        if indices is not None and index not in indices:
            continue
        if route_table(series, parts, pins, remap, kind, roles, index):
            extra[index] = (0, None, None)
    return extra


def choose_uarts(series: str, parts: list, uarts: dict, handler_of: dict,
                 remap: dict, forbidden: dict = {}) -> dict:
    """One route per USART, for the USARTs the core can actually drive."""
    usable = {i for i in SERIAL_BASES if i in handler_of}
    return choose_routes(series, parts, uarts, remap, "usart", ("TX", "RX"),
                         UART_ROUTE_ORDER, usable, forbidden)


def choose_i2cs(series: str, parts: list, i2cs: dict, remap: dict,
                forbidden: dict = {}) -> dict:
    """One route per I2C instance. Only the two the register map covers."""
    return choose_routes(series, parts, i2cs, remap, "i2c", ("SCL", "SDA"),
                         I2C_ROUTE_ORDER, set(I2C_BASES), forbidden)


def choose_spis(series: str, parts: list, spis: dict, remap: dict,
                forbidden: dict = {}) -> dict:
    """One route per SPI instance."""
    return choose_routes(series, parts, spis, remap, "spi",
                         ("SCK", "MISO", "MOSI"), SPI_ROUTE_ORDER,
                         set(SPI_BASES), forbidden)


# ch32rv's --chip vocabulary (tools/index/ch32rv_chips.csv, itself taken from
# ch32rv's embedded DB). ch32rv is the bundled uploader (ADR-0008) and the only
# chip name boards.txt carries; the manual LinkE tools map a detected chip back
# to a board through build.ch32rv_chip too (tests/manual/smoke.boards_for).
CH32RV_CSV = pathlib.Path(__file__).parent.parent / "index" / "ch32rv_chips.csv"


def load_ch32rv_chips() -> tuple:
    """(known SKUs, series -> family, family names) from the vocabulary file."""
    with open(CH32RV_CSV, newline="", encoding="utf-8") as f:
        rows = list(csv.DictReader(line for line in f if not line.startswith("#")))
    return ({r["chip"] for r in rows},
            {r["series"]: r["family"] for r in rows},
            {r["family"] for r in rows})


def ch32rv_chip(part: str, series: str, ordered_parts: list, vocab: tuple):
    """The --chip value for one menu entry, or None if ch32rv cannot flash it.

    Two steps, and deliberately not three:

      1. the exact part, when ch32rv knows it. Best case - ch32rv then also
         refuses to flash a part whose family differs from the one actually
         attached (`target-ambiguous`, exit 23), catching the wrong-board
         mistake.
      2. otherwise the FAMILY name, which ch32rv accepts.
         It resolves the real part from chip_id on attach, so the flash
         geometry comes from the silicon rather than from our guess.

    There is deliberately no "some other part of the same series" fallback.
    ch32rv drives the FLASH controller directly and takes page/erase geometry
    from the named part, so naming a sibling of a different size would be a
    real hazard:
    CH32V006F4U6 is a 16K part and its nearest known sibling CH32V006E8R6 is
    62K. The family name avoids the guess entirely.

    None means ch32rv's database has no name for the series (as of ch32rv
    0.8.0 exactly the seven unreleased series V205/V407/V467/X305/X315/M030/
    M103): its menu entries get the SERIES name as --chip. ch32rv does not know it, so an upload attempted
    anyway stops with `target-not-in-db` (exit 20) before writing anything,
    and starts working the day a ch32rv that knows the chip is bundled.

    Not `auto`: that is "detect whatever is attached and write to it", so a
    V205 image went onto an attached V203 (measured 2026-10-01, ch32rv 0.14.0:
    `--chip auto` exit 0 and flashed, `--chip CH32V205` exit 20). The monitor
    keys do get `auto` - see gen_board.
    """
    skus, series_to_family, families = vocab
    if part in skus:
        return part
    if series in series_to_family:
        return series_to_family[series]
    return series if series in families else None


def gen_irqns(variant: str, entries: list) -> str:
    """Interrupt numbers for one startup variant, derived from the same table
    that builds the vector list: slot index == IRQ number."""
    out = [
        "/* DO NOT EDIT - machine generated by tools/generate/generate.py",
        f" * source: tools/generate/interrupts/interrupts.csv (variant {variant})",
        " * Slot index in the vector table == interrupt number for PFIC. */",
        "#pragma once",
        "",
    ]
    width = max((len(h) for h in entries if h), default=0)
    for slot, handler in enumerate(entries, start=1):
        if handler:
            name = handler.removesuffix("_Handler").removesuffix("_IRQHandler")
            out.append(f"#define CH32RV_IRQN_{name:<{width}} {slot}")
    return "\n".join(out) + "\n"


# EXTI vectors are grouped two different ways: EXTI7_0 / EXTI15_8 on the small
# parts, EXTI0..EXTI4 plus EXTI9_5 / EXTI15_10 elsewhere. Derive both the
# handler names and the lines each one covers from the vector table.
EXTI_RANGE_RE = re.compile(r"^EXTI(\d+)_(\d+)_IRQHandler$")
EXTI_SINGLE_RE = re.compile(r"^EXTI(\d+)_IRQHandler$")
# Pin bits that have an EXTI line. 16 on the F1-style parts (AFIO_EXTICR1-4 cover
# lines 0..15). X033/X035 have 24-bit ports and route bits 16..23 through the
# EXTI25_16 vector; their two 2-bit-field EXTICR words cover 32 lines, so the
# same wiring_interrupts.c path serves them once the layout is per variant
# (2026-09-22: PC16/PC17 EXTI on CH32X035 counted 0 edges until this was lifted).
# X305 / X315 ports are 16 wide and their vectors stop at EXTI15_8.
EXTI_GPIO_LINES = {"x035": 24}
EXTI_GPIO_LINES_DEFAULT = 16


# Timer channels by pinout.csv's normalised columns (spelling=fixed): peripheral
# TIM<n>, role CH<k>, or CH<k>_ETR where one pad carries a channel and the
# external trigger under one signal - whatever the datasheet printed (TIM1_CH1,
# T1CH1, T1C1). Complementary outputs (CH<k>N) are skipped: driving one needs
# the break/dead-time setup that analogWrite() has no way to express.
PWM_PERIPHERAL_RE = re.compile(r"^TIM(\d+)$")
PWM_ROLE_RE = re.compile(r"^CH(\d)(?:_ETR)?$")
# Timers with output channels at a known base (ch32rv_registers.h): TIM1 the
# advanced one, TIM2..TIM5 general purpose, TIM8..TIM10 (V30x, V4x7, H41x)
# advanced or general by series, TIM11 / TIM12 (H41x) general. TIM6/7 are
# basic (no channels).
# analogWrite() still needs the timer in the variant's CH32RV_TIMER_TABLE; a
# pad on a timer the series lacks there falls back to a digital level.
PWM_TIMERS = (1, 2, 3, 4, 5, 8, 9, 10, 11, 12)


def load_pwm_pins(tables: pathlib.Path) -> dict:
    """part -> {(port, bit): (timer, channel, af)}.

    The default route only (af None), plus the af-N routes of the per-pin
    families, where af is the function number the pad has to be set to. One
    pad, one timer: where a pad offers two, the lower timer number wins, so
    adding a timer never moves a pad that already had PWM (TIM8..10, added
    last, only take pads TIM1..5 leave)."""
    _, functions = load_pin_functions(tables)
    out: dict = {}
    plain: dict = {}          # part -> pads that already have a plain CH<k>
    for r in functions:
        af = route_af_value(r["route"])
        if r["route"] not in ("default", "main") and af is None:
            continue
        pm_ = PWM_PERIPHERAL_RE.match(r.get("peripheral", ""))
        rm_ = PWM_ROLE_RE.match(r.get("role", ""))
        if not (pm_ and rm_):
            continue
        timer, channel = int(pm_.group(1)), int(rm_.group(1))
        if timer not in PWM_TIMERS or not 1 <= channel <= 4:
            continue
        pm = PAD_PORT_RE.match(r["pad"])
        if not pm:
            continue
        key = (pm.group(1), int(pm.group(2)))
        shared = rm_.group(0).endswith("_ETR")
        # A channel that shares its pad with a timer's ETR (CH1_ETR) never displaces
        # a plain channel on the same pad (CH32M030 PC0: TIM1 CH4 and TIM3 CH1_ETR).
        seen = plain.setdefault(r["part_number"], set())
        if shared and key in seen:
            continue
        have = out.get(r["part_number"], {}).get(key)
        if have and have[2] is None and af is not None:
            continue          # a default route beats an af-N one
        if have and (have[2] is None) == (af is None) and have[0] <= 3 < timer:
            continue          # TIM4/TIM5 never displace TIM1..3
        if have and have[0] <= 5 < timer:
            continue          # TIM8..10 (added later) never displace TIM1..5, by any route
        if have and have[0] <= 10 < timer:
            continue          # nor TIM11 / TIM12 (H41x, added after them) TIM1..10
        if not shared:
            seen.add(key)
        out.setdefault(r["part_number"], {})[key] = (timer, channel, af)
    return out


# Every way a pad reaches a timer, on every route (CH32RV_TIMER_PADS, the core's
# ch32rv_timer_pad_find): a channel (CH<k>, CH<k>_ETR counts as CH<k>), its
# complementary output (CH<k>N) and the break input (BKIN; BK on the per-pin
# families). ETR alone and BKIN2 are not listed: nothing in the core drives them.
TIMER_PAD_ROLE_RE = re.compile(r"^(?:CH(\d)(N)?(_ETR)?|(BKIN|BK)|(ETR))$")
TIMER_PAD_CH, TIMER_PAD_CHN, TIMER_PAD_BKIN, TIMER_PAD_ETR = 0, 1, 2, 3


# Where device-data's timer routes are wrong, measured and checked against the
# EVT headers; each is to go upstream and leave here when device-data has it.
# None now: CH32V103 TIM2's remap 1 / 2 / 3 (the F1 layout, PCFR1 TIM2_RM = 1
# left PB10 silent on the bench) is device-data's since 1af6898 (2026-11-17).
# series -> timer -> {((port, bit), channel): routes}; the series' rows of that
# timer off the default route are replaced by these.
TIMER_ROUTE_FIXES: dict = {}


def load_timer_pads(tables: pathlib.Path) -> dict:
    """part -> {((port, bit), timer, channel, role, route)}, every route as
    pinout.csv names it (default, remap-N, af-N). channel is 0 for BKIN and
    ETR; a pad named CHx_ETR is both its channel and the ETR."""
    _, functions = load_pin_functions(tables)
    out: dict = {}
    for r in functions:
        pm_ = PWM_PERIPHERAL_RE.match(r.get("peripheral", ""))
        rm_ = TIMER_PAD_ROLE_RE.match(r.get("role", ""))
        if not (pm_ and rm_):
            continue
        timer = int(pm_.group(1))
        if timer not in PWM_TIMERS:
            continue
        if rm_.group(4):
            channel, role = 0, TIMER_PAD_BKIN
        elif rm_.group(5):
            channel, role = 0, TIMER_PAD_ETR
        else:
            channel = int(rm_.group(1))
            role = TIMER_PAD_CHN if rm_.group(2) else TIMER_PAD_CH
            if not 1 <= channel <= 4:
                continue
        pm = PAD_PORT_RE.match(r["pad"])
        if not pm:
            continue
        key = (pm.group(1), int(pm.group(2)))
        fixes = TIMER_ROUTE_FIXES.get(r.get("series", ""), {}).get(timer)
        if fixes is not None and r["route"] != "default":
            if role == TIMER_PAD_CH:
                for route in fixes.get((key, channel), ()):
                    out.setdefault(r["part_number"], set()).add(
                        (key, timer, channel, role, route))
            continue
        out.setdefault(r["part_number"], set()).add(
            (key, timer, channel, role, r["route"]))
        if rm_.group(3):
            out[r["part_number"]].add((key, timer, 0, TIMER_PAD_ETR, r["route"]))
        if fixes is not None and role == TIMER_PAD_CH:
            for route in fixes.get((key, channel), ()):
                out[r["part_number"]].add((key, timer, channel, role, route))
    return out


TIMER_REMAP_SELECTOR_RE = re.compile(r"^afio-tim(\d+)-(?:rm|remap)$")


def load_timer_remap_fields(tables: pathlib.Path) -> dict:
    """(series, timer) -> [(register, bit)], LSB first: the AFIO field that
    moves a timer's pads (routes.csv), as load_remap_fields() reads the
    serial ones."""
    out: dict = {}
    for r in read_table(tables, "routes.csv",
                        ("series", "selector", "controller", "bits")):
        m = TIMER_REMAP_SELECTOR_RE.match(r["selector"])
        if not m or r["controller"] != "afio":
            continue
        key = (r["series"], int(m.group(1)))
        bits = []
        for entry in r["bits"].split(";"):
            if not entry:
                continue
            register, _, bit = entry.partition(":")
            bits.append((register, int(bit)))
        if key in out and out[key] != bits:
            raise SystemExit(f"{r['series']} {r['selector']}: routes.csv gives "
                             f"the selector two bit layouts")
        out[key] = bits
    return out


# AFIO_EXTICR layout per startup variant: (bits per EXTI field, fields per register).
# ch32-data afio_x0 / afio_v003 / afio_v00x and the CH32M030 EVT header have 2-bit
# fields (16 per 32-bit register); the L1/V1/V3 families have the STM32-F1 style
# 4-bit fields, 4 per register. Writing the F1 layout on a 2-bit part configures
# the wrong line (2026-09-22: PB3 EXTI on CH32X035 ended up selecting line 6).
# X3x5 is F1-style (device-data registers.csv: EXTI1 at 7:4, four EXTICR): it was
# listed with X035's 2-bit layout until 2026-11-12, when selfcheck's pin
# interrupts on CH32X315 fired on PA5 / PA6 / PA9 and never on PC9 / PD5 / PD7 -
# port A is 0 in either layout. tests/unit/test_board_layer.py checks this table
# against registers.csv.
EXTICR_LAYOUT = {
    "m030": (2, 16), "v003": (2, 16), "v00x": (2, 16), "x035": (2, 16),
    "h417": (4, 8),
}
EXTICR_LAYOUT_DEFAULT = (4, 4)


def exti_groups(variant: str, entries: list) -> list:
    """[(handler, mask)] of the EXTI vectors that reach GPIO lines, by mask."""
    groups = []
    for name in entries:
        if not name:
            continue
        m = EXTI_RANGE_RE.match(name)
        if m:
            hi, lo = int(m.group(1)), int(m.group(2))
            mask = ((1 << (hi + 1)) - 1) & ~((1 << lo) - 1)
        else:
            m = EXTI_SINGLE_RE.match(name)
            if not m:
                continue
            mask = 1 << int(m.group(1))
        mask &= (1 << EXTI_GPIO_LINES.get(variant, EXTI_GPIO_LINES_DEFAULT)) - 1
        if mask:
            groups.append((name, mask))
    groups.sort(key=lambda g: g[1])
    return groups


def gen_exti(variant: str, entries: list) -> str:
    groups = exti_groups(variant, entries)
    # The lines a vector reaches, not the EXTICR's room: V00x's one EXTI7_0
    # takes bits 0..7, and attachInterrupt()'s two tables were 16 long (64 B
    # of RAM on a 2 KB V003 that no pin could use).
    covered = 0
    for _, mask in groups:
        covered |= mask
    lines = covered.bit_length()

    out = [
        "/* DO NOT EDIT - machine generated by tools/generate/generate.py",
        f" * source: tools/generate/interrupts/interrupts.csv (variant {variant})",
        " * EXTI vector grouping: handler name and the pin bits it covers. */",
        "#pragma once",
        "",
        f"#define CH32RV_EXTI_GROUP_COUNT {len(groups)}",
        "/* Pin bits whose EXTI line a vector here reaches (bits 0 .. this - 1). */",
        f"#define CH32RV_EXTI_LINES {lines}",
        "",
        "/* AFIO_EXTICR field layout: bits per EXTI line and lines per register. */",
        f"#define CH32RV_EXTICR_FIELD_BITS {EXTICR_LAYOUT.get(variant, EXTICR_LAYOUT_DEFAULT)[0]}",
        f"#define CH32RV_EXTICR_FIELDS_PER_REG {EXTICR_LAYOUT.get(variant, EXTICR_LAYOUT_DEFAULT)[1]}",
        "",
        "/* X(handler, mask, irqn) for every EXTI vector this variant has. */",
        "#define CH32RV_EXTI_GROUPS(X) \\",
    ]
    for name, mask in groups:
        irq = "CH32RV_IRQN_" + name.removesuffix("_IRQHandler")
        out.append(f"    X({name}, 0x{mask:08x}u, {irq}) \\")
    out.append("    /* end */")
    return "\n".join(out) + "\n"


def timer_pad_block(series: str, parts: list, union: list, timer_pads: dict,
                    timer_remaps: dict, timer_caps: dict, candidates: dict,
                    handlers: list, pwm_pads: dict, reserved: set) -> list:
    """CH32RV_TIMER_PADS and its companions (CH32RVTimer.h, ch32rv_timer_pad.c).

    Every pad a managed timer reaches, on every route the core can select: an
    AFIO remap value of the timer (one field moves all of a timer's pads), or
    on the per-pin families the pad's function number. Like the default PWM
    table, one header serves the whole series: a (timer, channel, role,
    route) whose pads differ between part numbers - beyond a package simply
    not bonding one - is left out, so a sketch built for ANY never lands on
    another pad by package."""
    per_pin = series in PER_PIN_AF_SERIES
    present = set(union)
    by_key: dict = {}          # (timer, channel, role, route value) -> part -> pads
    for pn in parts:
        for pad, timer, channel, role, route in timer_pads.get(pn, ()):
            value = route_af_value(route) if per_pin else route_remap_value(route)
            if value is None or pad not in present or timer not in timer_caps:
                continue
            cap = timer_caps[timer]
            if role == TIMER_PAD_CHN and not cap["complementary"]:
                continue
            if role == TIMER_PAD_BKIN and cap["kind"] != "advanced":
                continue
            if role in (TIMER_PAD_CH, TIMER_PAD_CHN) and channel > cap["channels"]:
                continue
            if not per_pin and value and (series, timer) not in timer_remaps:
                continue          # a remap the core has no field for
            by_key.setdefault((timer, channel, role, value), {}).setdefault(
                pn, set()).add(pad)
    entries = set()
    for key, per_part in by_key.items():
        sets = [s for s in per_part.values() if s]
        if any(not (a <= b or b <= a) for a in sets for b in sets):
            continue              # the route moves to other pads by package
        for pad in set().union(*sets):
            entries.add((pad,) + key)

    def pin_of(pad):
        port, bit = pad
        return ((PORTS.index(port) + PIN_PORT_FIRST) << 5) | bit

    def preference(e):
        pad, timer, channel, role, value = e
        default = pwm_pads.get(pad)
        first = (default is not None and role == TIMER_PAD_CH and
                 (default[0], default[1]) == (timer, channel) and
                 (value == default[2] if per_pin else value == 0))
        # analogWrite()'s pad first, then: no remap (the timer's other pads
        # stay), a channel before its complementary output, the lower timer.
        return (pin_of(pad), not first, value != 0 and not per_pin, role, timer,
                channel, value)

    ordered = sorted(entries, key=preference)
    out = []
    if not ordered:
        return out
    out.append("/* ---- Timer pads (CH32RVTimer.h ch32rv_timer_pad_find): every pad a")
    out.append(" * timer reaches, on every route the core can select. Fields: pad,")
    out.append(" * timer, channel | role << 4 (role 0 CHx, 1 CHxN, 2 BKIN with channel")
    out.append(" * 0), route: " + ("the pad's alternate-function number." if per_pin else
                                  "the value of the timer's AFIO remap field."))
    out.append(" * A pad's entries are in the order analogWrite() tries them: its")
    out.append(" * default PWM first. ---- */")
    out.append(f"#define CH32RV_TIMER_PAD_COUNT {len(ordered)}")
    out.append("#define CH32RV_TIMER_PADS { \\")
    for pad, timer, channel, role, value in ordered:
        out.append(f"    {{ {pad_name(*pad)}, {timer}, {channel | role << 4:#04x}, {value} }}, \\")
    out.append("}")
    # The timers analogWrite() may take: not the TIM4 / TIM5 kept for tone()
    # and Servo (the default PWM table leaves them out the same way).
    pwm_mask = sum(1 << t for t in timer_caps if t not in reserved)
    out.append(f"#define CH32RV_PWM_TIMER_MASK {pwm_mask:#x}u")
    if not per_pin:
        fields = sorted((t, bits) for (s, t), bits in timer_remaps.items()
                        if s == series and t in timer_caps)
        if fields:
            out.append("/* The AFIO field each timer's route is written to: PCFR1 bit n,")
            out.append(" * 0x80 | n for PCFR2, least significant bit first; 0xff unused. */")
            out.append(f"#define CH32RV_TIMER_REMAP_COUNT {len(fields)}")
            out.append("#define CH32RV_TIMER_REMAPS { \\")
            for timer, bits in fields:
                if len(bits) > 4:
                    raise SystemExit(f"{series}: TIM{timer}'s remap field has "
                                     f"{len(bits)} bits, the table holds 4")
                codes = [(0x80 if reg == "PCFR2" else 0) | bit for reg, bit in bits]
                if any(reg not in ("PCFR1", "PCFR2") for reg, _ in bits):
                    raise SystemExit(f"{series}: TIM{timer}'s remap field is "
                                     f"outside PCFR1 / PCFR2")
                codes += [0xFF] * (4 - len(codes))
                out.append(f"    {{ {timer}, {{ " + ", ".join(f"{c:#04x}" for c in codes)
                           + " } }, \\")
            out.append("}")
    # The capture / compare vector of the timers whose update interrupt has a
    # vector of its own (the advanced ones); the others share one vector.
    cc = []
    for timer in sorted(timer_caps):
        if candidates[timer].endswith("_UP_IRQHandler"):
            handler = f"TIM{timer}_CC_IRQHandler"
            if handler in handlers:
                cc.append((timer, handler))
    if cc:
        out.append("/* Capture / compare vectors apart from the update one:")
        out.append(" * CH32RV_TIMER_CC_TABLE(X) X(number, IRQ, handler). */")
        out.append("#define CH32RV_TIMER_CC_TABLE(X) \\")
        for i, (timer, handler) in enumerate(cc):
            suffix = " \\" if i + 1 < len(cc) else ""
            out.append(f"    X({timer}, CH32RV_IRQN_TIM{timer}_CC, {handler}){suffix}")
    out.append("")
    return out


def gen_pins(series: str, rows: list, pads: dict, adc: dict, uarts: dict,
             i2cs: dict, spis: dict, dacs: dict, pwm: dict, handlers: list,
             remap: dict, route_alts: dict = None,
             wide_by_family: dict = {},
             timers_by_family: dict = {},
             forbidden: dict = {}, clock_enables: dict = {},
             adc_all: dict = {}, adc_bases: dict = {}, cores: dict = {},
             esig: dict = {}, timer_pads: dict = {},
             timer_remaps: dict = {}, uart_dma: dict = {}, argb: dict = {},
             sdio: dict = {}, gpio_speed: dict = {}) -> str:
    """Variant pin map for one series (ADR-0010)."""
    parts = sorted(r["part_number"] for r in rows)

    # The board's clock-enable map. A board spanning two families (none does
    # today, since CH32V203CCT6 is its own board) would have to agree.
    clken: dict = {}
    for family in sorted({r.get("family", "") for r in rows}):
        for name, pair in clock_enables.get(family, {}).items():
            if name in clken and clken[name] != pair:
                raise SystemExit(f"{series}: families disagree on the clock "
                                 f"enable for {name}: {clken[name]} vs {pair}")
            clken[name] = pair

    def clken_defines(prefix: str, *names) -> list:
        """#defines for the first of `names` the family has, or an error:
        an instance the header advertises must be one the core can clock."""
        for name in names:
            if name in clken:
                addr, mask = clken[name]
                return [f"#define {prefix}_CLKEN_ADDR {addr:#010x}u",
                        f"#define {prefix}_CLKEN_MASK {mask:#010x}u"]
        raise SystemExit(f"{series}: clock_enables.csv has no row for "
                         f"{'/'.join(names)}, which the pin map uses")

    def alternatives(kind: str, index, route: str, roles: tuple) -> list:
        """Comment naming the pads device-data offers and this file did not.

        Silence here used to mean "there was only one pad", and that was wrong
        often enough to matter: on the af-N families the selector is per pin,
        so a role commonly has two or three pads and the loader kept whichever
        came last in the CSV. Writing the others down makes the pick reviewable
        in the diff instead of invisible.
        """
        if not route_alts:
            return []
        lines = []
        for role in roles:
            found = []
            for part in parts:
                for pad in route_alts.get((kind, part, index, route, role), []):
                    if pad not in found:
                        found.append(pad)
            if len(found) > 1:
                names = ", ".join(pad_name(*pad) for pad in found)
                lines.append(f"/* device-data lists {names} for {role} on this route;")
                lines.append(" * the selection rule picked the one above (never a debug")
                lines.append(" * or strap pad, prefer a pad on every part, else table")
                lines.append(" * order - see resolve_pin_candidates). */")
        return lines
    per_part = [pads.get(pn, set()) for pn in parts]
    union = sorted(set().union(*per_part)) if per_part else []
    if not union:
        raise SystemExit(f"{series}: no GPIO pads resolved from device-data")
    common = sorted(set.intersection(*[set(s) for s in per_part]))

    unusable = []
    for eid, spec in UNUSABLE_PADS.items():
        if series in spec["series"]:
            unusable.append((eid, spec))
    behavioral = [(eid, spec) for eid, spec in BEHAVIORAL_ERRATA.items()
                  if series in spec["series"]]

    def num(port: str, bit: int) -> int:
        return ((PORTS.index(port) + PIN_PORT_FIRST) << 5) | bit

    hi = max(num(p, b) for p, b in union)
    # pin_size_t is uint8_t and 0xFF is NOT_A_PIN.
    assert hi < 0xFF, f"{series}: pin {hi} does not fit below NOT_A_PIN"
    width = max(len(pad_name(p, b)) for p, b in union)

    out = [
        "/* DO NOT EDIT - machine generated by tools/generate/generate.py",
        f" * {SOURCE_LINE}",
        " *",
        f" * {series} pin map: the union of all {len(parts)} part numbers in the",
        " * series, so the same header serves the ANY menu entry and every SKU.",
        " *",
        " * Pin numbers are port-encoded (ADR-0010): pin = ((port + 2) << 5) | bit,",
        " * so PA0 is 64; 0..63 are left for a product board's printed numbers.",
        " * Every pin number is below NUM_DIGITAL_PINS, but the valid set is",
        " * SPARSE: 0..NUM_DIGITAL_PINS-1 has gaps, so test with",
        " * digitalPinIsValid(pin). CH32RV_GPIO_COUNT is the number of pads.",
        " *",
        " * A pad missing from a given package is left unbonded: writing it only",
        " * touches a register bit with nothing attached, which is harmless.",
    ]
    for eid, spec in unusable:
        out.append(" *")
        for line in textwrap.wrap(f"Exception, errata {eid}: {spec['note']}", 72):
            out.append(f" * {line}")
    for eid, spec in behavioral:
        out.append(" *")
        for line in textwrap.wrap(f"Behaviour, errata {eid}: {spec['note']}", 72):
            out.append(f" * {line}")
    out += [" */", "#pragma once", "", '#include <stdint.h>   /* uint8_t: A0, SDA, MOSI and the like are constants */', '#include "internal/ch32rv_pins.h"', ""]

    out.append(f"#define CH32RV_VARIANT_{series} 1")
    out.append(f'#define CH32RV_SERIES_NAME "{series}"   /* CH32RV.getChipModel() */')
    # The QingKe core, from index/series.csv, so the core can branch on what the
    # silicon does rather than on a list of part names - Arduino.h picks the CSR
    # that holds the interrupt enable by it, because QingKe V4 traps mstatus in the
    # U mode these parts run sketches in (X035, L103, V307; 2026-09-22/23). A
    # dual-core series names both.
    for token in [t.strip() for t in cores.get(series, "").split("+") if t.strip()]:
        out.append("#define CH32RV_CORE_" + re.sub(r"[^A-Z0-9]+", "_", token.upper()) + " 1")
    out.append("")

    # --- peripheral clock enables ---
    out.append("/* ---- peripheral clock enables (clock_enables.csv) ----")
    out.append(" * The RCC register that turns each block on, and the bit. Per family,")
    out.append(" * because it differs: CH32V006 has USART2 on the APB2 register at bit 13")
    out.append(" * where the F1-style parts have it on APB1 bit 17. Use through")
    out.append(" * ch32rv_clock_enable(NAME) / ch32rv_clock_disable(NAME). ---- */")
    for name in sorted(clken):
        addr, mask = clken[name]
        ident = re.sub(r"[^A-Za-z0-9]", "_", name)
        out.append(f"#define CH32RV_CLKEN_{ident}_ADDR {addr:#010x}u")
        out.append(f"#define CH32RV_CLKEN_{ident}_MASK {mask:#010x}u")
    gpio = {n: clken[n] for n in clken if re.fullmatch(r"GPIO[A-H]", n)}
    if gpio:
        addrs = {a for a, _ in gpio.values()}
        base_bit = None
        for n, (a, m) in gpio.items():
            bit = m.bit_length() - 1
            b0 = bit - (ord(n[-1]) - ord("A"))
            if base_bit is None:
                base_bit = b0
            elif base_bit != b0:
                raise SystemExit(f"{series}: GPIO clock enables are not contiguous")
        if len(addrs) != 1:
            raise SystemExit(f"{series}: GPIO clock enables span registers")
        out.append("/* The ports share one register, PA at _BIT0 and the rest contiguous. */")
        out.append(f"#define CH32RV_CLKEN_GPIO_ADDR {addrs.pop():#010x}u")
        out.append(f"#define CH32RV_CLKEN_GPIO_BIT0 {base_bit}")
    out.append("")

    out.append(f"/* ---- GPIO pads: {len(union)} in the series, "
               f"{len(common)} of them on every part ---- */")
    for port, bit in union:
        out.append(f"#define {pad_name(port, bit):<{width}} "
                   f"CH32RV_PIN({PORTS.index(port)}, {bit:2d})")
    out.append("")

    def mask_block(name: str, pads_set, comment: str):
        out.append(comment)
        for port in PORTS:
            mask = 0
            for p, b in pads_set:
                if p == port:
                    mask |= 1 << b
            absent = "" if mask else "   /* port absent */"
            out.append(f"#define CH32RV_{name}_{port} 0x{mask:08x}u{absent}")
        out.append(f"#define CH32RV_{name}(port) ( \\")
        for i, port in enumerate(PORTS):
            out.append(f"    (port) == {i} ? CH32RV_{name}_{port} : \\")
        out.append("    0u)")
        out.append("")

    def sku_mask_block():
        """CH32RV_PORT_MASK_*, narrowed to the selected part number.

        The variant header serves the whole series, but which pads are bonded
        out is a property of the package, not the series - CH32V003J4M6 (SOP8)
        has 6 GPIO where the series union has 18. platform.txt already defines
        ARDUINO_<part> from build.board, so the package is knowable at compile
        time; nothing read it before, and digitalPinIsValid() answered for the
        union no matter which part number was selected. (Since 2026-10-01 the
        part is CH32RV_PART_<part>, from build.part; ARDUINO_<board> no longer
        moves with the menu.)

        The ANY menu entry sets CH32RV_PART_ANY, which matches no branch here
        and falls through to the union - correct, because ANY promises nothing
        about the package. Parts that bond the same pads share one branch.
        """
        present = [port for port in PORTS
                   if any(p == port for p, _ in union)]

        def masks_for(pad_set) -> tuple:
            out_masks = []
            for port in present:
                mask = 0
                for p, b in pad_set:
                    if p == port:
                        mask |= 1 << b
                out_masks.append(mask)
            return tuple(out_masks)

        out.append("/* Bit n set = P<port>n is bonded out.")
        out.append(" *")
        out.append(" * Selecting a part number narrows this to that package;")
        out.append(" * the ANY menu entry falls through to the union over the")
        out.append(" * whole series. See docs/dev/board-layer-rules.ja.md. */")
        for port in PORTS:
            if port not in present:
                out.append(f"#define CH32RV_PORT_MASK_{port} 0x00000000u"
                           f"   /* port absent */")

        groups: dict = {}
        for part in parts:
            groups.setdefault(masks_for(pads.get(part, set())), []).append(part)
        for i, (values, members) in enumerate(groups.items()):
            guard = "#if" if i == 0 else "#elif"
            cond = " || ".join(f"defined(CH32RV_PART_{m})" for m in members)
            out.append(f"{guard} {cond}")
            for port, mask in zip(present, values):
                out.append(f"#define CH32RV_PORT_MASK_{port} 0x{mask:08x}u")
        out.append("#else   /* ANY, or a board that sets no part: the series union */")
        for port, mask in zip(present, masks_for(union)):
            out.append(f"#define CH32RV_PORT_MASK_{port} 0x{mask:08x}u")
        out.append("#endif")
        out.append("#define CH32RV_PORT_MASK(port) ( \\")
        for i, port in enumerate(PORTS):
            out.append(f"    (port) == {i} ? CH32RV_PORT_MASK_{port} : \\")
        out.append("    0u)")
        out.append("")

    sku_mask_block()
    mask_block("PORT_COMMON_MASK", common,
               "/* Bit n set = P<port>n is bonded out on EVERY part in the series,\n"
               " * i.e. the pins a sketch built for the ANY menu entry can rely on. */")

    if unusable:
        pins = []
        for eid, spec in unusable:
            for port, bit in spec["pads"]:
                pins.append(f"CH32RV_PIN({PORTS.index(port)}, {bit})"
                            f" /* {pad_name(port, bit)}, {eid} */")
        out.append("/* Register bits that must never be driven; see the errata note above. */")
        out.append(f"#define CH32RV_UNUSABLE_PIN_COUNT {len(pins)}")
        out.append("#define CH32RV_UNUSABLE_PINS { \\")
        for s in pins:
            out.append(f"    {s}, \\")
        out.append("    }")
        out.append("")

    out.append(f"#define NUM_DIGITAL_PINS {hi + 1}   "
               f"/* every pin number is below this; not a pad count */")
    out.append(f"#define PINS_COUNT       NUM_DIGITAL_PINS")
    out.append(f"#define CH32RV_GPIO_COUNT  {len(union)}   /* actual pads in the series */")
    out.append("")

    # --- analog ---
    channels: dict[int, tuple] = {}
    for pn in parts:
        for ch, padkey in adc.get(pn, {}).items():
            prev = channels.setdefault(ch, padkey)
            if prev != padkey:
                raise SystemExit(f"{series}: ADC1 channel {ch} maps to both "
                                 f"{prev} and {padkey} within the series")
    others: dict = {}
    for pn in parts:
        for (inst, ch), padkey in adc_all.get(pn, {}).items():
            if inst == 1:
                continue
            prev = others.setdefault((inst, ch), padkey)
            if prev != padkey:
                raise SystemExit(f"{series}: ADC{inst} channel {ch} maps to "
                                 f"both {prev} and {padkey} within the series")
    reachable = set(channels.values())
    extra = {k: v for k, v in others.items() if v not in reachable}
    if channels:
        top = max(channels) + 1
        gaps = [c for c in range(top) if c not in channels]
        out.append(f"/* ---- ADC1 analog inputs ({len(channels)} channels) ---- */")
        if gaps:
            out.append(f"/* Channels {gaps} are not bonded out in this series. */")
        note = "   /* highest channel + 1; see the gaps above */" if gaps else ""
        out.append(f"#define NUM_ANALOG_INPUTS {top}{note}")
        # A<n> is a constant, not a macro, as on AVR and ESP32: a macro A8
        # rewrites any library's own A8 (LovyanGFX's colour types have an
        # A8() member). PIN_A<n> is the macro, for #ifdef.
        # A product board that prints A numbers of its own defines
        # CH32RV_BOARD_ANALOG_NAMES before this header and the names after it.
        out.append("#ifndef CH32RV_BOARD_ANALOG_NAMES")
        for ch in sorted(channels):
            port, bit = channels[ch]
            out.append(f"#define PIN_A{ch:<3} {pad_name(port, bit)}")
        for ch in sorted(channels):
            out.append(f"static const uint8_t A{ch} = PIN_A{ch};")
        out.append("#endif")
        out.append("#define CH32RV_PIN_TO_ADC_CHANNEL(p) ( \\")
        for ch in sorted(channels):
            port, bit = channels[ch]
            out.append(f"    (p) == {pad_name(port, bit)} ? {ch} : \\")
        if extra:
            out.append("    /* pads only another instance reaches; the "
                       "instance is below */ \\")
            for (inst, ch), (port, bit) in sorted(
                    extra.items(), key=lambda kv: (kv[0][0], kv[0][1])):
                out.append(f"    (p) == {pad_name(port, bit)} ? {ch} : \\")
        out.append("    NOT_AN_ANALOG_PIN)")
        out.append("#define CH32RV_ADC_CHANNEL_TO_PIN(c) ( \\")
        for ch in sorted(channels):
            port, bit = channels[ch]
            out.append(f"    (c) == {ch} ? {pad_name(port, bit)} : \\")
        out.append("    NOT_A_PIN)")
        out.append("")
    # The internal channels of the family most of the series' parts are on
    # (CH32V203 counts one CH32V205 part among its CH32V20x ones).
    fam_count: dict = {}
    for r in rows:
        fam_count[r.get("family", "")] = fam_count.get(r.get("family", ""), 0) + 1
    main_family = max(fam_count, key=fam_count.get) if fam_count else ""
    out.extend(adc_internal_defines(ADC_INTERNAL.get(main_family, {}), main_family))
    out.extend(pvd_defines(PVD.get(series, {})))
    sigs = {tuple(sorted(esig.get(r.get("family", ""), {}).items())) for r in rows}
    if len(sigs) == 1 and sigs != {()}:
        regs = dict(sigs.pop())
        if {"FLACAP", "UNIID1", "UNIID2", "UNIID3"} <= set(regs):
            out.append("/* ---- electronic signature (device-data esig.csv): CH32RV.getFlashChipSize()")
            out.append(" *      reads FLACAP (KiB), getUniqueId() UNIID1|UNIID2 (UNIID3 is not unique) ---- */")
            for name in ("FLACAP", "UNIID1", "UNIID2", "UNIID3"):
                out.append(f"#define CH32RV_ESIG_{name}_ADDR 0x{regs[name]:08x}u")
            out.append("")

    # --- ADC instances beyond ADC1 -------------------------------------
    # Only where they reach pads ADC1 cannot: CH32X305 and CH32X315. On every
    # other series the extra ADCs sit on the same pads as ADC1, so there is
    # nothing to name and nothing to emit - and wiring_analog.c keeps its
    # single-instance code path, byte for byte.
    if extra:
        families = {r.get("family", "") for r in rows}
        bases: dict = {}
        for family in families:
            for inst, base in adc_bases.get(family, {}).items():
                if bases.setdefault(inst, base) != base:
                    raise SystemExit(f"{series}: families disagree on the "
                                     f"ADC{inst} base address")
        instances = sorted({1} | {inst for inst, _ in extra})
        missing = [i for i in instances if i not in bases]
        if missing:
            raise SystemExit(f"{series}: register_blocks.csv has no base "
                             f"address for ADC{missing}; it is needed because "
                             f"those pads are unreachable through ADC1")
        out.append(f"/* ---- ADC2..{instances[-1]} analog inputs "
                   f"({len(extra)} more pads) ----")
        out.append(" * This series puts its ADCs on DISJOINT pads, so a pad")
        out.append(" * names an instance as well as a channel and A<n>, which")
        out.append(" * is ADC1's numbering, cannot reach these. analogRead()")
        out.append(" * takes the instance from CH32RV_PIN_TO_ADC_INSTANCE.")
        out.append(" * Bases are from device-data register_blocks.csv; the")
        out.append(" * register offsets are the same on every family. ---- */")
        out.append(f"#define CH32RV_ADC_INSTANCE_COUNT {len(instances)}")
        for inst in instances:
            if inst != 1:
                out.append(f"#define CH32RV_ADC{inst}_BASE {bases[inst]:#010x}u")
        out.append("/* { base, clock-enable register, clock-enable bit }, "
                   "ADC1 first. */")
        out.append("#define CH32RV_ADC_INSTANCES { \\")
        for inst in instances:
            out.append(f"    {{ CH32RV_ADC{inst}_BASE, CH32RV_CLKEN_ADC{inst}_ADDR, "
                       f"CH32RV_CLKEN_ADC{inst}_MASK }}, \\")
        out.append("    }")
        lines = [{i: ADC_DMA.get(f, {}).get(i) for i in instances} for f in families]
        if any(entry != lines[0] or None in entry.values() for entry in lines):
            raise SystemExit(f"{series}: dma.csv has no one DMA channel for each of ADC{instances}")
        out.append("/* { base, DMA channel, the channel's interrupt, the ADC's own }, ADC1 first (dma.csv). */")
        out.append("#define CH32RV_ADC_UNITS { \\")
        for inst in instances:
            dma, ch, cbase, flags, shift, request = lines[0][inst]
            out.append(f"    {{ CH32RV_ADC{inst}_BASE, CH32RV_DMA_LINE({dma}, {ch}, {cbase:#010x}u, {flags:#010x}u, "
                       f"{shift}u, {request}u), CH32RV_IRQN_DMA{dma}_Channel{ch}, CH32RV_IRQN_ADC{inst} }}, \\")
        out.append("    }")
        out.append("#define CH32RV_PIN_TO_ADC_INSTANCE(p) ( \\")
        for (inst, ch), (port, bit) in sorted(
                extra.items(), key=lambda kv: (kv[0][0], kv[0][1])):
            out.append(f"    (p) == {pad_name(port, bit)} ? {inst} : \\")
        out.append("    1)")
        out.append("")

    # --- dual ADC (ADC1 + ADC2): CH32RVAdcStream's simultaneous() / beginInterleaved() ---
    # On the parts with two ADCs or more (parts.csv adc_units; empty is unknown and counts as one), where every
    # family among them has the modes and an ADC2 at the same base. When only some parts of the series have them,
    # the defines are theirs alone (a build for ANY has none).
    def units(r):
        return int(r["adc_units"]) if (r.get("adc_units") or "").isdigit() else 0
    duals = [r for r in rows if units(r) >= 2]
    families = {r.get("family", "") for r in duals}
    if duals and all(f in ADC_DUAL and 2 in adc_bases.get(f, {}) for f in families):
        dual = {(ADC_DUAL[f][0], ADC_DUAL[f][1].get("regular_simultaneous"),
                 ADC_DUAL[f][1].get("fast_interleaved"), adc_bases[f][2],
                 ADC_DUAL[f][1].get("injected_simultaneous"), ADC_DUAL[f][1].get("slow_interleaved"),
                 ADC_DUAL[f][1].get("alternate_trigger")) for f in families}
        if len(dual) == 1:
            shift, simultaneous, interleaved, base2, injected, slow, alternate = dual.pop()
            if simultaneous is not None and interleaved is not None:
                out.append("/* ---- dual ADC: ADC2 converts with ADC1, its result in RDATAR's upper half")
                out.append(" *      (device-data adc_dual_modes.csv, register_blocks.csv, parts.csv adc_units) ---- */")
                some = len(duals) < len(rows)
                if some:
                    out.append("#if " + " || ".join(f"defined(CH32RV_PART_{r['part_number']})"
                                                    for r in sorted(duals, key=lambda r: r["part_number"])))
                if 2 not in {inst for inst, _ in extra}:
                    out.append(f"#define CH32RV_ADC2_BASE {base2:#010x}u")
                out.append(f"#define CH32RV_ADC_DUALMOD_SHIFT {shift}u")
                out.append(f"#define CH32RV_ADC_DUAL_REGULAR_SIMULTANEOUS {simultaneous}u")
                out.append(f"#define CH32RV_ADC_DUAL_FAST_INTERLEAVED {interleaved}u")
                if injected is not None:
                    out.append(f"#define CH32RV_ADC_DUAL_INJECTED_SIMULTANEOUS {injected}u")
                if slow is not None:
                    out.append(f"#define CH32RV_ADC_DUAL_SLOW_INTERLEAVED {slow}u")
                if alternate is not None:
                    out.append(f"#define CH32RV_ADC_DUAL_ALTERNATE_TRIGGER {alternate}u")
                if some:
                    out.append("#endif")
                out.append("")

    # --- default USART pins ---
    # Only emit an entry when every part in the series that has this USART puts
    # it on the same pads; otherwise a sketch built for ANY would target a pin
    # that moves between packages.
    agreed: dict = {}
    for index in sorted({i for pn in parts for i in uarts.get(pn, {})}):
        seen = [uarts[pn][index] for pn in parts
                if index in uarts.get(pn, {}) and
                {"TX", "RX"} <= set(uarts[pn][index])]
        if seen and all(v == seen[0] for v in seen) and len(seen) == len(parts):
            agreed[index] = seen[0]
    # The core drives serial from interrupts, so a USART is only usable when the
    # startup variant actually has a handler slot for it. The handler is named
    # USARTn_IRQHandler on some families and UARTn_IRQHandler on others, so take
    # the name from the vector table instead of guessing.
    handler_of = {}
    for name in handlers:
        if not name:
            continue
        m = re.match(r"^U(?:S)?ART(\d+)_IRQHandler$", name)
        if m:
            handler_of.setdefault(int(m.group(1)), name)
    chosen = choose_uarts(series, parts, uarts, handler_of, remap, forbidden)
    with_default = dict(chosen)
    chosen.update(without_default(series, parts, uarts, remap, "usart", ("TX", "RX"),
                                  chosen, {i for i in SERIAL_BASES if i in handler_of}))
    dma_lines: dict = {}
    for family in sorted({r.get("family", "") for r in rows}):
        dma_lines = {k: v for k, v in uart_dma.get(family, {}).items() if k != "mux"}
        if "mux" in uart_dma.get(family, {}) and chosen:
            out.append("/* DMAMUX: which request each DMA channel takes (CH32H41x). */")
            out.append(f"#define CH32RV_DMAMUX_BASE {uart_dma[family]['mux']:#010x}u")
            out.append("")
    speeds = {gpio_speed[f] for f in {r.get("family", "") for r in rows} if f in gpio_speed}
    if len(speeds) > 1:
        raise SystemExit(f"{series}: families disagree on GPIOx_SPEED's offset")
    if speeds:
        out.append("/* Pads take their output speed from GPIOx_SPEED, two bits a pad (00 10 MHz,")
        out.append(" * 01 50, 10 100, 11 180 MHz; ch32rv_gpio_set_speed()). */")
        out.append(f"#define CH32RV_GPIO_SPEED_OFFSET {speeds.pop():#04x}u")
        out.append("")
    if series in PER_PIN_AF_SERIES:
        out.append("/* Pads take their alternate function one by one (AFIO GPIOx_AFLR /")
        out.append(" * AFHR); a route's value below is that function number. */")
        out.append("#define CH32RV_GPIO_PER_PIN_AF 1")
        out.append("")
    if chosen:
        out.append("/* ---- USART pins (device-data; one route per USART, chosen for")
        out.append(" *      the whole series - see choose_uarts in generate.py) ---- */")
        for index, (coverage, route, pads) in sorted(chosen.items()):
            mis = misfits(series, parts, uarts, "usart", ("TX", "RX"), index, route, forbidden)
            if route is not None and mis:
                where = ("on every part" if coverage == len(parts)
                         else f"on {coverage} of {len(parts)} parts")
                out.extend(misfit_comment(f"USART{index}", route, where, mis))
                emit_misfit_defaults(out, f"SERIAL{index}", ("TX", "RX"), series, parts,
                                     uarts, remap, "usart", index, UART_ROUTE_ORDER,
                                     forbidden, route, pads, mis)
            elif route is None:
                out.append(f"/* USART{index}: no default route for the whole series (its pads")
                out.append(" * move between packages, or sit on debug / strap pads). With a")
                out.append(" * part number selected it may have one below; otherwise begin()")
                out.append(" * has to name the pins. */")
            else:
                tx, rx = pads
                where = ("on every part" if coverage == len(parts)
                         else f"on {coverage} of {len(parts)} parts")
                out.append(f"/* USART{index}: route {route}, {where} */")
                out.extend(usb_note(pads, parts))
                out.append(f"#define CH32RV_SERIAL{index}_TX {pad_name(*tx)}")
                out.append(f"#define CH32RV_SERIAL{index}_RX {pad_name(*rx)}")
                out.extend(alternatives("uart", index, route, ("TX", "RX")))
            name = handler_of[index]
            out.append(f"#define CH32RV_SERIAL{index}_HANDLER {name}")
            out.extend(clken_defines(f"CH32RV_SERIAL{index}",
                                     f"USART{index}", f"UART{index}"))
            out.append(f"#define CH32RV_SERIAL{index}_IRQ "
                       f"CH32RV_IRQN_{name.removesuffix('_IRQHandler')}")
            # The DMA channels of its receive and transmit (device-data
            # dma.csv; H41x: DMAMUX_UART_CHANNELS): HardwareSerial's buffers
            # of setRxBufferSize() / setTxBufferSize() (internal/ch32rv_dma.h).
            for role, spec in sorted(dma_lines.get(index, {}).items()):
                dma, ch, cbase, flags, shift, request = spec
                out.append(f"#define CH32RV_SERIAL{index}_DMA_{role} CH32RV_DMA_LINE({dma}, {ch}, "
                           f"{cbase:#010x}u, {flags:#010x}u, {shift}u, {request}u)")
            value = route_remap_value(route) if route else 0
            bits = remap.get((series, "usart", index))
            if series in PER_PIN_AF_SERIES:
                # No AFIO field: the mask is 0 and the value is the function
                # number begin() writes into each pad's AFR nibble.
                out.append(f"#define CH32RV_SERIAL{index}_REMAP_MASK 0x00000000u")
                if route is not None and not mis:
                    out.append(f"#define CH32RV_SERIAL{index}_REMAP_VAL  "
                               f"0x{route_af_value(route):08x}u")
            elif value is None:
                out.append(f"/* NOTE: route {route} is not an AFIO remap and this")
                out.append(" * series has no per-pin selector: it cannot be selected. */")
            elif bits:
                # Emitted for the default route (value 0) too, so begin()
                # writes the field rather than assuming it. Re-initialising a
                # port back onto its default pins is ordinary use, and "leave
                # the field alone" makes that a no-op that silently keeps the
                # previous route - which is exactly how the uart_scan sweep
                # ended up driving every route out of one pad.
                #
                # One macro pair per register the field spans. PCFR2 is not
                # cosmetic: where the field crosses into it, writing PCFR1
                # alone lands on a different route.
                for register, (mask, val) in sorted(
                        remap_mask_value(bits, value).items()):
                    suffix = "" if register == "PCFR1" else "2"
                    out.append(f"#define CH32RV_SERIAL{index}_REMAP{suffix}_MASK "
                               f"0x{mask:08x}u")
                    if route is not None and not mis:   # else per part, below
                        out.append(f"#define CH32RV_SERIAL{index}_REMAP{suffix}_VAL  "
                                   f"0x{val:08x}u")
            elif value:
                out.append(f"/* NOTE: route {route} needs an AFIO remap but device-data")
                out.append(f" * has no AFIO field for USART{index} in this series. */")
            emit_instance_routes(out, f"SERIAL{index}", ("TX", "RX"), series, parts,
                                 uarts, remap, "usart", index, UART_ROUTE_ORDER,
                                 forbidden, route is not None)
            # CTS, RTS and CK, one table each, by the route they belong to
            # (HardwareSerial's setHwFlowCtrlMode(), UsartSPI's clock).
            for role in ("CTS", "RTS", "CK"):
                if any(role in e for pn in parts
                       for (i, _r), e in UART_FLOW.get(pn, {}).items() if i == index):
                    emit_instance_routes(out, f"SERIAL{index}_{role}", (role,), series,
                                         parts, UART_FLOW, remap, "usart", index,
                                         UART_ROUTE_ORDER, forbidden, True,
                                         mark_absent=False)
        # TX / RX: the pads of the first USART's default route, in the shape
        # arduino-esp32's pins_arduino.h has them (TX, RX next to SDA, SCL, SS
        # ...). With every USART on AUTO that is where Serial.begin() without
        # pins lands (ch32rv_instances.h); like SDA / SCL they are a fact about
        # the chip, not a claim about how a board is wired.
        first = min(with_default)
        out.append("/* Arduino's standard names for the first USART's default pads. */")
        # A part with no default route (emit_misfit_defaults) gets no PIN_*
        # and no constant: begin() has to name the pins there.
        out.append(f"#if !defined(PIN_SERIAL_TX) && defined(CH32RV_SERIAL{first}_TX)")
        out.append(f"#define PIN_SERIAL_TX CH32RV_SERIAL{first}_TX")
        out.append(f"#define PIN_SERIAL_RX CH32RV_SERIAL{first}_RX")
        out.append("#endif")
        # TX / RX ... SS are constants, as on AVR and ESP32, not macros: a
        # macro MOSI rewrites a library's own parameter named MOSI
        # (Adafruit_ST7796S). The PIN_* names are the macros, for #ifdef.
        out.append("#if defined(PIN_SERIAL_TX)")
        out.append("static const uint8_t TX = PIN_SERIAL_TX;")
        out.append("static const uint8_t RX = PIN_SERIAL_RX;")
        out.append("#endif")
        out.append("")

    # --- I2C ---
    # Same shape as the USART block, and for the same reason: the pair has to
    # come from one route, and the route has to be one the core can select.
    chosen_i2c = choose_i2cs(series, parts, i2cs, remap, forbidden)
    i2c_with_default = dict(chosen_i2c)
    chosen_i2c.update(without_default(series, parts, i2cs, remap, "i2c", ("SCL", "SDA"),
                                      chosen_i2c, set(I2C_BASES)))
    if chosen_i2c:
        out.append("/* ---- I2C pins (device-data; one route per instance,")
        out.append(" *      chosen for the whole series - see choose_i2cs) ---- */")
        for index, (coverage, route, pads) in sorted(chosen_i2c.items()):
            mis = misfits(series, parts, i2cs, "i2c", ("SCL", "SDA"), index, route, forbidden)
            if route is not None and mis:
                where = ("on every part" if coverage == len(parts)
                         else f"on {coverage} of {len(parts)} parts")
                out.extend(misfit_comment(f"I2C{index}", route, where, mis))
                emit_misfit_defaults(out, f"I2C{index}", ("SCL", "SDA"), series, parts,
                                     i2cs, remap, "i2c", index, I2C_ROUTE_ORDER,
                                     forbidden, route, pads, mis)
                out.extend(clken_defines(f"CH32RV_I2C{index}", f"I2C{index}"))
            elif route is None:
                out.append(f"/* I2C{index}: no default route for the whole series (its pads")
                out.append(" * move between packages, or sit on debug / strap pads). With a")
                out.append(" * part number selected it may have one below; otherwise begin()")
                out.append(" * has to name the pins. */")
                out.extend(clken_defines(f"CH32RV_I2C{index}", f"I2C{index}"))
            else:
                scl, sda = pads
                where = ("on every part" if coverage == len(parts)
                         else f"on {coverage} of {len(parts)} parts")
                out.append(f"/* I2C{index}: route {route}, {where} */")
                out.extend(usb_note(pads, parts))
                out.append(f"#define CH32RV_I2C{index}_SCL {pad_name(*scl)}")
                out.append(f"#define CH32RV_I2C{index}_SDA {pad_name(*sda)}")
                out.extend(clken_defines(f"CH32RV_I2C{index}", f"I2C{index}"))
                out.extend(alternatives("i2c", index, route, ("SCL", "SDA")))
            value = route_remap_value(route) if route else 0
            bits = remap.get((series, "i2c", index))
            if series in PER_PIN_AF_SERIES:
                out.append(f"#define CH32RV_I2C{index}_REMAP_MASK 0x00000000u")
                if route is not None and not mis:
                    out.append(f"#define CH32RV_I2C{index}_REMAP_VAL  "
                               f"0x{route_af_value(route):08x}u")
            elif value is None:
                out.append(f"/* NOTE: route {route} is not an AFIO remap and this")
                out.append(" * series has no per-pin selector: it cannot be selected. */")
            elif bits:
                for register, (mask, val) in sorted(
                        remap_mask_value(bits, value).items()):
                    suffix = "" if register == "PCFR1" else "2"
                    out.append(f"#define CH32RV_I2C{index}_REMAP{suffix}_MASK "
                               f"0x{mask:08x}u")
                    if route is not None and not mis:   # else per part, below
                        out.append(f"#define CH32RV_I2C{index}_REMAP{suffix}_VAL  "
                                   f"0x{val:08x}u")
            elif value:
                out.append(f"/* NOTE: route {route} needs an AFIO remap but device-data")
                out.append(f" * has no AFIO field for I2C{index} in this series. */")
            emit_instance_routes(out, f"I2C{index}", ("SCL", "SDA"), series, parts,
                                 i2cs, remap, "i2c", index, I2C_ROUTE_ORDER,
                                 forbidden, route is not None)
        # No CH32RV_WIRE_DEFAULT to match CH32RV_SERIAL_DEFAULT: the Arduino
        # ecosystem names I2C buses Wire/Wire1 in bus order, so the library
        # binds the bare name to the first instance itself.
        #
        # The standard aliases point at that same first instance. Libraries
        # written for other cores use PIN_WIRE_SDA or the bare SDA, and a core
        # that defines neither simply fails to compile them.
        first = min(i2c_with_default)
        out.append("/* Arduino's standard names for the first bus (Wire). These are")
        out.append(" * the pads of I2C%d's default route above - a fact about"
                   % first)
        out.append(" * the chip, NOT a claim about how any board is wired. */")
        out.append(f"#if !defined(PIN_WIRE_SCL) && defined(CH32RV_I2C{first}_SCL)")
        out.append(f"#define PIN_WIRE_SCL CH32RV_I2C{first}_SCL")
        out.append(f"#define PIN_WIRE_SDA CH32RV_I2C{first}_SDA")
        out.append("#endif")
        out.append("#if defined(PIN_WIRE_SCL)")
        out.append("static const uint8_t SCL = PIN_WIRE_SCL;")
        out.append("static const uint8_t SDA = PIN_WIRE_SDA;")
        out.append("#endif")
        out.append("")

    # --- SPI ---
    chosen_spi = choose_spis(series, parts, spis, remap, forbidden)
    spi_with_default = dict(chosen_spi)
    chosen_spi.update(without_default(series, parts, spis, remap, "spi",
                                      ("SCK", "MISO", "MOSI"), chosen_spi, set(SPI_BASES)))
    if chosen_spi:
        out.append("/* ---- SPI pins (device-data; one route per instance,")
        out.append(" *      chosen for the whole series - see choose_spis).")
        out.append(" *      NSS is not listed: Arduino drives chip select as a GPIO. ---- */")
        for index, (coverage, route, pads) in sorted(chosen_spi.items()):
            mis = misfits(series, parts, spis, "spi", ("SCK", "MISO", "MOSI"), index, route, forbidden)
            if route is not None and mis:
                where = ("on every part" if coverage == len(parts)
                         else f"on {coverage} of {len(parts)} parts")
                out.extend(misfit_comment(f"SPI{index}", route, where, mis))
                emit_misfit_defaults(out, f"SPI{index}", ("SCK", "MISO", "MOSI"), series, parts,
                                     spis, remap, "spi", index, SPI_ROUTE_ORDER,
                                     forbidden, route, pads, mis)
                out.extend(clken_defines(f"CH32RV_SPI{index}", f"SPI{index}"))
            elif route is None:
                out.append(f"/* SPI{index}: no default route for the whole series (its pads")
                out.append(" * move between packages, or sit on debug / strap pads). With a")
                out.append(" * part number selected it may have one below; otherwise begin()")
                out.append(" * has to name the pins. */")
                out.extend(clken_defines(f"CH32RV_SPI{index}", f"SPI{index}"))
            else:
                sck, miso, mosi = pads
                where = ("on every part" if coverage == len(parts)
                         else f"on {coverage} of {len(parts)} parts")
                out.append(f"/* SPI{index}: route {route}, {where} */")
                out.extend(usb_note(pads, parts))
                out.append(f"#define CH32RV_SPI{index}_SCK {pad_name(*sck)}")
                out.append(f"#define CH32RV_SPI{index}_MISO {pad_name(*miso)}")
                out.append(f"#define CH32RV_SPI{index}_MOSI {pad_name(*mosi)}")
                out.extend(clken_defines(f"CH32RV_SPI{index}", f"SPI{index}"))
                out.extend(alternatives("spi", index, route,
                                        ("SCK", "MISO", "MOSI")))
            value = route_remap_value(route) if route else 0
            bits = remap.get((series, "spi", index))
            if series in PER_PIN_AF_SERIES:
                out.append(f"#define CH32RV_SPI{index}_REMAP_MASK 0x00000000u")
                if route is not None and not mis:
                    out.append(f"#define CH32RV_SPI{index}_REMAP_VAL  "
                               f"0x{route_af_value(route):08x}u")
            elif value is None:
                out.append(f"/* NOTE: route {route} is not an AFIO remap and this")
                out.append(" * series has no per-pin selector: it cannot be selected. */")
            elif bits:
                for register, (mask, val) in sorted(
                        remap_mask_value(bits, value).items()):
                    suffix = "" if register == "PCFR1" else "2"
                    out.append(f"#define CH32RV_SPI{index}_REMAP{suffix}_MASK "
                               f"0x{mask:08x}u")
                    if route is not None and not mis:   # else per part, below
                        out.append(f"#define CH32RV_SPI{index}_REMAP{suffix}_VAL  "
                                   f"0x{val:08x}u")
            elif value:
                out.append(f"/* NOTE: route {route} needs an AFIO remap but device-data")
                out.append(f" * has no AFIO field for SPI{index} in this series. */")
            emit_instance_routes(out, f"SPI{index}", ("SCK", "MISO", "MOSI"), series,
                                 parts, spis, remap, "spi", index, SPI_ROUTE_ORDER,
                                 forbidden, route is not None)
            # Each route's NSS pad, for setHwCs(): rows of SCK, MISO, MOSI,
            # NSS, matched on the first three (only setHwCs() reads them).
            nss_roles = ("SCK", "MISO", "MOSI", "NSS")
            # the route's value as the route table has it (PCFR1's, or the
            # pads' AF number): two routes may share SCK / MISO / MOSI and
            # differ in NSS alone (V003 SPI1, PC0 / PC1)
            nss_rows = {(v1, pads) for _v, pads, v1, _b in
                        route_table(series, parts, spis, remap, "spi", nss_roles, index)}
            if not nss_rows and route is not None:
                for pn in parts:
                    entry = spis.get(pn, {}).get((index, route))
                    if entry and set(nss_roles) <= set(entry):
                        nss_rows.add((0, tuple(entry[r] for r in nss_roles)))
            if nss_rows:
                out.append(f"/* SPI{index}'s NSS pad on each route (setHwCs()): the route's value, SCK, MISO, MOSI, NSS. */")
                out.append(f"#define CH32RV_SPI{index}_NSS_PADS {{ \\")
                for v1, pads in sorted(nss_rows):
                    out.append(f"    {{ 0x{v1:08x}u, {{ " + ", ".join(pad_name(*pd) for pd in pads) + " } }, \\")
                out.append("}")
            spi_dma = {}
            for family in sorted({r.get("family", "") for r in rows}):
                got = SPI_DMA.get(family, {}).get(index)
                if got and spi_dma and got != spi_dma:
                    raise SystemExit(f"{series}: families disagree on SPI{index}'s DMA channels")
                spi_dma = got or spi_dma
            if "RX" in spi_dma and "TX" in spi_dma:
                out.append(f"/* SPI{index}'s DMA requests (the SPI library's buffer transfers). */")
                for role in ("RX", "TX"):
                    dma, ch, cbase, flags, shift, request = spi_dma[role]
                    out.append(f"#define CH32RV_SPI{index}_DMA_{role} CH32RV_DMA_LINE({dma}, {ch}, "
                               f"{cbase:#010x}u, {flags:#010x}u, {shift}u, {request}u)")
                # the channel's vector, as the stem of its IRQn and handler
                # names (the I2S library's half / full buffer interrupts)
                for role in ("RX", "TX"):
                    dma, ch = spi_dma[role][:2]
                    out.append(f"#define CH32RV_SPI{index}_DMA_{role}_IRQ DMA{dma}_Channel{ch}")
            emit_i2s(out, series, parts, remap, index)
        first = min(spi_with_default)
        out.append("/* Arduino's standard names for the first bus (SPI). These are")
        out.append(" * the pads of SPI%d's default route above - a fact about"
                   % first)
        out.append(" * the chip, NOT a claim about how any board is wired. */")
        out.append(f"#if !defined(PIN_SPI_SCK) && defined(CH32RV_SPI{first}_SCK)")
        out.append(f"#define PIN_SPI_SCK CH32RV_SPI{first}_SCK")
        out.append(f"#define PIN_SPI_MISO CH32RV_SPI{first}_MISO")
        out.append(f"#define PIN_SPI_MOSI CH32RV_SPI{first}_MOSI")
        # SS is the peripheral's own NSS pad on the route that was chosen. The
        # driver never uses it - chip select is a GPIO - but libraries expect
        # the name to exist, and this is the pad their wiring diagrams show.
        nss = None
        _cov, chosen_route, _pads = chosen_spi[first]
        for pn in parts:
            entry = spis.get(pn, {}).get((first, chosen_route))
            if entry and "NSS" in entry:
                nss = entry["NSS"]
                break
        # A part with its own default route (emit_misfit_defaults) has that
        # route's NSS, or none.
        own: dict = {}
        for pn in misfits(series, parts, spis, "spi", ("SCK", "MISO", "MOSI"),
                          first, chosen_route, forbidden):
            pick = own_default(series, pn, spis, remap, "spi", ("SCK", "MISO", "MOSI"),
                               SPI_ROUTE_ORDER, first, forbidden)
            entry = spis.get(pn, {}).get((first, pick[0])) if pick else None
            own.setdefault(entry.get("NSS") if entry else None, []).append(pn)
        if own:
            for i, (pad, members) in enumerate(own.items()):
                cond = " || ".join(f"defined(CH32RV_PART_{m})" for m in members)
                out.append(f"{'#if' if i == 0 else '#elif'} {cond}")
                if pad is not None:
                    out.append(f"#define PIN_SPI_SS {pad_name(*pad)}")
            out.append("#else")
        if nss is not None:
            out.append(f"#define PIN_SPI_SS {pad_name(*nss)}")
        else:
            out.append("/* No SS: device-data names no NSS pad on this route. */")
        if own:
            out.append("#endif")
        out.append("#endif")
        out.append("#if defined(PIN_SPI_SCK)")
        out.append("static const uint8_t SCK = PIN_SPI_SCK;")
        out.append("static const uint8_t MISO = PIN_SPI_MISO;")
        out.append("static const uint8_t MOSI = PIN_SPI_MOSI;")
        out.append("#endif")
        out.append("#if defined(PIN_SPI_SS)")
        out.append("static const uint8_t SS = PIN_SPI_SS;")
        out.append("#endif")
        out.append("")

    # --- OPA ---
    # Each op-amp input / output pad the series has, with the value its
    # selection field takes for it (CH32RVOpamp matches the pins it is given):
    # device-data opa_cmp_selects.csv (the reference manuals, measured where they disagree), which
    # also drops the datasheet's pads that are no plain selection (the PGA's
    # feedback pad); else the datasheet's number.
    opa_rows: dict = {}
    family = SERIES_CONFIG[series]["family"]
    has_opa = any(OPA_PINS.get(pn) for pn in parts)
    selected = [(u, r, v, pad) for b, u, r, v, pad in OPA_CMP_SELECTS.get(family, ()) if b == "OPA"]
    if has_opa and selected:
        have = set().union(*per_part)
        source = "device-data opa_cmp_selects.csv"
        for unit, role, value, pad in selected:
            if pad in have:
                opa_rows.setdefault((unit, role, value, pad), None)
    elif has_opa:
        source = "device-data"
        for pn in parts:
            for key, pad in OPA_PINS.get(pn, {}).items():
                opa_rows.setdefault(key + (pad,), None)
    if opa_rows:
        out.append(f"/* ---- op-amp pads ({source}): unit, role (0 P, 1 N, 2 OUT), selection value, pad ---- */")
        out.append("#define CH32RV_OPA_PADS { \\")
        for unit, role, index, (port, bit) in sorted(opa_rows, key=lambda k: (k[0], "PNO".index(k[1]), k[2], k[3])):
            out.append(f"    {{ {unit}, {'PNO'.index(role)}, {index}, {pad_name(port, bit)} }}, \\")
        out.append("}")
        if "OPCM" in clken:                    # H41x: the op-amps' own clock
            out.extend(clken_defines("CH32RV_OPA", "OPCM"))
        layout = opa_layout(OPA_LAYOUT_CSV, series, OPA_LAYOUT_FIELDS)
        if layout:
            out.append("/* where the op-amp's fields are (opa/opa_layout.csv; CH32RVOpamp's Layout, in order) */")
            out.append(f"#define CH32RV_OPA_LAYOUT {layout}")
        out.append("")

    # --- CMP ---
    cmp_af: dict = {}
    for pn in parts:
        for pad, af in CMP_PADS.get(pn, {}).items():
            cmp_af[pad] = max(cmp_af.get(pad, 0), af)
    cmp_rows = sorted({(u, r, v, cmp_af.get(pad, 0) if r == "O" else 0, pad)
                       for b, u, r, v, pad in OPA_CMP_SELECTS.get(family, ()) if b == "CMP" and pad in cmp_af},
                      key=lambda x: (x[0], "PNO".index(x[1]), x[2], x[4]))
    if cmp_rows:
        out.append("/* ---- comparator pads (device-data opa_cmp_selects.csv): unit, role (0 P, 1 N, "
                   "2 OUT), selection value, the output pad's AF (per-pin AF families), pad ---- */")
        out.append("#define CH32RV_CMP_PADS { \\")
        for unit, role, value, af, (port, bit) in cmp_rows:
            out.append(f"    {{ {unit}, {'PNO'.index(role)}, {value}, {af}, {pad_name(port, bit)} }}, \\")
        out.append("}")
        if "OPCM" in clken:
            out.extend(clken_defines("CH32RV_CMP", "OPCM"))
        layout = opa_layout(CMP_LAYOUT_CSV, series, CMP_LAYOUT_FIELDS)
        if layout:
            out.append("/* where the comparator's fields are (opa/cmp_layout.csv; CH32RVComparator's Layout, in order) */")
            out.append(f"#define CH32RV_CMP_LAYOUT {layout}")
        targets = cmp_targets(series)
        if targets:
            out.append("/* where a comparator's output goes inside the chip (opa/cmp_targets.csv): unit, timer "
                       "(0x81 / 0x82 LPTIM), channel (0 the break input), MODE value */")
            out.append("#define CH32RV_CMP_TARGETS { " +
                       ", ".join(f"{{ {u}, {hex(t) if t > 0x80 else t}, {c}, {v} }}" for u, t, c, v in targets) + " }")
        out.append("")

    # --- USB PD CC pads ---
    # The chip switches each CC pad's Rd on at reset (dead-battery sink). A pad the sketch makes a GPIO or another
    # function has it switched off (internal/ch32rv_gpio.h, ch32rv_usbpd_cc_release()), else it holds the pad
    # near ground through ~5.1 kOhm.
    cc = {}
    for pn in parts:
        for row in USBPD_CC.get(pn, ()):
            cc[row[0]] = row
    if cc:
        out.append("/* ---- USB PD CC pads (device-data): pad, its PORT_CCx, the register's bits, the block's clock ---- */")
        out.append("#define CH32RV_USBPD_CC_PADS { \\")
        for (port, bit), addr, width, clk, mask in sorted(cc.values()):
            out.append(f"    {{ {pad_name(port, bit)}, {addr:#010x}u, {width}, {clk:#010x}u, {mask:#010x}u }}, \\")
        out.append("}")
        masks: dict = {}
        for (port, bit) in cc:
            masks[ord(port) - ord("A")] = masks.get(ord(port) - ord("A"), 0) | (1 << bit)
        out.append("#define CH32RV_USBPD_CC_PORT_MASK(port) ( \\")
        out.append(" | ".join(f"((port) == {pi}u ? {m:#x}u : 0u)" for pi, m in sorted(masks.items())) + ")")
        out.append("")

    # --- MCO: the clock output (CH32RV.setClockOutput()) on the pad every part of the series has ---
    # The pad common to the parts that bond one out (a small package may have none: there it is just absent); the
    # AF number from its af-N row where pads pick their function one by one.
    mco_sets = [{pad for pad, _ in MCO_PADS[pn]} for pn in parts if MCO_PADS.get(pn)]
    mco_common = set.intersection(*mco_sets) if mco_sets else set()
    if family in MCO_FIELD and mco_common:
        lo, width, sources = MCO_FIELD[family]
        port, bit = sorted(mco_common)[0]
        af = max((a for pn in parts for (pad, a) in MCO_PADS.get(pn, ()) if pad == (port, bit)), default=0)
        out.append("/* ---- MCO, the clock output (device-data registers.csv: RCC CFGR0 MCO; pinout: RCC MCO) ---- */")
        out.append(f"#define CH32RV_MCO_PIN {pad_name(port, bit)}")
        out.append(f"#define CH32RV_MCO_AF {af}")
        out.append(f"#define CH32RV_MCO_SHIFT {lo}")
        out.append(f"#define CH32RV_MCO_MASK {((1 << width) - 1) << lo:#010x}u")
        for name, value in sources:
            out.append(f"#define CH32RV_MCO_{name} {value}")
        out.append("#define CH32RV_MCO_SOURCES { " + ", ".join(str(v) for _, v in sources) + " }")
        out.append("")

    # --- the advanced timers' second dead time (CH32RVComplementaryPwm::setDeadTime(rising, falling)) ---
    if family in TIM_DT2:
        off, shift, rise, fall = TIM_DT2[family]
        out.append("/* ---- the advanced timers' second dead time (device-data registers.csv: DT_VLU2, DTP / DTN_MODE) ---- */")
        out.append(f"#define CH32RV_TIM_DT2_OFFSET {off:#x}u")
        out.append(f"#define CH32RV_TIM_DT2_SHIFT {shift}")
        out.append(f"#define CH32RV_TIM_DT2_RISING (1u << {rise})")
        out.append(f"#define CH32RV_TIM_DT2_FALLING (1u << {fall})")
        out.append("")

    # --- blocks a library drives by its base alone (CH32RVEcdc: the encryption module; CH32RVGpha: the 2D DMA) ---
    # Where the series clocks the block (its CH32RV_CLKEN_ above) and register_blocks.csv places it.
    for block in BASE_ONLY_BLOCKS:
        if block in REG_BLOCKS.get(family, {}) and any(f"CH32RV_CLKEN_{block}_ADDR " in line for line in out):
            out.append(f"#define CH32RV_{block}_BASE {REG_BLOCKS[family][block]:#010x}u   /* register_blocks.csv */")
            out.append("")

    # --- PIOC ---
    # The I/O processor (CH32RVPioc): its SFRs, interrupt, program SRAM (PIOC_SRAM above) and the IO0 / IO1 pads with
    # the value that routes them (the AF number on the per-pin families, the remap field's value on X035).
    pioc_pads = sorted({row for pn in parts for row in PIOC_PADS.get(pn, ())}, key=lambda r: (r[0], r[1], r[2]))
    if family in PIOC_BLOCK and family in PIOC_SRAM and pioc_pads:
        pbase, pirq = PIOC_BLOCK[family]
        out.append("/* ---- PIOC (device-data memory_map / interrupts / pinout) ---- */")
        out.append(f"#define CH32RV_PIOC_BASE {pbase:#010x}u")
        out.append(f"#define CH32RV_PIOC_IRQN {pirq}")
        out.append(f"#define CH32RV_PIOC_SRAM_BASE {PIOC_SRAM[family]:#010x}u")
        if family in PIOC_SRAM_PLACE:
            out.append("/* the SRAM is part of the sketch's RAM: CH32RVPioc reserves it in this section (sections.ld) */")
            out.append(f'#define CH32RV_PIOC_SRAM_SECTION ".pioc_sram_{PIOC_SRAM_PLACE[family]}"')
        pioc_remap = PIOC_REMAP.get(series)
        if pioc_remap:
            reg, bit = pioc_remap
            out.append(f"/* the pads' remap field (routes.csv: AFIO {reg} bit {bit}); the pads' value is its value */")
            out.append(f"#define CH32RV_PIOC_REMAP_{reg} 1")
            out.append(f"#define CH32RV_PIOC_REMAP_SHIFT {bit}")
            out.append(f"#define CH32RV_PIOC_REMAP_MASK {1 << bit:#010x}u")
        out.append("/* { role (0 IO0, 1 IO1), pad, the AF number or remap value that routes it } */")
        out.append("#define CH32RV_PIOC_PADS { \\")
        for role, (port, bit), value in pioc_pads:
            out.append(f"    {{ {role}, {pad_name(port, bit)}, {value} }}, \\")
        out.append("}")
        out.append("")

    # --- CAN ---
    # As I2C: RX and TX from one route the core can select (the HardwareCAN
    # object in libraries/CAN). Only where the series has the block's clock.
    cans = CAN_PINS
    chosen_can = {i: v for i, v in choose_routes(series, parts, cans, remap, "can", ("RX", "TX"),
                                                 CAN_ROUTE_ORDER, set(CAN_BASES), forbidden).items()
                  if all(clock_enables.get(f, {}).get(f"CAN{i}")
                         for f in {r.get("family", "") for r in rows})} if cans else {}
    if chosen_can:
        out.append("/* ---- CAN pins (device-data; one route per instance) ---- */")
        for index, (coverage, route, pads) in sorted(chosen_can.items()):
            out.append(f"#define CH32RV_CAN{index}_BASE {CAN_BASES[index]}")
            if route is not None:
                rx, tx = pads
                where = ("on every part" if coverage == len(parts)
                         else f"on {coverage} of {len(parts)} parts")
                out.append(f"/* CAN{index}: route {route}, {where} */")
                out.append(f"#define CH32RV_CAN{index}_RX {pad_name(*rx)}")
                out.append(f"#define CH32RV_CAN{index}_TX {pad_name(*tx)}")
            value = route_remap_value(route) if route else 0
            bits = remap.get((series, "can", index))
            if series in PER_PIN_AF_SERIES:
                out.append(f"#define CH32RV_CAN{index}_REMAP_MASK 0x00000000u")
                if route is not None:
                    out.append(f"#define CH32RV_CAN{index}_REMAP_VAL  0x{(route_af_value(route) or 0):08x}u")
            elif bits and value is not None:
                for register, (mask, val) in sorted(remap_mask_value(bits, value).items()):
                    suffix = "" if register == "PCFR1" else "2"
                    out.append(f"#define CH32RV_CAN{index}_REMAP{suffix}_MASK 0x{mask:08x}u")
                    out.append(f"#define CH32RV_CAN{index}_REMAP{suffix}_VAL  0x{val:08x}u")
            emit_instance_routes(out, f"CAN{index}", ("RX", "TX"), series, parts,
                                 cans, remap, "can", index, CAN_ROUTE_ORDER,
                                 forbidden, route is not None)
        out.append("")

    # --- PWM ---
    # Only pads every part agrees on: a sketch built for ANY must not have
    # analogWrite() land on a different timer depending on the package.
    pwm_pads: dict = {}
    conflicting = set()
    for pn in parts:
        for padkey, tc in pwm.get(pn, {}).items():
            if tc[2] is not None and series not in PER_PIN_AF_SERIES:
                continue
            prev = pwm_pads.setdefault(padkey, tc)
            if prev != tc:
                conflicting.add(padkey)
    for padkey in conflicting:
        pwm_pads.pop(padkey, None)
    pwm_pads = {k: v for k, v in pwm_pads.items() if k in set(union)}
    # TIM4/TIM5 pads only where tone() and Servo do not want that timer: they
    # take the highest-numbered timer free of PWM (below), and the timers
    # TIM1..3 leave free are exactly what keeps them off analogWrite() pins.
    # Picked here the same way, from TIM1..3 alone; their timers get no PWM.
    update_timers = sorted({int(m.group(1)) for name in handlers if name
                            for m in [re.match(r"^TIM(\d+)(?:_UP)?_IRQHandler$", name)]
                            if m and int(m.group(1)) <= 7})
    base_timers = {tc[0] for tc in pwm_pads.values() if tc[0] <= 3}
    free = [t for t in update_timers if t not in base_timers]
    reserved = set(free[-2:])
    pwm_pads = {k: v for k, v in pwm_pads.items()
                if v[0] <= 3 or v[0] not in reserved}
    if pwm_pads:
        ordered = sorted(pwm_pads.items(), key=lambda kv: (kv[1], kv[0]))
        timers = "/".join(f"TIM{t}" for t in sorted({tc[0] for tc in pwm_pads.values()}))
        how = ("per-pin alternate function" if series in PER_PIN_AF_SERIES
               else "default route")
        out.append(f"/* ---- PWM: {len(ordered)} pads on {timers}, {how} ---- */")
        out.append(f"#define CH32RV_PWM_PIN_COUNT {len(ordered)}")
        names = (("TIMER", 0), ("CHANNEL", 1))
        if series in PER_PIN_AF_SERIES:
            names += (("AF", 2),)
        for name, index in names:
            out.append(f"#define CH32RV_PWM_PIN_TO_{name}(p) ( \\")
            for padkey, tc in ordered:
                out.append(f"    (p) == {pad_name(*padkey)} ? {tc[index]} : \\")
            out.append("    0)")
        out.append("")

    # --- DAC ---
    # analogWrite() on one of these pads has to reach the converter instead of
    # a timer, so the pad is all the core needs to know.
    chosen_dac = choose_routes(series, parts, dacs, remap, "dac", ("OUT",),
                               DAC_ROUTE_ORDER, forbidden=forbidden)
    tim_up = TIM_UP_DMA.get(SERIES_CONFIG[series]["family"], {})
    if tim_up:
        out.append("/* ---- The timers' update DMA requests (CH32RVPwmSequence; device-data dma.csv) ---- */")
        for timer, (dma, ch, cbase, flags, shift, request) in sorted(tim_up.items()):
            out.append(f"#define CH32RV_TIM{timer}_DMA_UP CH32RV_DMA_LINE({dma}, {ch}, {cbase:#010x}u, "
                       f"{flags:#010x}u, {shift}u, {request}u)")
        out.append("")
    if chosen_dac:
        out.append("/* ---- DAC: analogWrite() drives the converter on these pads,")
        out.append(" *      not a timer. ---- */")
        for channel, (coverage, route, (pad,)) in sorted(chosen_dac.items()):
            where = ("on every part" if coverage == len(parts)
                     else f"on {coverage} of {len(parts)} parts")
            out.append(f"/* DAC{channel}: {where} */")
            out.append(f"#define CH32RV_DAC{channel}_PIN {pad_name(*pad)}")
        family = SERIES_CONFIG[series]["family"]
        dac_dma = DAC_DMA.get(family, {})
        for channel in sorted(dac_dma):
            if channel in chosen_dac:
                dma, ch, cbase, flags, shift, request = dac_dma[channel]
                out.append(f"#define CH32RV_DAC{channel}_DMA CH32RV_DMA_LINE({dma}, {ch}, {cbase:#010x}u, "
                           f"{flags:#010x}u, {shift}u, {request}u)")
        if family in DAC_TRIGGERS:
            timers, soft = DAC_TRIGGERS[family]
            out.append("/* the DAC's triggers (device-data dac_triggers.csv): { timer whose TRGO, TSEL value } */")
            out.append("#define CH32RV_DAC_TRIGGERS { " + ", ".join(f"{{ {t}, {v} }}" for t, v in timers) + " }")
            if soft is not None:
                out.append(f"#define CH32RV_DAC_TSEL_SOFTWARE {soft}")
        out.append("")

    # --- ARGB ---
    # rgbLedWrite() / ch32rv_rgb_led_write() send by the WS2812 block and its
    # DMA channel on these pads (ch32rv_rgb_led.c), by the CPU elsewhere. A
    # pad's value is what selects the block there: the alternate function
    # number on the per-pin families, 0 for a default route (nothing to set).
    families = sorted({r.get("family", "") for r in rows} & set(argb))
    if len(families) > 1:
        raise SystemExit(f"{series}: two families with an ARGB block: {families}")
    if families:
        info = argb[families[0]]
        pads_af: dict = {}
        for part in parts:
            for pad, route in info["pads"].get(part, {}).items():
                if series in PER_PIN_AF_SERIES:
                    value = route_af_value(route)
                elif route == "default":
                    value = 0
                else:
                    value = None   # a remap the core does not set for this block
                if value is None:
                    raise SystemExit(f"{series}: ARGB on {pad_name(*pad)} by route {route}, which the core cannot select")
                if pads_af.setdefault(pad, value) != value:
                    raise SystemExit(f"{series}: parts disagree on the ARGB function of {pad_name(*pad)}")
        dma, channel, cfgr = info["dma"]
        ordered = sorted(pads_af.items())
        out.append(f"/* ---- ARGB: the WS2812 block (rgbLedWrite(), ch32rv_rgb_led_write()) on "
                   f"{len(ordered)} pad{'s' if len(ordered) > 1 else ''},")
        out.append(f" *      fed by {dma} channel {channel}; on any other pad the CPU sends ---- */")
        out.append("#define CH32RV_HAS_ARGB 1")
        out.append(f"#define CH32RV_ARGB_BASE 0x{info['base']:08x}u")
        out.append(f"#define CH32RV_ARGB_DMA_CHANNEL_BASE 0x{cfgr:08x}u   /* the channel's CFGR */")
        out.append("/* The pad's function number for the block, -1 where it has none. */")
        out.append("#define CH32RV_ARGB_PIN_TO_AF(p) ( \\")
        for pad, value in ordered:
            out.append(f"    (p) == {pad_name(*pad)} ? {value} : \\")
        out.append("    -1)")
        out.append("")

    # --- SDIO ---
    # SD_MMC on the SDIO host (internal/ch32rv_sdio.h): every pad a signal
    # reaches, the route that puts it there, the DMA line. One header serves
    # the series: a pad a package does not bond is simply not there.
    families = sorted({r.get("family", "") for r in rows} & set(sdio))
    if len(families) > 1:
        raise SystemExit(f"{series}: two families with an SDIO host: {families}")
    if families:
        info = sdio[families[0]]
        per_pin = series in PER_PIN_AF_SERIES
        entries = set()
        for part in parts:
            for pad, signal, route in info["pads"].get(part, ()):
                value = route_af_value(route) if per_pin else route_remap_value(route)
                if value is None or (not per_pin and value and not info["remap"]):
                    raise SystemExit(f"{series}: SDIO on {pad_name(*pad)} by route {route}, "
                                     f"which the core cannot select")
                entries.add((signal, value, (PORTS.index(pad[0]), pad[1]), pad))
        have = {e[0] for e in entries}
        if all(i in have for i in range(3)):    # CK, CMD, D0
            ordered = sorted(entries)
            out.append("/* ---- SDIO host (SD_MMC, internal/ch32rv_sdio.h). Pads: pad, signal")
            out.append(" * (0 CK, 1 CMD, 2..9 D0..D7), route: " +
                       ("the pad's alternate-function number; each pad on its own." if per_pin else
                        "the value of the AFIO field below; all pads on one route." if info["remap"] else
                        "0, the one route."))
            out.append(" * A signal's first pad is its default. ---- */")
            out.append(f"#define CH32RV_SDIO_BASE {info['base']:#010x}u")
            if info["remap"]:
                if len(info["remap"]) != 1 or info["remap"][0][0] not in ("PCFR1", "PCFR2"):
                    raise SystemExit(f"{series}: SDIO's remap field {info['remap']} is not one PCFR bit")
                reg, bit = info["remap"][0]
                out.append(f"#define CH32RV_SDIO_REMAP_PCFR {reg[-1]}")
                out.append(f"#define CH32RV_SDIO_REMAP_SHIFT {bit}u")
            if info["dma"]:
                dma, ch, cbase, flags, shift, request = info["dma"]
                out.append(f"#define CH32RV_SDIO_DMA CH32RV_DMA_LINE({dma}, {ch}, {cbase:#010x}u, "
                           f"{flags:#010x}u, {shift}u, {request}u)")
                if request and "mux" not in uart_dma.get(families[0], {}):
                    raise SystemExit(f"{series}: SDIO's DMA request goes through a DMAMUX the variant does not name")
            out.append(f"#define CH32RV_SDIO_PAD_COUNT {len(ordered)}")
            out.append("#define CH32RV_SDIO_PADS { \\")
            for signal, value, _, pad in ordered:
                out.append(f"    {{ {pad_name(*pad)}, {signal}, {value} }}, \\")
            out.append("}")
            out.append("")

    # --- Timer capabilities, tone() and Servo timers ---
    # Both need a timer whose *update* interrupt has a vector of its own. Their
    # preferred timers must differ: sounding a buzzer while a servo moves is
    # ordinary. Runtime ownership may choose another free timer before it
    # takes over this preferred one. A timer qualifies either through a single TIMn vector or
    # through a separate TIMn_UP one - the advanced timers split their
    # interrupt four ways, and the update part is what these two use.
    #
    # Preference is for a timer no PWM pad uses. Where there is none the choice
    # is still made, and the header says which analogWrite() pads stop working,
    # exactly as the AVR core documents for pins 3, 9, 10 and 11.
    candidates = {}
    for name in handlers:
        if not name:
            continue
        m = re.match(r"^TIM(\d+)(_UP)?_IRQHandler$", name)
        if not m:
            continue
        number = int(m.group(1))
        # Only the timers ch32rv_registers.h names (TIM1..TIM12; TIM8..10 are
        # the extra advanced timers of V30x / V4x7 on APB2, TIM11 / TIM12
        # CH32H41x's).
        if number > 12:
            continue
        # A whole-timer vector is preferred over the update-only one when a
        # family somehow has both.
        if number not in candidates or not m.group(2):
            candidates[number] = name
    pwm_timers = {tc[0] for tc in pwm_pads.values()}
    # The 32-bit timer, if this family has one. A series can span two families
    # (CH32V203 has one CH32V205 part among twelve CH32V20x ones), and the
    # variant is built for all of them, so the union is what the header must
    # describe - a 32-bit store is right on the wide part and harmless on the
    # narrow one (measured on CH32V203C8T6), while a 16-bit store is wrong on
    # the wide one (measured on CH32L103: it silenced tone()).
    wide_timers = set()
    families = {r.get("family", "") for r in rows}
    for family in families:
        wide_timers |= wide_by_family.get(family, set())

    # Public and core-internal timer management share this one generated
    # descriptor list.  Only timers whose update vector exists in the selected
    # interrupt table are emitted: a peripheral that exists on a larger die
    # but has no vector on this board cannot provide the contract.
    timer_caps = {}
    kind_value = {"advanced": 1, "general-purpose": 2, "streamlined": 3,
                  "": 0}
    for family in sorted(families):
        for number, cap in timers_by_family.get(family, {}).items():
            if number > 12 or number not in candidates:
                continue
            previous = timer_caps.get(number)
            if previous and previous != cap:
                raise SystemExit(f"{series}: families disagree on TIM{number} "
                                 f"capabilities: {previous} vs {cap}")
            timer_caps[number] = cap

    out.append("/* ---- Timer resource descriptors.  CH32RV_TIMER_TABLE(X) fields:")
    out.append(" * number, kind, counter bits, channels, complementary, base,")
    out.append(" * clock-enable address/mask, update IRQ, update handler. ---- */")
    out.append(f"#define CH32RV_TIMER_COUNT {len(timer_caps)}")
    # Which timers sit on the second bus (bit n: TIMn): they count PCLK2's
    # timer clock, the rest PCLK1's (CH32RVTimer.h ch32rv_timer_clock_hz).
    bus2 = set().union(*(BUS2_ENABLE.get(f, set()) for f in families)) if families else set()
    bus2_mask = sum(1 << n for n in timer_caps if clken.get(f"TIM{n}", (0, 0))[0] in bus2)
    out.append(f"#define CH32RV_TIMER_BUS2_MASK {bus2_mask:#x}u")
    if timer_caps:
        out.append("#define CH32RV_TIMER_TABLE(X) \\")
        ordered_caps = sorted(timer_caps.items())
        for i, (number, cap) in enumerate(ordered_caps):
            handler = candidates[number]
            irqn = handler.removesuffix("_IRQHandler")
            addr, mask = clken[f"TIM{number}"]
            suffix = " \\" if i + 1 < len(ordered_caps) else ""
            out.append(
                f"    X({number}, {kind_value.get(cap['kind'], 0)}, "
                f"{cap['width']}, {cap['channels']}, "
                f"{1 if cap['complementary'] else 0}, CH32RV_TIM{number}_BASE, "
                f"{addr:#010x}u, {mask:#010x}u, CH32RV_IRQN_{irqn}, "
                f"{handler}){suffix}")
    else:
        out.append("#define CH32RV_TIMER_TABLE(X) /* no managed TIM */")
    # Which timer's TRGO reaches which slave's ITRx (device-data timer_itr.csv, from the reference manuals): the slave's
    # SMCFGR.TS for following another timer (CH32RVTimer.h ch32rv_timer_trigger_from).
    itr = sorted({x for x in TIMER_ITR.get(SERIES_CONFIG[series]["family"], ())
                  if x[0] in timer_caps and x[2] in timer_caps})
    if itr:
        out.append("/* ---- internal triggers (device-data timer_itr.csv): slave, ITRx, master ---- */")
        out.append("#define CH32RV_TIMER_ITR { " + ", ".join(f"{{{s}, {i}, {m}}}" for s, i, m in sorted(itr)) + " }")
    out.append("")
    # --- ADC regular group: the timer sources beginTimer() tries, in its order - TRGO first (no channel taken),
    # then a channel's compare; the higher-numbered timers first (TIM1's pads carry the default PWM), a timer's
    # channels from 1 ---
    rfams = [ADC_TRIGGERS.get(f) for f in sorted({r.get("family", "") for r in rows})]
    if rfams and all(rfams):
        rcommon = set(rfams[0]["timers"].items())
        for f in rfams[1:]:
            rcommon &= set(f["timers"].items())
        # channels 1 .. 4 (M030's TIM1 CC5 is a compare of its own, not a CHCTLR channel; left out as before)
        rcommon = [(t, e, v) for v, (t, e) in rcommon if t in timer_caps and e <= 4]
        rcommon.sort(key=lambda s: (s[1] != 0, -s[0], s[1]))
        if rcommon:
            out.append("/* ---- ADC regular group's timer sources (device-data adc_triggers.csv): X(timer, event (0 TRGO, "
                       "n CCn), EXTSEL value), tried in this order ---- */")
            out.append("#define CH32RV_ADC_TIMER_SOURCES(X) " + " ".join(f"X({t}, {e}, {v})" for t, e, v in rcommon))
            out.append("")
    # --- ADC injected group ---
    # The sources every family of the series agrees on (V203 spans V20x and V205's die).
    fams = [ADC_JTRIGGERS.get(f) for f in sorted({r.get("family", "") for r in rows})]
    if fams and all(fams) and len({(f["shift"], f["bits"], f["software"]) for f in fams}) == 1 \
            and fams[0]["software"] is not None:
        common = set(fams[0]["timers"].items())
        for f in fams[1:]:
            common &= set(f["timers"].items())
        common = {v: te for v, te in common if te[0] in timer_caps}
        out.append("/* ---- ADC injected group (device-data adc_triggers.csv): JEXTSEL's place, JSWSTART's value, "
                   "and the timer sources: { timer, event (0 TRGO, n CCn), value } ---- */")
        out.append(f"#define CH32RV_ADC_JEXTSEL_SHIFT {fams[0]['shift']}u")
        out.append(f"#define CH32RV_ADC_JEXTSEL_BITS {fams[0]['bits']}u")
        out.append(f"#define CH32RV_ADC_JSWSTART_VALUE {fams[0]['software']}u")
        if common:
            out.append("#define CH32RV_ADC_JTRIGGERS { " + ", ".join(f"{{{t}, {e}, {v}}}" for v, (t, e) in sorted(common.items())) + " }")
        # The streamlined timer (SLTM, TIM3) of V006 / V007 / M007 (CH32V00XRM chapter 13: only these): a 16-bit
        # counter on HCLK with no prescaler and four compares, which start the injected group (TIM3_CC1 / CC2).
        # A register layout of its own (CTLR 0x00, DMAINTENR 0x04, CNT 0x08, ATRLR 0x0C, CHnCVR 0x10 + 4 (n - 1)).
        if series in SLTIM_SERIES:
            base = SLTIM_BASE.get(SERIES_CONFIG[series]["family"])
            sl = sorted((e, v) for v, (t, e) in fams[0]["timers"].items() if t == 3)
            if base and sl:
                out.append("/* ---- the streamlined timer (SLTM, TIM3; CH32V00XRM chapter 13): its base and the compares that "
                           "start the injected group: { compare, JEXTSEL value } ---- */")
                out.append(f"#define CH32RV_SLTIM_BASE 0x{base:08x}u")
                out.append("#define CH32RV_ADC_JSLTIM { " + ", ".join(f"{{{e}, {v}}}" for e, v in sl) + " }")
                for n, (dma, ch, cbase, flags, shift, request) in sorted(
                        SLTIM_DMA.get(SERIES_CONFIG[series]["family"], {}).items()):
                    out.append(f"#define CH32RV_TIM3_DMA_CC{n} CH32RV_DMA_LINE({dma}, {ch}, {cbase:#010x}u, "
                               f"{flags:#010x}u, {shift}u, {request}u)   /* CH32RVDma::beginRequest() */")
        out.append("")
    out.append("")
    out.extend(timer_pad_block(series, parts, union, timer_pads, timer_remaps,
                               timer_caps, candidates, handlers, pwm_pads,
                               reserved))

    def pick(pool):
        """Highest-numbered, preferring one no PWM pad uses."""
        free = [t for t in pool if t not in pwm_timers]
        return (free or pool or [None])[-1]

    def emit_timer(kind: str, number, users: str):
        if number is None:
            out.append(f"/* No timer left for {kind}: it is unavailable on this series. */")
            out.append("")
            return
        handler = candidates[number]
        irqn = handler.removesuffix("_IRQHandler")
        shared = number in pwm_timers
        if shared:
            pads = sorted(pad_name(*k) for k, v in pwm_pads.items()
                          if v[0] == number)
            out.append(f"/* ---- {kind}: preferred TIM{number}, also a PWM timer here, so")
            out.append(f" *      analogWrite() on {', '.join(pads)}")
            out.append(f" *      is disturbed while {users}. ---- */")
        else:
            out.append(f"/* ---- {kind}: preferred TIM{number}, free of PWM pads. ---- */")
        prefix = "CH32RV_TONE" if kind == "tone()" else "CH32RV_SERVO"
        out.append(f"#define {prefix}_TIMER {number}")
        out.append(f"#define {prefix}_TIMER_BASE CH32RV_TIM{number}_BASE")
        out.extend(clken_defines(f"{prefix}_TIMER", f"TIM{number}"))
        out.append(f"#define {prefix}_TIMER_IRQ CH32RV_IRQN_{irqn}")
        out.append(f"#define {prefix}_TIMER_HANDLER {handler}")
        out.append(f"#define {prefix}_SHARES_PWM {1 if shared else 0}")
        if number in wide_timers:
            out.append(f"/* CNT and ATRLR are 32 bit on this timer: a 16-bit"
                       f" store would be")
            out.append(f" * replicated into both halves. See ch32rv_registers.h. */")
        out.append(f"#define {prefix}_TIMER_BITS "
                   f"{32 if number in wide_timers else 16}")
        out.append("")

    # tone() and Servo stay on TIM1..TIM7: TIM8..10 are in the timer table for
    # sketches, not a reason to move what tone() and Servo already use.
    pool = sorted(t for t in candidates if t <= 7)
    tone_timer = pick(pool)
    emit_timer("tone()", tone_timer, "a tone plays")
    emit_timer("Servo", pick([t for t in pool if t != tone_timer]),
               "a servo is attached")

    # --- every DMA channel (CH32RVDma: memory to memory on a free one) ---
    # Those with registers (register_blocks.csv) and a vector of their own; the flags as dma_line() finds them.
    lines, seen = [], set()
    for family in sorted({r.get("family", "") for r in rows}):
        for dma in (1, 2):
            for ch in range(1, 17):
                name = f"DMA{dma}_Channel{ch}"
                if name not in DMA_BLOCKS.get(family, {}) or f"{name}_IRQHandler" not in handlers or name in seen:
                    continue
                seen.add(name)
                d, c, cbase, flags, shift, _ = dma_line(DMA_BLOCKS, family, dma, ch, 0, "CH32RV_DMA_CHANNELS")
                lines.append(f"    X({d}, {c}, CH32RV_IRQN_{name}, {cbase:#010x}u, {flags:#010x}u, {shift}u)")
    if lines:
        out.append("/* Every DMA channel: X(dma, channel, its interrupt, its registers, its flags' register, their shift) -")
        out.append(" * CH32RVDma takes a free one (internal/ch32rv_dma.h). */")
        out.append("#define CH32RV_DMA_CHANNELS(X) \\")
        out.extend(line + " \\" for line in lines[:-1])
        out.append(lines[-1])
        out.append("")

    # --- LPTIM pads (CH32RVLowPowerTimer) ---
    lptims = sorted({i for pn in parts for (i, _r) in LPTIM_PINS.get(pn, {})})
    for index in lptims:
        name = f"LPTIM{index}" if len(lptims) > 1 else "LPTIM"
        emit_pad_table(out, series, parts, remap, LPTIM_PINS, "lptim", "lptim", index, f"LPTIM{index}",
                       ("CH1", "CH2", "ETR", "OUT"), set(),
                       f"{name}'s pads, for CH32RVLowPowerTimer")
    if lptims:
        out.append("")

    # --- QSPI pads (CH32RVQspi) ---
    qspis = sorted({i for pn in parts for (i, _r) in QSPI_PINS.get(pn, {})})
    emitted = [index for index in qspis
               if emit_pad_table(out, series, parts, remap, QSPI_PINS, "qspi", "qspi", index, f"QSPI{index}",
                                 QSPI_ROLES, {0}, f"QSPI{index}'s pads, for CH32RVQspi")]
    if any(LTDC_PINS.get(pn) for pn in parts) and emit_pad_table(
            out, series, parts, remap, LTDC_PINS, "ltdc", "ltdc", 1, "LTDC", LTDC_ROLES, {24, 25, 26},
            "LTDC's pads, for CH32RVLtdc"):
        out.append("")
    if any(DFSDM_PINS.get(pn) for pn in parts) and emit_pad_table(
            out, series, parts, remap, DFSDM_PINS, "dfsdm", "dfsdm", 1, "DFSDM", DFSDM_ROLES, set(),
            "DFSDM's pads, for CH32RVDfsdm"):
        out.append("")
    if any(SAI_PINS.get(pn) for pn in parts) and emit_pad_table(
            out, series, parts, remap, SAI_PINS, "sai", "sai", 1, "SAI", SAI_ROLES, set(),
            "SAI's pads, for the I2S library (blocks A and B)"):
        out.append("")
    # --- DVP (CH32RVDvp): its registers' base (register_blocks.csv), its pads, the AFIO field of its remap ---
    dvp_base = next((DMA_BLOCKS[f]["DVP"] for f in sorted({r.get("family", "") for r in rows})
                     if "DVP" in DMA_BLOCKS.get(f, {})), None)
    if dvp_base is not None and series in DVP_SERIES and any(DVP_PINS.get(pn) for pn in parts) and emit_pad_table(
            out, series, parts, remap, DVP_PINS, "dvp", "dvp", 1, "DVP", DVP_ROLES, set(range(8)) | {12, 13, 14},
            "DVP's pads, for CH32RVDvp"):
        out.append(f"#define CH32RV_DVP_BASE {dvp_base:#010x}u")
        bits = remap.get((series, "dvp", 1))
        for register, (mask, _v) in sorted(remap_mask_value(bits, 0).items() if bits else []):
            name = {"PCFR1": "CH32RV_DVP_REMAP_MASK", "PCFR2": "CH32RV_DVP_REMAP2_MASK"}[register]
            out.append(f"#define {name} {mask:#010x}u")
        out.append("")
    if emitted:
        out.append("#define CH32RV_QSPI_PADS_ANY 1   /* some QSPI has pads here (examples' requires) */")
        out.append("")

    # --- the debug interface's pads ---
    # They stay the debugger's after every reset until a sketch calls
    # CH32RV.releaseDebugPins() (AFIO_PCFR1.SW_CFG = 100b); a peripheral route
    # chosen by pins (setPins(), setRoute(), begin() with pins) through one of
    # them is refused until then (ch32rv_debug_pins.c).
    dbg = DEBUG_PADS.get(series, [])
    if dbg:
        out.append("/* The debug interface's pads (index/debug_interfaces.csv): the")
        out.append(" * debugger's after every reset, until CH32RV.releaseDebugPins(). */")
        out.append(f"#define CH32RV_DEBUG_PAD_COUNT {len(dbg)}")
        out.append("#define CH32RV_DEBUG_PADS { " + ", ".join(dbg) + " }")
        out.append("")

    # --- no LED_BUILTIN ---
    # A Generic board is a silicon series, not a PCB, so it does not know where
    # an LED is - or whether there is one. The old placeholder here was the
    # lowest-numbered pad common to every part, which is a pad number with no
    # meaning to anyone reading it. Only a product board (L2) may define
    # LED_BUILTIN, by defining it before including this header; the sketch or
    # the command line can too:
    #
    #   --build-property build.extra_flags=-DLED_BUILTIN=PC13
    #
    # See docs/dev/board-layer-rules.ja.md for the layer rule this follows.
    out.append("/* No LED_BUILTIN: a Generic board is a silicon series, not a")
    out.append(" * board, so it does not know where an LED is. Define it yourself -")
    out.append(" * a product-board variant does it before including this header,")
    out.append(" * a sketch can do it on the command line:")
    out.append(" *   --build-property build.extra_flags=-DLED_BUILTIN=PC13")
    out.append(" * See docs/dev/board-layer-rules.ja.md. */")
    return "\n".join(out) + "\n"


def clock_defines(clk: dict, latency: int) -> str:
    """The resolved clock setting, as the -D values SystemInit reads. The
    flash wait states are here, not in core_defines: they belong to the clock
    (CH32V103 wants 0 at 8 MHz and 2 at 72), and a CPU Clock entry replaces
    this property whole."""
    return (f"-DCH32RV_FLASH_LATENCY={latency} "
            f"-DCH32RV_CLOCK_SYSCLK_HZ={clk['sysclk']} "
            f"-DCH32RV_CLOCK_USE_PLL={1 if clk['config'] else 0} "
            f"-DCH32RV_CLOCK_PLL_MASK={clk['pll_mask']:#x}u "
            f"-DCH32RV_CLOCK_PLL_VALUE={clk['pll_value']:#x}u "
            f"-DCH32RV_CLOCK_EXTEN_ADDR={clk['exten_addr']:#x}u "
            f"-DCH32RV_CLOCK_EXTEN_BITS={clk['exten_bits']:#x}u"
            + (f" -DCH32RV_CLOCK_SEQ={clk['sequence']}" if clk.get("sequence") else "")
            + ("" if not clk.get("h41x") else
               # Without the PLL (CH32H41x's lowest entry) only FPRE.
               (lambda h: (f" -DCH32RV_CLOCK_PLL_ADDR={h['pll_addr']:#x}u" if "pll_addr" in h else "")
                          + f" -DCH32RV_CLOCK_FPRE_MASK={h['fpre_mask']:#x}u"
                          f" -DCH32RV_CLOCK_FPRE_VALUE={h['fpre_value']:#x}u"
                          f" -DCH32RV_CLOCK_FPRE_DIV={h['fpre_div']}"
                          + ("" if "pll_addr" not in h else
                             f" -DCH32RV_CLOCK_SYSPLL_SEL_MASK={h['syspll_sel_mask']:#x}u"
                             f" -DCH32RV_CLOCK_SYSPLL_GATE={h['syspll_gate']:#x}u"
                             f" -DCH32RV_CLOCK_ACTLR_ADDR={h['actlr_addr']:#x}u"
                             f" -DCH32RV_CLOCK_ACTLR_MASK={h['actlr_mask']:#x}u"
                             f" -DCH32RV_CLOCK_ACTLR_VALUE={h['actlr_value']:#x}u"))(clk["h41x"]))
            + ("" if not clk.get("v4x7") else
               (lambda v: f" -DCH32RV_CLOCK_SYSPLL_ADDR={v['syspll_addr']:#x}u"
                          f" -DCH32RV_CLOCK_SYSPLL_MASK={v['syspll_mask']:#x}u"
                          f" -DCH32RV_CLOCK_SYSPLL_VALUE={v['syspll_value']:#x}u"
                          f" -DCH32RV_CLOCK_SYSPLL_POLL_MASK={v['syspll_poll_mask']:#x}u"
                          f" -DCH32RV_CLOCK_SYSPLL_POLL_VALUE={v['syspll_poll_value']:#x}u"
                          f" -DCH32RV_CLOCK_SYSPLL_ON={v['syspll_gate']:#x}u"
                          f" -DCH32RV_CLOCK_ACTLR_ADDR={v['actlr_addr']:#x}u"
                          f" -DCH32RV_CLOCK_ACTLR_MASK={v['actlr_mask']:#x}u"
                          f" -DCH32RV_CLOCK_ACTLR_VALUE={v['actlr_value']:#x}u")(clk["v4x7"])))


def gen_board(series: str, rows: list, ch32rv: tuple, facts: dict,
              die: dict, clock_for):
    """One board per series. Returns (boards.txt block, {ld name: content})."""
    cfg = SERIES_CONFIG[series]
    fam = FAMILY[cfg["family"]]
    fact = facts[cfg["family"]]
    rows = sorted(rows, key=lambda r: (int(r["flash_bytes"]), int(r["sram_bytes"]),
                                       r["part_number"]))
    board = series
    ordered = [r["part_number"] for r in rows]
    lines = [f"{board}.name=Generic {series}"]
    lines.append(f"{board}.build.board={board}")
    lines.append(f"{board}.build.part=ANY")
    lines.append(f"{board}.build.core=arduino")
    # What the IDE's serial monitor opens with. The platform specification puts
    # port settings in boards.txt, per board, and the built-in monitor's own
    # default is 9600 - which is not what a single sketch in this tree uses.
    # wchlink:// and oep:// carry the UART too (the Link's CDC, the probe's
    # fixture-uart), and ch32rv's own default there is 9600 as well.
    for protocol in ("serial", "wchlink", "oep"):
        lines.append(f"{board}.monitor_port.{protocol}.baudrate={MONITOR_BAUD}")
    # A bare `upload -p <port>` (the IDE's Upload button) needs a protocol, or
    # arduino-cli asks for a programmer; platform.txt then picks the tool by the
    # port's protocol (upload.tool.serial / wchlink / oep / hid). Every board,
    # including a series ch32rv does not know yet: the upload then stops with
    # ch32rv's own `target-not-in-db` (exit 20, before the probe is opened)
    # instead of arduino-cli asking for a programmer.
    lines.append(f"{board}.upload.protocol=ch32rv")
    if cfg["family"] in LOADCODE_RAM:
        # The sketch runs from RAM and rewrites its own flash by DFU; the
        # factory USB ISP needs DP held high at power-on (platform.txt
        # ch32rv_dfu).
        lines.append(f"{board}.upload.tool.ch32rv-app=ch32rv_dfu")
    lines.append(f"{board}.build.variant={board}")
    lines.append(f"{board}.build.march={fam['march']}")
    lines.append(f"{board}.build.mabi={fam['mabi']}")
    # The LTO link generates code again in lld, which starts its target from
    # the triple alone: with a hard-float ABI it printed "Hard-float 'f' ABI
    # can't be used for a target that doesn't support the F instruction set
    # extension (ignoring target-abi)" on every build (V30x, X315, H41x;
    # 2026-11-24). The functions carry their own features; this gives the
    # link's own target the F it needs for the ABI.
    lines.append(f"{board}.build.lto_flags={'-Wl,-mllvm,-mattr=+f' if fam['mabi'].endswith('f') else ''}")
    # XW (platform.txt build.march_xw): only where every series the board's
    # parts belong to has it, so CH32V103 (QingKe V3A) never gets it.
    if all(SERIES_XW.get(r["series"], False) for r in rows):
        lines.append(f"{board}.build.march_xw=_xwchc")
    # The clock: the CPU Clock menu's first entry where there is one.
    menu = CLOCK_MENU.get(series)
    clk = clock_for(None, menu[0][1] * 1000000 if menu else None, menu[0][2] * 1000000 if menu else None)
    latency = clk["latency"] if clk["latency"] is not None else fam["flash_latency"]
    f_cpu = f"{menu[0][2] * 1000000}L" if menu else fam["f_cpu"]
    lines.append(f"{board}.build.f_cpu={f_cpu}")
    if fam.get("h41x_clock"):
        # The first CPU Clock entry's, as build.f_cpu is.
        lines += h41x_clock_hz(board, menu[0][2] * 1000000 * clk["h41x"]["fpre_div"], menu[0][2] * 1000000)
    lines.append(f"{board}.build.series={series}")
    # The debugger's register view (platform.txt debug.svd_file): one SVD per family.
    lines.append(f"{board}.build.svd={cfg['family']}")
    lines.append(f"{board}.build.startup_defines={fam['defines']}")
    # One stem, three file names: platform.txt builds vectors_*.inc, irqn_*.h
    # and exti_*.h from it. Keeping it a single property is what lets a menu
    # entry move a part to another die variant in one line.
    lines.append(f"{board}.build.vector_variant={cfg['vectors']}")
    lines.append(f"{board}.build.clock_init=clock_init_{cfg['family'].lower()}.h")
    # Wait states belong to the clock, not to the family: CH32V103 needs 0 at
    # 8 MHz and 2 at 72. Taken from the configuration that was resolved for
    # this F_CPU; families whose setters never write ACTLR fall back to the
    # value in FAMILY, which is 0 and never reaches the register (their
    # LATENCY mask is 0).
    lines.append(
        f"{board}.build.core_defines="
        f"-DCH32RV_GPIO_PORT_WIDTH={fact['port_width']} "
        f"-DCH32RV_SYSTICK_64={fam['systick64']} "
        f"-DCH32RV_SYSTICK_V103={1 if cfg['family'] == 'CH32V103' else 0} "
        f"-DCH32RV_HSI_HZ={fact['hsi_hz']} "
        f"-DCH32RV_ADC_BITS={fam['adc_bits']} "
        f"-DCH32RV_I2C_HAS_RTR={fam['i2c_has_rtr']} "
        f"-DCH32RV_HPRE_LINEAR={fact['hpre_linear']} "
        f"-DCH32RV_FLASH_ACTLR_LATENCY_MASK={fact['latency_mask']:#x}u "
        f"-DCH32RV_ADC_MAX_HZ={fact['adc_max_hz']}u"
        + (f" -DCH32RV_ADC_MIN_HZ={fact['adc_min_hz']}u" if fact['adc_min_hz'] else "")
        + (" -DCH32RV_ADC_CLK_CTLR3=1" if fact['adc_clk_ctlr3'] else "")
        + (f" -DCH32RV_LSI_HZ={fact['lsi_hz']}u" if fact['lsi_hz'] else "")
        + (" -DCH32RV_PFIC_RESET_SCTLR=1" if fact['pfic_reset_sctlr'] else "")
        # HPE (INTSYSCR bit 0, set by the startup code): the interrupt
        # handlers leave the integer caller-saved registers to the hardware
        # (CH32RV_INTERRUPT, internal/ch32rv_irq.h). Not on CH32V103.
        + (" -DCH32RV_HPE=1" if intsyscr_hpe(fam['defines']) else "")
        + (f" -DCH32RV_IWDG_BASE={fact['iwdg_base']:#x}u"
           if fact['iwdg_base'] else "")
        + (f" -DCH32RV_RNG_BASE={fact['rng_base']:#x}u"
           if fact['rng_base'] else "")
        # data1 is not passed: it is data0 + 4 everywhere, checked when the
        # table is read, and two properties that must agree is one too many.
        + (f" -DCH32RV_DM_DATA0_ADDR={fact['dm_data0']:#x}u"
           if fact['dm_data0'] else "")
        + (f" -DCH32RV_AFIO_PCFR1_OFFSET={fact['afio_pcfr1']:#x}u"
           if fact['afio_pcfr1'] is not None else "")
        + (f" -DCH32RV_AFIO_PCFR2_OFFSET={fact['afio_pcfr2']:#x}u"
           if fact['afio_pcfr2'] is not None else "")
        # Only where they differ from the core's defaults (ch32rv_registers.h,
        # ch32rv_gpio.h), so the families that match keep their command line.
        + (f" -DCH32RV_AFIO_EXTICR_OFFSET={fact['afio_exticr']:#x}u"
           if fact['afio_exticr'] not in (None, 0x08) else "")
        + (f" -DCH32RV_RCC_RSTSCKR_OFFSET={fact['rcc_rstsckr']:#x}u"
           if fact['rcc_rstsckr'] not in (None, 0x24) else "")
        + (f" -DCH32RV_AFIO_AFLR_OFFSET={fact['afio_aflr']:#x}u"
           if fact['afio_aflr'] not in (None, 0x20) else "")
        + (f" -DCH32RV_AFIO_AF_PORTS={fact['afio_af_ports']}u"
           if fact['afio_af_ports'] not in (0, 5) else ""))
    # Its own property, not part of core_defines: a part entry has to be able
    # to replace it outright, and a menu value that referred back to the board
    # value would be referring to itself.
    board_clock = clock_defines(clk, latency)
    lines.append(f"{board}.build.clock_defines={board_clock}")
    if series == "CH32V208":
        lines.append(f"{board}.build.clock_hse_defines={v208_hse_defines(clk)}")
    elif hse_series(series):
        # The first CPU Clock entry's, as build.clock_defines is: what a build
        # without the menu (a bare FQBN) gets with clocksrc=crystal.
        lines.append(f"{board}.build.clock_hse_defines="
                     f"{hse_defines_for(series, menu[0][0], clk, latency, fam, clock_for)}")
    lines.append("")

    ld_files = {}

    loadcode = LOADCODE_RAM.get(cfg["family"])

    def far_bytes(flash: int, split: bool = False) -> int:
        """The code flash past the zero-wait part this build links (FLASH_FAR, CH32RV_FLASH_FAR_STORE): what the
        datasheet's note gives (CH32V20x_30xDS0, the product table's note 1: 480K - R0WAIT on V203RB, 224K - R0WAIT
        on the other V203s), read and written from a sketch on V203C8T6 and read to its end on V203RBT6
        (2026-12-04). V407 / V467: the part's code flash past the zero-wait part, parts.csv's code_flash_total_bytes
        (CH32V407DS0 1.4.2: 992K, 512K + 480K or 576K + 416K with 64K of the SRAM given to it; V407KEU6 480K, all of
        it zero-wait). X305 / X315: the same column (480K; read to its end on X315MCU6). 0 elsewhere."""
        if series == "CH32V203":
            return (480 if split or flash == 128 * 1024 else 224) * 1024 - flash
        if split and series in ("CH32V303", "CH32V305", "CH32V307", "CH32V317"):
            return 480 * 1024 - flash    # the Flash / RAM Split parts' die (ramsplit_menu)
        if series in ("CH32V407", "CH32V467", "CH32X305", "CH32X315"):
            totals = {int(r["flash_bytes"]): int(r["code_flash_total_bytes"])
                      for r in rows if r.get("code_flash_total_bytes")}
            total = max(totals.values()) if split else totals.get(flash, flash)
            return max(total - flash, 0)
        return 0

    def ld_for(flash: int, sram: int, split: bool = False) -> str:
        name = f"{series.lower()}_{kb(flash)}k_{kb(sram)}k.ld"
        far = far_bytes(flash, split)
        far_line = (f"    FLASH_FAR (r) : ORIGIN = 0x{flash:08x}, LENGTH = {far}\n")
        up = series in UPDATE_LOADER
        on = "DEFINED(_ch32rv_update_loader)"
        up_note = ("/* Remote Update (the menu: _ch32rv_update_loader): the loader, the sketch, a received one and the one\n"
                   " * before, the three of one size; three records, one erase unit each, at the end of the flash. */\n")
        up_tail = ("\nASSERT(!DEFINED(_ch32rv_update_loader) || _ch32rv_image_end - _ch32rv_ld_app <= _ch32rv_ld_area,\n"
                   "       \"the sketch is larger than Remote Update takes: a third of the flash behind the loader\")\n")
        if name not in ld_files:
            if loadcode:
                origin, length = loadcode
                ld_files[name] = (
                    ld_header()
                    + f"/* FLASH {kb(flash)}K, SRAM {kb(sram)}K, of which the {kb(length)}K at\n"
                    + f" * 0x{origin:08x} holds the code and the data (CH32RV_LOADCODE).\n"
                    + " * The image's part of the code flash: all of it, or the App Start menu's\n"
                    + " * (_ch32rv_app_start / _ch32rv_app_size, --defsym) */\n"
                    + "ENTRY( _start )\n\n"
                    + ((lambda u: up_note
                        + f"_ch32rv_ld_base = 0x{u['base']:x}; _ch32rv_ld_app = 0x{u['app']:x};"
                        + f" _ch32rv_ld_area = 0x{u['area']:x};\n"
                        + f"_ch32rv_ld_stage = 0x{u['stage']:x}; _ch32rv_ld_backup = 0x{u['backup']:x};\n"
                        + f"_ch32rv_ld_apprec = 0x{u['apprec']:x}; _ch32rv_ld_bdesc = 0x{u['bdesc']:x};"
                        + f" _ch32rv_ld_journal = 0x{u['journal']:x};\n"
                        + "ASSERT(!(DEFINED(_ch32rv_update_loader) && DEFINED(_ch32rv_app_start)),\n"
                        + "       \"Remote Update is not for an image behind another bootloader (App Start)\")\n\n")(update_layout(series, flash, flash))
                       if up else "")
                    + "MEMORY\n{\n"
                    + (f"    LOADER (rx) : ORIGIN = _ch32rv_ld_base, LENGTH = {on} ? _ch32rv_ld_app - _ch32rv_ld_base : 0\n"
                       + f"    FLASH (rx) : ORIGIN = {on} ? _ch32rv_ld_app : DEFINED(_ch32rv_app_start) ? _ch32rv_app_start : 0,\n"
                       + f"                 LENGTH = {on} ? _ch32rv_ld_area : DEFINED(_ch32rv_app_size) ? _ch32rv_app_size : {flash}\n"
                       if up else
                       "    FLASH (rx) : ORIGIN = DEFINED(_ch32rv_app_start) ? _ch32rv_app_start : 0x00000000,\n"
                       + f"                 LENGTH = DEFINED(_ch32rv_app_size) ? _ch32rv_app_size : {flash}\n")
                    + far_line
                    + f"    RAM (xrw)  : ORIGIN = 0x{origin:08x}, LENGTH = {length}\n"
                    + "".join(f"    {name} (xrw) : ORIGIN = 0x{o:08x}, LENGTH = {n}\n"
                              for name, o, n in LOADCODE_TCM.get(cfg["family"], ()))
                    + "}\n\n"
                    + ("SECTIONS { .loader : { KEEP(*(.loader)) } >LOADER }\n" if up else "")
                    + "INCLUDE sections_loadcode.ld\n"
                    + (up_tail if up else ""))
            elif up:
                u = update_layout(series, flash, flash + far)
                ld_files[name] = (
                    ld_header()
                    + f"/* FLASH {kb(flash)}K, SRAM {kb(sram)}K */\n"
                    + "ENTRY( _start )\n\nMEMORY\n{\n"
                    + f"    LOADER (rx) : ORIGIN = 0x00000000, LENGTH = {on} ? 0x{u['loader']:x} : 0\n"
                    + f"    FLASH (rx) : ORIGIN = {on} ? 0x{u['app']:x} : 0x00000000, LENGTH = {on} ? 0x{u['area']:x} : {flash}\n"
                    + f"    FLASH_FAR (r) : ORIGIN = 0x{flash:08x}, LENGTH = {on} ? {u['far']} : {far}\n"
                    + f"    RAM (xrw)  : ORIGIN = 0x20000000, LENGTH = {sram}\n"
                    + "}\n\n" + up_note
                    + "".join(f"_ch32rv_ld_{k} = 0x{u[k]:x};" + ("\n" if k in ("area", "backup", "journal") else " ")
                              for k in ("base", "app", "area", "stage", "backup", "apprec", "bdesc", "journal"))
                    + "SECTIONS { .loader : { KEEP(*(.loader)) } >LOADER }\n"
                    + "INCLUDE sections.ld\n" + up_tail)
            else:
                ld_files[name] = (
                    ld_header()
                    + f"/* FLASH {kb(flash)}K, SRAM {kb(sram)}K */\n"
                    + "ENTRY( _start )\n\nMEMORY\n{\n"
                    + f"    FLASH (rx) : ORIGIN = 0x00000000, LENGTH = {flash}\n"
                    + far_line
                    + f"    RAM (xrw)  : ORIGIN = 0x20000000, LENGTH = {sram}\n"
                    + "}\n\nINCLUDE sections.ld\n")
        return name

    def limits(flash: int, sram: int) -> tuple[int, int]:
        """upload.maximum_size / maximum_data_size: with the code copied into
        RAM, both share the one RAM region, which bounds either alone."""
        if loadcode:
            return min(flash, loadcode[1]), loadcode[1]
        return flash, sram

    # "Any" entry first, so it is the menu default. It declares the smallest
    # flash and RAM in the series: a binary built for it fits every part, and
    # the stack (top of RAM) always lands inside real memory.
    min_flash = min(int(r["flash_bytes"]) for r in rows)
    min_sram = min(int(r["sram_bytes"]) for r in rows)
    entries = [("ANY", f"Any {series} ({kb(min_flash)}K/{kb(min_sram)}K)",
                min_flash, min_sram)]
    for r in rows:
        flash, sram = int(r["flash_bytes"]), int(r["sram_bytes"])
        entries.append((r["part_number"],
                        f"{r['part_number']} ({r['package']}, {kb(flash)}K/{kb(sram)}K)",
                        flash, sram))

    # rows is sorted smallest flash first, so the ANY fallback below lands on
    # the smallest part ch32rv knows - which is what ANY declares.
    # ANY has the split when every part of the series does (V307, V317; not V303).
    split_parts = {pn for pn, _, _, _ in entries[1:] if ramsplit_part(pn) and not loadcode}
    split_any = bool(split_parts) and len(split_parts) == len(entries) - 1
    update_areas = []      # the sketch's limit with Remote Update, of every part and split
    for pn, label, flash, sram in entries:
        pfx = f"{board}.menu.part.{pn}"
        split = pn in split_parts or (pn == "ANY" and split_any)
        lines.append(f"{pfx}={label}")
        # The part goes to CH32RV_PART_<pn>; ARDUINO_<board> stays the board's
        # (platform.txt), whichever part is picked.
        lines.append(f"{pfx}.build.part={pn}")
        if split:
            # The menu's split: every one of its linker scripts exists for this series.
            for _, _, f_kb, r_kb, _, _ in ramsplit_entries(series):
                ld_for(f_kb * 1024, r_kb * 1024, split=True)
            lines.append(f"{pfx}.build.ldscript={series.lower()}_{{build.ramsplit_ld}}.ld")
            lines.append(f"{pfx}.build.ramsplit_defines={{build.ramsplit_user}}")
            lines.append(f"{pfx}.build.flash_size={{build.ramsplit_flash}}")
            lines.append(f"{pfx}.build.ram_size={{build.ramsplit_ram}}")
            lines.append(f"{pfx}.build.flash_far_size={{build.ramsplit_far}}")
            if not split_any:
                # the largest of the splits: the entry has one number (ramsplit_menu)
                lines.append(f"{pfx}.upload.maximum_size={max(e[2] for e in ramsplit_entries(series)) * 1024}")
                lines.append(f"{pfx}.upload.maximum_data_size={max(e[3] for e in ramsplit_entries(series)) * 1024}")
            if series in UPDATE_LOADER:
                lines.append(f"{pfx}.build.update_flash={{build.ramsplit_update_flash}}")
                lines.append(f"{pfx}.build.update_far={{build.ramsplit_update_far}}")
                update_areas += [update_layout(series, f_kb * 1024, f_kb * 1024 + far_bytes(f_kb * 1024, True))["area"]
                                 for _, _, f_kb, _, _, _ in ramsplit_entries(series)]
        else:
            lines.append(f"{pfx}.build.ldscript={ld_for(flash, sram)}")
            if far_bytes(flash):
                lines.append(f"{pfx}.build.flash_far_size={far_bytes(flash)}")
            if series in UPDATE_LOADER:
                u = update_layout(series, flash, flash + far_bytes(flash))
                update_areas.append(u["area"])
                lines.append(f"{pfx}.build.update_flash={u['area']}")
                lines.append(f"{pfx}.build.update_far={u['far']}")
            max_code, max_data = limits(flash, sram)
            lines.append(f"{pfx}.upload.maximum_size={max_code}")
            lines.append(f"{pfx}.upload.maximum_data_size={max_data}")
        # `auto` for a series ch32rv has no name for: see ch32rv_chip().
        known = ch32rv_chip(pn, series, ordered, ch32rv)
        # A series ch32rv has no name for flashes nothing: its own name, which
        # ch32rv refuses with target-not-in-db (see ch32rv_chip()).
        lines.append(f"{pfx}.build.ch32rv_chip={known or series}")
        # No `chip` for ch32rv's monitor: it only checks the attached chip
        # against it, after attaching, and finds everything it reads by from the
        # chip ID; the IDE 2 keeps a monitor's settings per board, port and
        # protocol whatever the menus say, so a part number left from another
        # Part Number entry would refuse the next one (2026-11-25, [ch32rv]).
        # ANY deliberately keeps the board's variant: it already declares the
        # smallest flash in the series, so it is the "not a specific part"
        # entry and a part that needs its own table has to be picked by name.
        if pn in die:
            lines.append(f"{pfx}.build.vector_variant={die[pn]}")
            # A different die can also mean a different PLL encoding, so the
            # clock setting is re-resolved for this part. Emitted only when it
            # actually differs, so the menu stays readable.
            part_clk = clock_for(pn, menu[0][1] * 1000000 if menu else None, menu[0][2] * 1000000 if menu else None)
            part_clock = clock_defines(part_clk, part_clk["latency"] if part_clk["latency"] is not None
                                       else fam["flash_latency"])
            if part_clock != board_clock:
                if menu:
                    raise SystemExit(f"ERROR: {pn}: its die needs its own clock setting, "
                                     "which the CPU Clock menu cannot carry yet")
                lines.append(f"{pfx}.build.clock_defines={part_clock}")
        lines.append("")

    if menu:
        lines += clock_menu(board, series, menu, fam, fact, clock_for)
        if hse_series(series):
            lines += clocksrc_menu(board, series)
        lines.append("")
    elif hse_series(series):
        lines += clocksrc_menu(board, series)
        lines.append("")
    lines += rtcclock_menu(board, series)
    lines += opt_menu(board)
    lines.append("")
    lines += rtlib_menu(board, min_flash)
    lines.append("")
    lines += parsefloat_menu(board)
    lines.append("")
    if fam.get("h41x_clock"):
        lines += core_menu(board, fam)
        lines.append("")
        lines += v5f_erratum_menu(board, fam)
        lines.append("")
        lines += vio18_menu(board)
        lines.append("")
    if split_parts:
        lines += ramsplit_menu(board, series, split_any)
        lines.append("")
    if series in RSTPIN:
        lines += rstpin_menu(board, series)
        lines.append("")
    if series in IWDG_SERIES:
        lines += iwdg_menu(board)
        lines.append("")
    lines += erase_menu(board)
    lines.append("")
    lines += unprotect_menu(board)
    lines.append("")
    lines += debug_level_menu(board)
    lines.append("")
    lines.append("")
    lines += stack_menu(board, LOADCODE_RAM[cfg["family"]][1] if loadcode else min_sram, bool(loadcode))
    lines.append("")
    lines += stackcheck_menu(board)
    lines.append("")
    if series in UPDATE_LOADER:
        lines += update_menu(board, series, update_areas)
        lines.append("")

    return "\n".join(lines), ld_files


# Menus only a product board has (add_menus in its toml): what its own bootloader or wiring brings.
ADD_MENUS = {"appstart": lambda board: app_start_menu(board, 1 << 30)}


def product_board(spec: dict, base_block: str, pin_menus: list, source: str) -> str:
    """A product board (tools/generate/boards/*.toml): the generic board `base` with the rules on
    top - one fixed part (the Part Number menu keeps a single ANY entry with that part's lines),
    menus dropped, menu defaults moved, entries relabelled, properties set. The pin menus are made again over that
    one part (pin_menus). Everything else is the generic board's, so it follows the series."""
    base, board, part = spec["base"], spec["id"], spec["part"]
    drop = set(spec.get("drop_menus", [])) | {"part"}
    lines = [ln for ln in base_block.splitlines() if ln.startswith(base + ".")]
    out, menus = [], {}
    for ln in lines:
        key = board + ln[len(base):]
        m = re.match(rf"{board}\.menu\.(\w+)\.([\w.-]+?)(\.[\w.-]+)?=", key)
        if not m:
            out.append(key)
            continue
        menu, entry = m.group(1), m.group(2)
        if menu.startswith("pin_"):
            continue                              # made again over the board's part below
        if menu == "part" and entry == part:
            out.append(re.sub(rf"\.menu\.part\.{part}(=|\.)", r".menu.part.ANY\1", key))
            continue
        if menu in drop:
            continue
        menus.setdefault(menu, {}).setdefault(entry, []).append(key)
    for menu in spec.get("add_menus", []):
        if menu not in ADD_MENUS or menu in menus:
            raise SystemExit(f"ERROR: {source}: {menu!r} is not a menu a product board can add to {base}")
        for ln in ADD_MENUS[menu](board):
            entry = re.match(rf"{board}\.menu\.{menu}\.([\w-]+)", ln).group(1)
            menus.setdefault(menu, {}).setdefault(entry, []).append(ln)
    for menu, entry in spec.get("defaults", {}).items():
        entries = menus.get(menu)
        if not entries or entry not in entries:
            raise SystemExit(f"ERROR: {source}: no {menu} entry {entry!r} in {base} to make the default")
        order = [entry] + [e for e in entries if e != entry]
        fixed = {}
        for e in order:
            fixed[e] = [re.sub(r" \(default\)$", "", ln) if "=" in ln and ln.split("=", 1)[0].count(".") == 3
                        else ln for ln in entries[e]]
        head = fixed[entry][0]
        fixed[entry][0] = head + " (default)"
        menus[menu] = fixed
    for menu, relabel in spec.get("labels", {}).items():
        entries = menus.get(menu)
        for entry, label in relabel.items():
            if not entries or entry not in entries:
                raise SystemExit(f"ERROR: {source}: no {menu} entry {entry!r} in {base} to relabel")
            head = entries[entry][0]
            default = " (default)" if head.endswith(" (default)") else ""
            entries[entry][0] = head.split("=", 1)[0] + "=" + label + default
    part_lines = [ln for ln in out if ".menu.part.ANY" in ln]
    if not part_lines:
        raise SystemExit(f"ERROR: {source}: part {part} is not in {base}'s Part Number menu")
    label = spec.get("part_label", part)
    part_lines[0] = f"{board}.menu.part.ANY={label}"
    plain = [ln for ln in out if ".menu.part.ANY" not in ln]
    props = {ln.split("=", 1)[0]: ln for ln in plain}
    for k, v in spec.get("set", {}).items():
        props[f"{board}.{k}"] = f"{board}.{k}={v}"
    text = [f"# {board}: generated from tools/generate/boards/{source} over {base}"]
    text += list(props.values()) + [""] + part_lines + [""]
    for menu, entries in menus.items():
        for e in entries.values():
            text += e
        text.append("")
    text += pin_menus
    return "\n".join(text) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--tables", required=True, type=pathlib.Path)
    ap.add_argument("--platform", required=True, type=pathlib.Path)
    ap.add_argument("--check", action="store_true",
                    help="verify committed files match regeneration; do not write")
    ap.add_argument("--diff", action="store_true",
                    help="with --check, print a unified diff of each drifting file")
    args = ap.parse_args()
    args.check = args.check or args.diff

    products = read_table(args.tables, "parts.csv")
    commit = source_commit(args.tables)

    interrupts, vector_forms = load_interrupts()
    pads, adc, adc_all, unresolved = load_pin_tables(args.tables)
    # Where one (instance, route, role) names several pads. Not an error - see
    # load_pin_routes - but the pick has to be visible rather than silent.
    route_alts = ROUTE_ALTS
    uarts = load_uart_pins(args.tables, route_alts)
    UART_FLOW.update(load_uart_flow_pins(args.tables, route_alts))
    i2cs = load_i2c_pins(args.tables, route_alts)
    spis = load_spi_pins(args.tables, route_alts)
    dacs = load_dac_pins(args.tables, route_alts)
    CAN_PINS.update(load_can_pins(args.tables, route_alts))
    I2S_PINS.update(load_pin_routes(args.tables, I2S_SIGNAL_RE, I2S_ROUTE_ORDER, "i2s", route_alts))
    LPTIM_PINS.update(load_pin_routes(args.tables, LPTIM_SIGNAL_RE, I2S_ROUTE_ORDER, "lptim", route_alts))
    QSPI_PINS.update(load_pin_routes(args.tables, QSPI_SIGNAL_RE, I2S_ROUTE_ORDER, "qspi", route_alts))
    LTDC_PINS.update(load_pin_routes(args.tables, LTDC_SIGNAL_RE, I2S_ROUTE_ORDER, "ltdc", route_alts))
    DFSDM_PINS.update(load_pin_routes(args.tables, DFSDM_SIGNAL_RE, I2S_ROUTE_ORDER, "dfsdm", route_alts))
    SAI_PINS.update(load_pin_routes(args.tables, SAI_SIGNAL_RE, I2S_ROUTE_ORDER, "sai", route_alts))
    DVP_PINS.update(load_pin_routes(args.tables, DVP_SIGNAL_RE, I2S_ROUTE_ORDER, "dvp", route_alts))
    with (args.tables / "index" / "capabilities.csv").open(newline="") as f:
        DVP_SERIES.update(r["series"] for r in csv.DictReader(f) if r["capability"] == "dvp")
    OPA_PINS.update(load_opa_pins(args.tables))
    USBPD_CC.update(load_usbpd_cc(args.tables))
    TIM_DT2.update(load_tim_dt2(args.tables))
    _mco_field, _mco_pads = load_mco(args.tables)
    MCO_FIELD.update(_mco_field)
    MCO_PADS.update(_mco_pads)
    _pioc_pads, _pioc_block = load_pioc(args.tables)
    PIOC_PADS.update(_pioc_pads)
    PIOC_BLOCK.update(_pioc_block)
    ADC_JTRIGGERS.update(load_adc_jtriggers(args.tables))
    ADC_TRIGGERS.update(load_adc_jtriggers(args.tables, "regular", "EXTSEL", "SWSTART"))
    SLTIM_BASE.update({r["family"]: int(r["address"], 16)
                       for r in read_table(args.tables, "register_map.csv", ("family", "block", "register", "address"))
                       if r["block"] == "TIM3" and r["register"] == "TIM3_CTLR"})
    SLTIM_DMA.update(load_sltim_dma(args.tables))
    OPA_CMP_SELECTS.update(load_opa_cmp_selects(args.tables))
    CMP_PADS.update(load_cmp_pads(args.tables))
    TIMER_ITR.update(load_timer_itr(args.tables))
    ch32rv = load_ch32rv_chips()
    remap = load_remap_fields(args.tables)
    wide_timers = load_wide_timers(args.tables)
    timer_capabilities = load_timer_capabilities(args.tables)
    clock_enables = load_clock_enables(args.tables)
    adc_bases = load_adc_bases(args.tables)
    esig = load_esig(args.tables)
    ADC_INTERNAL.update(load_adc_internal(args.tables))
    PVD.update(load_pvd(args.tables))
    cores = {r["series"]: r["core"]
             for r in read_table(args.tables, "series.csv", ("series", "core"))}
    SERIES_XW.update(load_series_xw(args.tables))
    pwm = load_pwm_pins(args.tables)
    timer_pads = load_timer_pads(args.tables)
    timer_remaps = load_timer_remap_fields(args.tables)
    uart_dma = load_uart_dma(args.tables)
    RTC_LSE_FAMILIES.update(load_rtc_lse_families(args.tables))
    SPI_DMA.update(load_spi_dma(args.tables))
    ADC_DMA.update(load_adc_dma(args.tables))
    DMA_BLOCKS.update(load_dma_blocks(args.tables))
    DAC_DMA.update(load_dac_dma(args.tables))
    TIM_UP_DMA.update(load_timer_up_dma(args.tables))
    DAC_TRIGGERS.update(load_dac_triggers(args.tables))
    ADC_DUAL.update(load_adc_dual(args.tables))
    REG_BLOCKS.update(load_dma_blocks(args.tables))
    argb = load_argb(args.tables)
    sdio = load_sdio(args.tables)
    gpio_speed = load_gpio_speed(args.tables)
    DEBUG_PADS.update(load_debug_pads(args.tables))
    errata_ids = load_errata_ids(args.tables)
    facts = load_family_facts(args.tables, pads, products)
    die = load_die_variants(args.tables)
    die_macro_series, die_macro_part = load_die_macros(args.tables)
    clock_configs_t, clock_symbols_t, clock_prescalers_t = load_clock(args.tables)
    register_addresses_t = load_register_addresses(args.tables)
    svd_blocks_t = read_table(args.tables, "register_blocks.csv", ("family", "block", "type", "base_address"))
    svd_registers_t = read_table(args.tables, "registers.csv",
                                 ("family", "type", "register", "offset", "width_bits", "field", "kind", "bits", "access", "description"))
    clock_init_t, clock_functions_t = load_clock_init(args.tables)
    disagreements = check_family_facts(args.tables, facts)
    if disagreements:
        print("ERROR: hand-written values disagree with ch32-device-data:",
              file=sys.stderr)
        for line in disagreements:
            print(f"  {line}", file=sys.stderr)
        return 1
    stale = sorted((set(UNUSABLE_PADS) | set(BEHAVIORAL_ERRATA)) - errata_ids)
    if stale:
        print(f"ERROR: UNUSABLE_PADS / BEHAVIORAL_ERRATA reference errata ids that "
              f"no longer exist in ch32-device-data: {stale}", file=sys.stderr)
        return 1

    by_board = {}
    for r in products:
        board = SKU_BOARD_OVERRIDE.get(r["part_number"], r["series"])
        if board in SERIES_CONFIG:
            by_board.setdefault(board, []).append(r)

    forbidden = load_forbidden_pads(args.tables)
    BUS2_ENABLE.update(load_bus2_enables(args.tables))
    resolve_pin_candidates(by_board, [uarts, UART_FLOW, i2cs, spis, dacs, CAN_PINS, I2S_PINS, LPTIM_PINS, QSPI_PINS, LTDC_PINS, DFSDM_PINS, SAI_PINS, DVP_PINS], forbidden)
    USB_PADS.clear()
    USB_PADS.update(load_usb_pads(args.tables))

    missing = [s for s in SERIES_CONFIG if s not in by_board]
    if missing:
        print(f"ERROR: no products for series {missing}", file=sys.stderr)
        return 1

    outputs = {}
    boards_blocks = []
    used_variants = set()
    for series in sorted(SERIES_CONFIG, key=series_menu_order):
        rows = by_board[series]
        block, ld_files = gen_board(
            series, rows, ch32rv, facts, die,
            lambda part=None, sysclk=None, hclk=None, source="HSI", series=series: resolve_clock(
                SERIES_CONFIG[series]["family"],
                sysclk or FAMILY[SERIES_CONFIG[series]["family"]].get(
                    "sysclk", int(FAMILY[SERIES_CONFIG[series]["family"]]["f_cpu"].rstrip("L"))),
                die_macro_part.get(part) if part else die_macro_series.get(series),
                facts[SERIES_CONFIG[series]["family"]]["hsi_hz"],
                clock_configs_t, clock_symbols_t, clock_prescalers_t,
                hclk or int(FAMILY[SERIES_CONFIG[series]["family"]]["f_cpu"].rstrip("L")), source))
        parts = sorted({r["part_number"] for r in rows})
        variant_text = gen_pins(series, rows, pads, adc, uarts, i2cs, spis, dacs, pwm,
                                interrupts[SERIES_CONFIG[series]['vectors']], remap,
                                route_alts, wide_timers, timer_capabilities, forbidden,
                                clock_enables, adc_all, adc_bases, cores, esig,
                                timer_pads, timer_remaps, uart_dma, argb, sdio, gpio_speed)
        block = block.rstrip("\n") + "\n" + "\n".join(
            periph_menu(series, series, parts,
                        {"usart": uarts, "i2c": i2cs, "spi": spis}, remap,
                        forbidden, variant_text)) + "\n\n"
        boards_blocks.append(block)
        used_variants.add(SERIES_CONFIG[series]["vectors"])
        # A part on another die variant needs that table emitted too.
        used_variants.update(die[r["part_number"]] for r in rows
                             if r["part_number"] in die)
        for name, content in ld_files.items():
            outputs[args.platform / "variants" / series / name] = content
        outputs[args.platform / "variants" / series / "pins_arduino.h"] = variant_text

    # What the one-to-many lookups resolved, grouped by route kind. Printed
    # every run rather than only on change: "the generator picked one of
    # several" is a standing property of the tables, not an incident, and the
    # counts moving is the signal worth noticing.
    if route_alts:
        by_route: dict = {}
        for (kind, part, index, route, role) in route_alts:
            key = ("af-N" if route.startswith("af-") else
                   "remap-N" if route.startswith("remap-") else route)
            by_route.setdefault(key, []).append((kind, part, index, route, role))
        summary = ", ".join(f"{k} {len(v)}" for k, v in sorted(by_route.items()))
        print(f"note: {len(route_alts)} (instance, route, role) combinations name "
              f"several pads ({summary}); resolved by rule - no debug/strap "
              f"pads, prefer series-wide pads, then table order. Alternatives "
              f"are written into the variant headers.")
        # remap-N is the exclusive kind: one field value moves a whole set of
        # pads, so two pads for one role there is a table problem rather than a
        # choice. Named, not fatal - upstream is working through them (F-27/F-28).
        exclusive = sorted(by_route.get("remap-N", []))
        for kind, part, index, route, role in exclusive:
            pads = ", ".join(pad_name(*x)
                             for x in route_alts[(kind, part, index, route, role)])
            print(f"  WARNING: {part} {kind}{index} {route} {role}: {pads} "
                  f"(a remap route is exclusive; two pads means the table "
                  f"disagrees with itself)")

    generated_parts = {r["part_number"] for rows in by_board.values() for r in rows}
    blocked = sorted(p for p in unresolved if p[0] in generated_parts)
    if blocked:
        print("ERROR: pads with no port assignment in a generated series "
              "(add to NON_PORT_PADS if they are not GPIO port bits): "
              f"{blocked}", file=sys.stderr)
        return 1

    named_board_dir = pathlib.Path(__file__).parent / "boards"
    named_boards = []
    pins_by_kind = {"usart": uarts, "i2c": i2cs, "spi": spis}
    block_of = {re.match(r"(\w+)\.name=", b).group(1): b for b in boards_blocks}
    for path in sorted(named_board_dir.glob("*.toml")):
        spec = tomllib.loads(path.read_text(encoding="utf-8"))
        base = spec["base"]
        variant_text = outputs[args.platform / "variants" / base / "pins_arduino.h"]
        pin_menus = periph_menu(spec["id"], base, [spec["part"]], pins_by_kind, remap, forbidden, variant_text)
        named_boards.append(product_board(spec, block_of[base], pin_menus, path.name))
    outputs[args.platform / "boards.txt"] = (
        gen_header() + "\n" + MENU_HEADER + "\n" + "\n".join(boards_blocks)
        + ("\n# Product boards (L2): the generic boards with the rules of tools/generate/boards/*.toml\n\n"
           + "\n".join(named_boards) if named_boards else ""))

    for variant in sorted(used_variants):
        if variant not in interrupts:
            print(f"ERROR: no interrupt table for variant {variant} "
                  f"(rebuild with tools/generate/import_vectors.py)", file=sys.stderr)
            return 1
        outputs[args.platform / "cores" / "arduino" / "internal" / f"vectors_{variant}.inc"] = \
            gen_vectors(variant, interrupts[variant],
                        vector_forms[variant],
                        {name for name, _ in exti_groups(variant, interrupts[variant])})
        outputs[args.platform / "cores" / "arduino" / "internal" / f"irqn_{variant}.h"] = \
            gen_irqns(variant, interrupts[variant])
        outputs[args.platform / "cores" / "arduino" / "internal" / f"exti_{variant}.h"] = \
            gen_exti(variant, interrupts[variant])

    for family in sorted({SERIES_CONFIG[s]["family"] for s in SERIES_CONFIG}):
        steps = clock_init_t.get(family)
        if not steps:
            raise SystemExit(f"ERROR: clock_init.csv has no SystemInit steps "
                             f"for {family}")
        outputs[args.platform / "cores" / "arduino" / "internal" /
                f"clock_init_{family.lower()}.h"] = \
            gen_clock_init(family, steps, clock_symbols_t,
                           flash_writes(family, clock_configs_t, register_addresses_t),
                           ([(n + 1, name, clock_functions_t[(family, name)], "")
                             for n, name in enumerate(sequenced_configs(family, clock_configs_t))]
                            if FAMILY[family].get("sequenced_clock") else [])
                           + ([(n + 1, name, clock_functions_t[(family, name)], "HSE_")
                               for n, name in enumerate(sequenced_configs(family, clock_configs_t, "HSE"))]
                              if FAMILY[family].get("hse_sequenced") else []))

    for family in sorted({SERIES_CONFIG[s]["family"] for s in SERIES_CONFIG}):
        outputs[args.platform / "debug" / "svd" / f"{family}.svd"] = gen_svd(
            family, [r for r in svd_blocks_t if r["family"] == family],
            [r for r in svd_registers_t if r["family"] == family])

    # Last: gen_lock checks that every table actually read is inside the
    # manifest it pins, so every loader above has to have run first.
    if source_is_dirty(args.tables):
        print("WARNING: the tables have uncommitted changes, so the manifest "
              f"hash about to be written may not describe commit {commit[:12]}",
              file=sys.stderr)
    outputs[args.platform / LOCK_REL] = gen_lock(args.tables, commit)

    drift = 0
    additive, rewritten = [], []
    for path, content in outputs.items():
        if args.check:
            on_disk = path.read_text(encoding="utf-8") if path.exists() else None
            if on_disk != content:
                print(f"DRIFT: {path}")
                diff = list(difflib.unified_diff(
                    (on_disk or "").splitlines(keepends=True),
                    content.splitlines(keepends=True),
                    fromfile=f"a/{path}", tofile=f"b/{path}"))
                # Nothing removed means the tables only gained facts: a new
                # route, pad or part number. Something removed means an
                # existing one moved, which can change what a sketch compiles
                # to. Worth separating, because only the second kind has to be
                # understood before it is adopted. This reading only works
                # because the header carries no commit id: when it did, every
                # file lost a line on every bump and the signal was buried.
                changed = any(ln.startswith("-") and not ln.startswith("---")
                              for ln in diff)
                if path.as_posix().endswith(LOCK_REL):
                    pass          # the pin itself always moves; not a finding
                else:
                    (rewritten if changed else additive).append(path)
                if args.diff:
                    sys.stdout.writelines(diff)
                drift = 1
            else:
                print(f"ok:    {path}")
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(content, encoding="utf-8")
            print(f"wrote: {path}")

    if drift:
        print(f"\nadoption summary: {len(additive)} additive, "
              f"{len(rewritten)} rewriting existing lines", file=sys.stderr)
        for path in rewritten:
            print(f"  REVIEW: {path}", file=sys.stderr)
    return drift


if __name__ == "__main__":
    sys.exit(main())
