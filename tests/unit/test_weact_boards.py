"""The WeAct CH32V00x CoreBoards: their PCB's USB and button facts, and the rv003usb bootloaders for them."""

import hashlib
import pathlib

REPO = pathlib.Path(__file__).resolve().parents[2]
BOARDS = (REPO / "boards.txt").read_text(encoding="utf-8")


def board(prefix):
    return {k[len(prefix) + 1:]: v for k, v in
            (ln.split("=", 1) for ln in BOARDS.splitlines() if ln.startswith(prefix + ".") and "=" in ln)}


def test_boards_upload_through_their_hid_bootloader():
    for prefix, chip in (("WEACT_V006F8U6", "CH32V006F8U6"), ("WEACT_V003F4U6", "CH32V003F4U6")):
        b = board(prefix)
        # No upload override: the port picks the tool, as on the generic board.
        assert b["upload.protocol"] == "ch32rv" and not any(k.startswith("upload.tool") for k in b), prefix
        # The exact part when ch32rv knows it, else the family (generate.py's ch32rv_chip).
        assert b["menu.part.ANY.build.ch32rv_chip"] == chip, prefix


def test_product_boards_keep_every_menu_of_their_series_and_burn_no_bootloader():
    """A product board is its series' generic board with its own names, part and upload route: no menu taken away
    (a probe's upload uses Erase / Unprotect, KEY or RESET may be a reset pin or a GPIO, PA1 / PA2 may carry a clock),
    and no Tools > Burn Bootloader (the board's Bootloader example puts the bootloader in, through a probe the first
    time)."""
    for prefix, series in (("WEACT_V006F8U6", "CH32V006"), ("WEACT_V003F4U6", "CH32V003"),
                           ("UIAPDUINO_V003_V14", "CH32V003")):
        menus = lambda b: {k.split(".")[1] for k in b if k.startswith("menu.")}
        assert menus(board(prefix)) == menus(board(series)), prefix
        assert not any(k.startswith("bootloader.") for k in board(prefix)), prefix
    assert "bootloader.pattern" not in (REPO / "platform.txt").read_text(encoding="utf-8")


def test_variant_pins_follow_the_schematic():
    for variant in ("WeAct_CH32V006F8U6_CoreBoard", "WeAct_CH32V003F4U6_CoreBoard"):
        pins = (REPO / "variants" / variant / "pins_arduino.h").read_text(encoding="utf-8")
        for line in ("#define LED_BUILTIN PC4", "#define PIN_USB_DP  PD3", "#define PIN_USB_DM  PD4",
                     "#define PIN_USB_DPU PD5", "#define PIN_BUTTON  PD7"):
            assert line in pins, (variant, line)


def test_rv003usb_images_fit_and_are_the_ones_built():
    for name, size, md5 in (("rv003usb-v003-7f78d7b5.bin", 1920, "51880c68303404761377c8df4e86e561"),
                            ("rv003usb-v006-7f78d7b5.bin", 3328, "7723ac57bb331c92619a5bb1e1318031"),
                            ("rv003usb-v006-led-pc4-7f78d7b5.bin", 3328, "19c1d0fd00e4c125c2dced47d0e7c214")):
        image = (REPO / "bootloaders/rv003usb" / name).read_bytes()
        assert len(image) == size, name    # the BOOT area: V003 1920 B, V00x 3328 B
        assert hashlib.md5(image).hexdigest() == md5, name
