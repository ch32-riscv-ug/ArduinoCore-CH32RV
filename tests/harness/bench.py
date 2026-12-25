"""The case names run_hardware.py knows. A target is named by its address alone (harness/place.py); the bench file
(tests/fixtures/bench.*.toml, CH32_TEST_CONFIG) is gone."""

CASES = {"runtime", "uart", "uart-dma", "uart-sync", "software-serial", "pioc", "gpio", "hid", "softusb", "softusb-upload", "softusb-hid", "softusb-mouse", "softusb-gamepad", "softusb-consumer", "softusb-system", "softusb-custom", "power", "usb", "usb-classes", "usb-media", "usb-ss-iso", "usb-upload",
         "eth", "eth-libs", "eth-http", "eth-update", "eth-update-loader", "eth-ota", "eth-ota-loader", "logic", "logicout", "pd", "synckit",
         "flash", "preferences", "wire", "softwire", "softspi", "spi", "sd", "periph", "signals", "system",
         "console-dmdata", "console-sdi", "analog", "selfcheck", "selfbus", "selfsys", "selfapi",
         "selfexti", "memory",
         "usb-peer", "usb-peer-classes", "usb-peer-media", "usb-peer-net", "usb-peer-fs", "usb-peer-firmware", "usb-peer-firmware-loader",
         "usb-peer-host", "usb-peer-host-classes", "usb-peer-host-input",
         "usb-peer-host-storage", "usb-peer-host-fs", "usb-peer-host-power", "usb-peer-host-net", "usb-peer-host-media", "usb-peer-input",
         "usb-peer-power"}
# Cases with a USB peer on the DUT's own USB port, an ESP32-S3 or an RP2040 (tests/peer/usb).
PEER_CASES = {"usb-peer", "usb-peer-classes", "usb-peer-media", "usb-peer-net", "usb-peer-fs", "usb-peer-firmware", "usb-peer-firmware-loader",
              "usb-peer-host", "usb-peer-host-classes", "usb-peer-host-input", "usb-peer-host-storage",
              "usb-peer-host-fs", "usb-peer-host-power", "usb-peer-host-net", "usb-peer-host-media",
              "usb-peer-input", "usb-peer-power"}
