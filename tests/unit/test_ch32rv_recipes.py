"""The command lines platform.txt hands to ch32rv, pinned word for word.

They are the contract with the bundled uploader (ch32rv's docs/cli.ja.md and its own
cli/tests/arduino_recipe.rs, which runs these arguments without a device): a flag
renamed or dropped on either side breaks every upload silently, and no build test
runs an upload. Change a line here and in platform.txt together, deliberately.

Also pinned: no menu entry passes `--chip auto` - that detects whatever is attached
and writes to it; a series ch32rv has no name for passes its series name, which
ch32rv refuses with target-not-in-db (exit 20) before opening the probe.
"""
import pathlib
import re

REPO = pathlib.Path(__file__).resolve().parents[2]


RECIPES = {
    'tools.ch32rv.upload.pattern':
        '"{path}/{cmd}" flash "{build.path}/{build.project_name}.elf" --format elf --chip {build.ch32rv_chip} --reset run --confirm-run --non-interactive --progress none {upload.verbose} {upload.erase_args} {upload.unprotect_args} --probe "{upload.port.address}"',
    'tools.ch32rv.program.pattern':
        '"{path}/{cmd}" flash "{build.path}/{build.project_name}.elf" --format elf --chip {build.ch32rv_chip} --reset run --confirm-run --non-interactive --progress none {program.verbose} {upload.erase_args} {upload.unprotect_args} {upload.probe_args}',
    'tools.ch32rv_isp.upload.pattern':
        '"{path}/{cmd}" --non-interactive --progress none isp flash "{build.path}/{build.project_name}.elf" --chip {build.ch32rv_chip} --entry auto {upload.erase_args} {upload.unprotect_args} --device "{upload.port.address}" {upload.verbose}',
    'tools.ch32rv_dfu.upload.pattern':
        '"{path}/{cmd}" --non-interactive --progress none boot dfu flash "{build.path}/{build.project_name}.elf" --format elf --chip {build.ch32rv_chip} {upload.erase_args} {upload.unprotect_args} --device "{upload.port.address}" {upload.verbose}',
    'tools.ch32rv_ota.upload.pattern':
        '"{path}/{cmd}" --non-interactive --progress none ota flash "{build.path}/{build.project_name}.elf" --format elf --chip {build.ch32rv_chip} "--password={upload.field.password}" {upload.erase_args} {upload.unprotect_args} --device "{upload.port.address}" {upload.verbose}',
    'upload.tool.ch32rv-ota':
        'ch32rv_ota',
    'tools.ch32rv_hid.upload.pattern':
        '"{path}/{cmd}" --non-interactive --progress none boot hid flash "{build.path}/{build.project_name}.elf" {upload.erase_args} {upload.unprotect_args} --device "{upload.port.address}" {upload.verbose}',
    'tools.ch32rv_iap.upload.pattern':
        '"{path}/{cmd}" --non-interactive --progress none boot iap flash "{build.path}/{build.project_name}.elf" {upload.erase_args} {upload.unprotect_args} --device "{upload.port.address}" {upload.verbose}',
    'upload.erase_args':
        '',
    'upload.unprotect_args':
        '',
    'pluggable_discovery.ch32rv.pattern':
        '"{runtime.tools.ch32rv.path}/ch32rv" arduino discovery',
    'pluggable_monitor.pattern.serial':
        '"{runtime.tools.ch32rv.path}/ch32rv" arduino monitor --protocol serial',
    'pluggable_monitor.pattern.wchlink':
        '"{runtime.tools.ch32rv.path}/ch32rv" arduino monitor --protocol wchlink',
    'pluggable_monitor.pattern.oep':
        '"{runtime.tools.ch32rv.path}/ch32rv" arduino monitor --protocol oep',
    'pluggable_monitor.pattern.ch32rv-bootloader':
        '"{runtime.tools.ch32rv.path}/ch32rv" arduino monitor --protocol ch32rv-bootloader',
    'pluggable_monitor.pattern.ch32rv-ota':
        '"{runtime.tools.ch32rv.path}/ch32rv" arduino monitor --protocol ch32rv-ota',
    'pluggable_monitor.pattern.ch32rv-iap':
        '"{runtime.tools.ch32rv.path}/ch32rv" arduino monitor --protocol ch32rv-iap',
    # The sizes the IDE prints: the linker's, read from the ELF (upload.maximum_size cannot follow the menus).
    'recipe.advanced_size.pattern':
        '"{runtime.tools.ch32rv.path}/ch32rv" arduino size "{build.path}/{build.project_name}.elf"',
    # The always-listed port that waits for BOOT: ch32rv's ISP command, which waits for the HID bootloader
    # instead for a chip without USB (V00x, M007).
    'upload.tool.ch32rv-bootloader':
        'ch32rv_isp',
}


def platform_keys() -> dict:
    out = {}
    for line in (REPO / "platform.txt").read_text(encoding="utf-8").splitlines():
        key, sep, value = line.partition("=")
        if sep and not line.startswith("#"):
            out[key] = value
    return out


def test_the_ch32rv_command_lines_are_the_pinned_ones():
    have = platform_keys()
    for key, want in RECIPES.items():
        assert have.get(key) == want, f"{key} changed:\n  platform.txt: {have.get(key)}\n  pinned:       {want}"


def test_every_upload_route_is_given_the_erase_and_unprotect_choice():
    """A route that cannot do it refuses (ch32rv, exit 24); one that is not told would ignore the menu."""
    uploads = {k: v for k, v in platform_keys().items() if re.fullmatch(r"tools\.\w+\.(upload|program)\.pattern", k)}
    assert len(uploads) >= 7
    for key, line in uploads.items():
        assert "{upload.erase_args} {upload.unprotect_args}" in line, key


def test_no_menu_entry_flashes_with_chip_auto():
    boards = (REPO / "boards.txt").read_text(encoding="utf-8")
    auto = [line for line in boards.splitlines() if re.match(r"^[^#]*\.build\.ch32rv_chip=auto$", line)]
    assert not auto, f"{len(auto)} entries flash with --chip auto, e.g. {auto[:3]}"


def test_every_flashable_board_offers_keep_store_first_and_all_flash():
    """Erase All Flash Before Sketch Upload: Disabled first, passing nothing (ch32rv keeps CH32RV_FLASH_STORE's tail
    by default), then Enabled. The product boards that upload through a HID bootloader have it too: it works through a
    probe (Upload Using Programmer), and the HID bootloader, which cannot erase the chip, refuses it (exit 24)."""
    entries = {}
    values = {}
    for line in (REPO / "boards.txt").read_text(encoding="utf-8").splitlines():
        m = re.fullmatch(r"(\w+)\.menu\.erase\.(\w+)=(.*)", line)
        if m:
            entries.setdefault(m.group(1), []).append(m.group(2))
        m = re.fullmatch(r"(\w+)\.menu\.erase\.(\w+)\.upload\.erase_args=(.*)", line)
        if m:
            values[(m.group(1), m.group(2))] = m.group(3)
    assert entries and {"UIAPDUINO_V003_V14", "WEACT_V003F4U6", "WEACT_V006F8U6"} <= set(entries)
    for board, keys in entries.items():
        assert keys == ["none", "all"], board
        assert values[(board, "none")] == "" and values[(board, "all")] == "--erase chip", board


def test_every_board_with_the_erase_menu_offers_refusal_first_and_unprotect():
    """Remove Read Protection Before Sketch Upload: Disabled first, passing nothing (ch32rv stops before writing a
    read-protected chip, exit 21), then Enabled passing --unprotect (ch32rv 0.38.0: protection off, all of code flash
    erased). On the same boards as the erase menu."""
    entries = {}
    values = {}
    erase = set()
    for line in (REPO / "boards.txt").read_text(encoding="utf-8").splitlines():
        m = re.fullmatch(r"(\w+)\.menu\.unprotect\.(\w+)=(.*)", line)
        if m:
            entries.setdefault(m.group(1), []).append(m.group(2))
        m = re.fullmatch(r"(\w+)\.menu\.unprotect\.(\w+)\.upload\.unprotect_args=(.*)", line)
        if m:
            values[(m.group(1), m.group(2))] = m.group(3)
        m = re.fullmatch(r"(\w+)\.menu\.erase\.none=.*", line)
        if m:
            erase.add(m.group(1))
    assert entries and set(entries) == erase
    for board, keys in entries.items():
        assert keys == ["none", "remove"], board
        assert values[(board, "none")] == "" and values[(board, "remove")] == "--unprotect", board


def test_the_debugger_is_told_the_part_the_probe_and_the_core():
    """platform.txt's debug server entries: ch32rv reads its settings from them (ch32rv:chip, :probe, :core). The core is 0
    except where the CPU Core menu puts the sketch on the V5F."""
    platform = (REPO / "platform.txt").read_text(encoding="utf-8").splitlines()
    scripts = {line.split("=", 1)[0].rsplit(".", 1)[1]: line.split("=", 1)[1]
               for line in platform if line.startswith("debug.server.openocd.scripts.")}
    assert scripts == {"0": "{runtime.platform.path}/debug/ch32rv.cfg", "1": "ch32rv:chip={build.ch32rv_chip}",
                       "2": "ch32rv:probe={debug.port}", "3": "ch32rv:core={build.debug_core}"}
    assert "build.debug_core=0" in platform
    boards = (REPO / "boards.txt").read_text(encoding="utf-8").splitlines()
    v5f = {line.split(".", 1)[0] for line in boards if ".menu.core.v5f.build.core_run_defines=" in line}
    told = {line.split(".menu.", 1)[0] for line in boards if line.endswith(".menu.core.v5f.build.debug_core=1")}
    assert v5f and told == v5f
    assert sum(".build.debug_core=" in line for line in boards) == len(v5f)
