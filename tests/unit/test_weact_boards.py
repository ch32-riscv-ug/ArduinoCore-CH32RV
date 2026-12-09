"""The WeAct CH32V00x CoreBoards: their PCB's USB and button facts, and the rv003usb bootloaders they burn."""

import hashlib
import pathlib

REPO = pathlib.Path(__file__).resolve().parents[2]
BOARDS = (REPO / "boards.txt").read_text(encoding="utf-8")


def board(prefix):
    return {k[len(prefix) + 1:]: v for k, v in
            (ln.split("=", 1) for ln in BOARDS.splitlines() if ln.startswith(prefix + ".") and "=" in ln)}


def test_boards_upload_through_their_hid_bootloader():
    for prefix, chip, image, address in (
            ("WEACT_V006F8U6", "CH32V006F8U6", "rv003usb/rv003usb-v006-led-pc4-7f78d7b5.bin", "0x1FFF0000"),
            ("WEACT_V003F4U6", "CH32V003F4U6", "rv003usb/rv003usb-v003-7f78d7b5.bin", "0x1FFFF000")):
        b = board(prefix)
        assert b["upload.tool"] == b["upload.tool.ch32rv-bootloader"] == "ch32rv_hid", prefix
        # The exact part when ch32rv knows it, else the family (generate.py's ch32rv_chip).
        assert b["menu.part.ANY.build.ch32rv_chip"] == chip, prefix
        assert b["bootloader.file"] == image and b["bootloader.address"] == address, prefix
        assert "start-mode=boot" in b["bootloader.prepare"], prefix
        assert (REPO / "bootloaders" / image).exists()
    # V006: PD7 is the KEY the bootloader reads, so the reset pin is off and its menu gone.
    assert "reset-pin=off" in board("WEACT_V006F8U6")["bootloader.prepare"]
    assert not any(k.startswith("menu.resetpin") for k in board("WEACT_V006F8U6"))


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
