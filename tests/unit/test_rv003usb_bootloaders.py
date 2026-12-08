"""bootloaders/rv003usb: the images as they were built, each the size of its chip's BOOT area."""

import hashlib
import pathlib

REPO = pathlib.Path(__file__).resolve().parents[2]


def test_rv003usb_images_fit_and_are_the_ones_built():
    for name, size, md5 in (("rv003usb-v003-7f78d7b5.bin", 1920, "51880c68303404761377c8df4e86e561"),
                            ("rv003usb-v006-7f78d7b5.bin", 3328, "7723ac57bb331c92619a5bb1e1318031"),
                            ("rv003usb-v006-led-pc4-7f78d7b5.bin", 3328, "19c1d0fd00e4c125c2dced47d0e7c214")):
        image = (REPO / "bootloaders/rv003usb" / name).read_bytes()
        assert len(image) == size, name    # the BOOT area: V003 1920 B, V00x 3328 B
        assert hashlib.md5(image).hexdigest() == md5, name
