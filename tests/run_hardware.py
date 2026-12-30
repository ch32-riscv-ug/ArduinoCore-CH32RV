#!/usr/bin/env python3
"""Run the hardware cases on bench targets named by their addresses alone.

  uv run --project tests --locked --extra hardware --env-file tests/.env python tests/run_hardware.py [--execute]
  ... python tests/run_hardware.py --probe oep://80f1b2d835d6/x035c8t6-pico --probe wchlink://A94B8F062EE9 --case gpio

A target is its address (CH32RV_PROBE in tests/.env, or --probe; oep://<unit>/<port>[/<target>] or
wchlink://<serial>): the probe, the chip and the probe's memo records say the rest (harness/place.py), and the cases
that can run there are chosen from those (each skipped one with its reason). Builds only, unless --execute."""
import argparse
import hashlib
import importlib.metadata
import json
import re
import os
import pathlib
import shutil
import signal
import subprocess
import sys
import time
import uuid

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools/index"))
from arduino_cli_hang import only_own_deadlock                # noqa: E402
from harness.bench import CASES, PEER_CASES
from harness import hostload
from harness import place as places
from harness.workspace import isolated_environment, tool_paths

REPO = pathlib.Path(__file__).resolve().parents[1]
TESTS = REPO / "tests"
MODULES = {
    "runtime": TESTS / "single/runtime/test_runtime_contract.py",
    "uart": TESTS / "instrumented/uart/test_uart_contract.py",
    "uart-dma": TESTS / "instrumented/uart/test_uart_dma.py",
    "software-serial": TESTS / "instrumented/software_serial/test_software_serial.py",
    "uart-sync": TESTS / "instrumented/uart/test_uart_sync.py",
    "pioc": TESTS / "instrumented/pioc/test_pioc.py",
    "gpio": TESTS / "instrumented/gpio/test_gpio_contract.py",
    "hid": TESTS / "single/runtime/test_runtime_contract.py",
    "softusb": TESTS / "instrumented/softusb/test_softusb.py",
    "softusb-upload": TESTS / "instrumented/softusb/test_softusb_upload.py",
    "softusb-hid": TESTS / "instrumented/softusb_hid/test_softusb_hid.py",
    "softusb-mouse": TESTS / "instrumented/softusb_hid/test_softusb_hid.py",
    "softusb-gamepad": TESTS / "instrumented/softusb_hid/test_softusb_hid.py",
    "softusb-custom": TESTS / "instrumented/softusb_hid/test_softusb_hid.py",
    "softusb-system": TESTS / "instrumented/softusb_hid/test_softusb_hid.py",
    "softusb-consumer": TESTS / "instrumented/softusb_hid/test_softusb_hid.py",
    "power": TESTS / "instrumented/power/test_power_contract.py",
    "usb": TESTS / "instrumented/usb/test_usb_contract.py",
    "usb-classes": TESTS / "instrumented/usb/test_usb_classes_contract.py",
    "usb-media": TESTS / "instrumented/usb/test_usb_media_contract.py",
    "usb-ss-iso": TESTS / "instrumented/usb/test_usb_ss_iso.py",
    "usb-upload": TESTS / "instrumented/usb/test_usb_upload.py",
    "eth": TESTS / "instrumented/eth/test_eth_contract.py",
    "eth-libs": TESTS / "instrumented/eth/test_eth_libs.py",
    "eth-http": TESTS / "instrumented/eth/test_eth_http.py",
    "eth-update": TESTS / "instrumented/eth/test_eth_update.py",
    "eth-update-loader": TESTS / "instrumented/eth/test_eth_update.py",
    "eth-ota": TESTS / "instrumented/eth/test_eth_ota.py",
    "eth-ota-loader": TESTS / "instrumented/eth/test_eth_ota.py",
    "logic": TESTS / "instrumented/logic/test_logic_contract.py",
    "logicout": TESTS / "instrumented/logicout/test_logic_output.py",
    "pd": TESTS / "instrumented/pd/test_pd_contract.py",
    "synckit": TESTS / "instrumented/synckit/test_synckit_contract.py",
    "flash": TESTS / "instrumented/flash/test_flash_contract.py",
    "preferences": TESTS / "instrumented/preferences/test_preferences_contract.py",
    "wire": TESTS / "instrumented/wire/test_wire_contract.py",
    "softwire": TESTS / "instrumented/wire/test_wire_contract.py",
    "softspi": TESTS / "instrumented/spi/test_spi_contract.py",
    "spi": TESTS / "instrumented/spi/test_spi_contract.py",
    "sd": TESTS / "instrumented/sd/test_sd_contract.py",
    "periph": TESTS / "instrumented/periph/test_periph_contract.py",
    "signals": TESTS / "instrumented/signals/test_signals_contract.py",
    "system": TESTS / "instrumented/system/test_system_contract.py",
    "analog": TESTS / "instrumented/analog/test_analog_contract.py",
    "selfcheck": TESTS / "instrumented/selfcheck/test_selfcheck_contract.py",
    "selfbus": TESTS / "instrumented/selfbus/test_selfbus_contract.py",
    "selfsys": TESTS / "instrumented/selfsys/test_selfsys_contract.py",
    "selfapi": TESTS / "instrumented/selfapi/test_selfapi_contract.py",
    "selfexti": TESTS / "instrumented/selfexti/test_selfexti_contract.py",
    "memory": TESTS / "instrumented/memory/test_memory_contract.py",
    "console-dmdata": TESTS / "instrumented/console/test_console_contract.py",
    "console-sdi": TESTS / "instrumented/console/test_console_contract.py",
    "usb-peer": TESTS / "peer/usb/device/test_usb_peer_device.py",
    "usb-peer-classes": TESTS / "peer/usb/device/test_usb_peer_classes.py",
    "usb-peer-media": TESTS / "peer/usb/device/test_usb_peer_media.py",
    "usb-peer-net": TESTS / "peer/usb/device/test_usb_peer_net.py",
    "usb-peer-fs": TESTS / "peer/usb/device/test_usb_peer_fs.py",
    "usb-peer-firmware": TESTS / "peer/usb/device/test_usb_peer_firmware.py",
    "usb-peer-firmware-loader": TESTS / "peer/usb/device/test_usb_peer_firmware.py",
    "usb-peer-input": TESTS / "peer/usb/device/test_usb_peer_input.py",
    "usb-peer-power": TESTS / "peer/usb/device/test_usb_peer_power.py",
    "usb-peer-host": TESTS / "peer/usb/host/hid/test_usb_peer_host.py",
    "usb-peer-host-classes": TESTS / "peer/usb/host/classes/test_usb_peer_host_classes.py",
    "usb-peer-host-input": TESTS / "peer/usb/host/input/test_usb_peer_host_input.py",
    "usb-peer-host-storage": TESTS / "peer/usb/host/storage/test_usb_peer_host_storage.py",
    "usb-peer-host-fs": TESTS / "peer/usb/host/storage/test_usb_peer_host_fs.py",
    "usb-peer-host-power": TESTS / "peer/usb/host/power/test_usb_peer_host_power.py",
    "usb-peer-host-net": TESTS / "peer/usb/host/net/test_usb_peer_host_net.py",
    "usb-peer-host-media": TESTS / "peer/usb/host/media/test_usb_peer_host_media.py",
}
# Sketches other than core_contracts, and helper modules staged beside a case's test.
# The console cases: the monitor's source (port_config), and the flag that makes the sketch use that console.
CONSOLE_SOURCES = {"console-dmdata": "dmdata", "console-sdi": "sdi"}
# The console of every case goes to the probe's UART lines (<port>.tx / .rx, the fixture UART) where the target has
# them: Serial on those pins (bench_console.h, CONSOLE_UART_RX / _TX) and the monitor on fixture-uart. The DMSeq monitor
# polls the debug wire all the time, and on V407 that put +-80 counts on the DAC's PA4 line beside it (+-4 with the
# console on the UART, the monitor open; 2026-11-21). These stay on DMSeq: the cases that test the USARTs or the probe's
# UARTs (uart*, periph, the self* sketches that run every HardwareSerial, software-serial and pioc against the fixture
# UART), selfsys (it drives every pad, the console's too, and sleeps) and the console cases (the console is what they
# test).
DMSEQ_CONSOLE_CASES = ("uart", "uart-dma", "uart-sync", "periph", "selfcheck", "selfbus", "selfapi", "selfsys",
                       "software-serial", "pioc", *CONSOLE_SOURCES)
# Parts this small keep DMSeq too: Serial's code and buffers did not fit V003F4P6's 16 KB / 2 KB beside logic's and
# wire's sketches (2026-11-21).
UART_CONSOLE_MIN_RAM = 4096
# The buses a case's sketch starts on their default pads: where one of those is the console's (X315's only I2C route
# is PD4 / PD5, USART1's default; 2026-11-21 Wire.begin() took the console's pads and no reply came), the case keeps
# DMSeq.
CASE_BUS_MACROS = {"wire": ("I2C1_SCL", "I2C1_SDA"), "softwire": ("I2C1_SCL", "I2C1_SDA"),
                   "spi": ("SPI1_SCK", "SPI1_MISO", "SPI1_MOSI"), "sd": ("SPI1_SCK", "SPI1_MISO", "SPI1_MOSI")}
# The test sketches' console header, staged beside each one.
BENCH_CONSOLE = TESTS / "sketch_support/common/bench_console.h"


def uart_console(case, target):
    """(DUT RX pad, DUT TX pad) for a case whose console goes to the probe's UART lines, else None."""
    lines, pads = target.get("lines") or {}, target.get("pads") or {}
    if case in DMSEQ_CONSOLE_CASES or "tx" not in lines or "rx" not in lines:
        return None
    ram = places.part_ram(target.get("chip", ""))      # None: a RAM split menu sets it (V30x / V407 / V317: large)
    if ram is not None and ram < UART_CONSOLE_MIN_RAM:
        return None
    pad_of = {v: k for k, v in pads.items()}
    rx, tx = pad_of.get(lines["tx"]), pad_of.get(lines["rx"])     # the probe's tx reaches the DUT's RX
    if not (rx and tx):
        return None
    from harness.series import bus_pads
    series = places.series_of(target.get("chip", ""), places.series_needs()[1]) or ""
    if {rx.upper(), tx.upper()} & bus_pads(series, CASE_BUS_MACROS.get(case, ()), target.get("chip")):
        return None
    return rx.upper(), tx.upper()

# Libraries from the Arduino library index a case's DUT sketch uses, pinned (its sketch.yaml's profile installs
# them into the bench's Arduino cache): eth-libs runs widely used network libraries unchanged on this core.
CASE_LIBRARIES = {"eth-libs": ("PubSubClient (2.8)", "ArduinoMqttClient (0.1.8)", "ArduinoHttpClient (0.6.2)",
                               "aWOT (3.5.0)")}
# A case's own build flag (build_config.toml [flags]: a #define): the console it runs on, or the part of a shared
# sketch only that case builds (usb-peer-host-fs: the FS library, 15-33 KB, which the 64 KB parts' other host
# cases cannot carry).
CONSOLE_FLAGS = {"console-dmdata": "CONSOLE_DMDATA", "console-sdi": "CONSOLE_SDI",
                 "usb-peer-host-fs": "USB_HOST_FS", "usb-peer-host-net": "USB_HOST_NET",
                 "usb-peer-host-media": "USB_HOST_AUDIO", "softusb-mouse": "SOFTUSB_MOUSE",
                 "softusb-gamepad": "SOFTUSB_GAMEPAD", "softusb-consumer": "SOFTUSB_CONSUMER",
                 "softusb-system": "SOFTUSB_SYSTEM", "softusb-custom": "SOFTUSB_CUSTOM"}
SKETCHES = {
    "softusb": TESTS / "sketch_support/softusb/softusb.ino",
    "softusb-upload": TESTS / "sketch_support/softusb/softusb.ino",
    "softusb-hid": TESTS / "sketch_support/softusb_hid/softusb_hid.ino",
    "softusb-mouse": TESTS / "sketch_support/softusb_hid/softusb_hid.ino",
    "softusb-gamepad": TESTS / "sketch_support/softusb_hid/softusb_hid.ino",
    "softusb-custom": TESTS / "sketch_support/softusb_hid/softusb_hid.ino",
    "softusb-system": TESTS / "sketch_support/softusb_hid/softusb_hid.ino",
    "softusb-consumer": TESTS / "sketch_support/softusb_hid/softusb_hid.ino",
    "usb": TESTS / "sketch_support/usb_contracts/usb_contracts.ino",
    "usb-upload": TESTS / "sketch_support/usb_contracts/usb_contracts.ino",
    "usb-classes": TESTS / "sketch_support/usb_classes/usb_classes.ino",
    "usb-media": TESTS / "sketch_support/usb_media/usb_media.ino",
    "usb-ss-iso": TESTS / "sketch_support/usb_ss_iso/usb_ss_iso.ino",
    "eth": TESTS / "sketch_support/eth/eth.ino",
    "eth-libs": TESTS / "sketch_support/eth_libs/eth_libs.ino",
    "eth-http": TESTS / "sketch_support/eth_http/eth_http.ino",
    "eth-update": TESTS / "sketch_support/eth_update/eth_update.ino",
    "eth-update-loader": TESTS / "sketch_support/eth_update/eth_update.ino",
    "eth-ota": TESTS / "sketch_support/eth_update/eth_update.ino",
    "eth-ota-loader": TESTS / "sketch_support/eth_update/eth_update.ino",
    "logic": TESTS / "sketch_support/logic/logic.ino",
    "logicout": TESTS / "sketch_support/logicout/logicout.ino",
    "pd": TESTS / "sketch_support/pd/pd.ino",
    "synckit": TESTS / "sketch_support/synckit/synckit.ino",
    "flash": TESTS / "sketch_support/flash/flash.ino",
    "preferences": TESTS / "sketch_support/preferences/preferences.ino",
    "uart": TESTS / "sketch_support/uart/uart.ino",
    "uart-dma": TESTS / "sketch_support/uart_dma/uart_dma.ino",
    "software-serial": TESTS / "sketch_support/software_serial/software_serial.ino",
    "uart-sync": TESTS / "sketch_support/uart_sync/uart_sync.ino",
    "pioc": TESTS / "sketch_support/pioc/pioc.ino",
    "wire": TESTS / "sketch_support/wire/wire.ino",
    "softwire": TESTS / "sketch_support/wire/wire.ino",
    "softspi": TESTS / "sketch_support/spi/spi.ino",
    "spi": TESTS / "sketch_support/spi/spi.ino",
    "sd": TESTS / "sketch_support/sd/sd.ino",
    "periph": TESTS / "sketch_support/periph/periph.ino",
    "signals": TESTS / "sketch_support/signals/signals.ino",
    "system": TESTS / "sketch_support/system/system.ino",
    "analog": TESTS / "sketch_support/analog/analog.ino",
    "selfcheck": TESTS / "sketch_support/selfcheck/selfcheck.ino",
    "selfbus": TESTS / "sketch_support/selfbus/selfbus.ino",
    "selfsys": TESTS / "sketch_support/selfsys/selfsys.ino",
    "selfapi": TESTS / "sketch_support/selfapi/selfapi.ino",
    "selfexti": TESTS / "sketch_support/selfexti/selfexti.ino",
    "memory": TESTS / "sketch_support/memory/memory.ino",
    "console-dmdata": TESTS / "sketch_support/console/console.ino",
    "console-sdi": TESTS / "sketch_support/console/console.ino",
    "usb-peer": TESTS / "sketch_support/usb_contracts/usb_contracts.ino",
    "usb-peer-classes": TESTS / "sketch_support/usb_classes/usb_classes.ino",
    "usb-peer-media": TESTS / "sketch_support/usb_media/usb_media.ino",
    "usb-peer-net": TESTS / "sketch_support/usb_net/usb_net.ino",
    "usb-peer-fs": TESTS / "sketch_support/usb_fs/usb_fs.ino",
    "usb-peer-firmware": TESTS / "sketch_support/usb_firmware/usb_firmware.ino",
    "usb-peer-firmware-loader": TESTS / "sketch_support/usb_firmware/usb_firmware.ino",
    "usb-peer-input": TESTS / "sketch_support/usb_input/usb_input.ino",
    "usb-peer-power": TESTS / "sketch_support/usb_contracts/usb_contracts.ino",
    "usb-peer-host": TESTS / "sketch_support/usb_peer_host/usb_peer_host.ino",
    "usb-peer-host-classes": TESTS / "sketch_support/usb_peer_host/usb_peer_host.ino",
    "usb-peer-host-input": TESTS / "sketch_support/usb_peer_host/usb_peer_host.ino",
    "usb-peer-host-storage": TESTS / "sketch_support/usb_peer_host/usb_peer_host.ino",
    "usb-peer-host-fs": TESTS / "sketch_support/usb_peer_host/usb_peer_host.ino",
    "usb-peer-host-power": TESTS / "sketch_support/usb_peer_host/usb_peer_host.ino",
    "usb-peer-host-net": TESTS / "sketch_support/usb_peer_host/usb_peer_host.ino",
    "usb-peer-host-media": TESTS / "sketch_support/usb_peer_host/usb_peer_host.ino",
}
# The record's usb ports (harness.records.USB_PORTS) as the test sketches' controller (USB_TEST_CONTROLLER) and host port
# (USB_PEER_HOST_PORT).
USB_CONTROLLERS = {"full_speed": "FullSpeed", "high_speed": "HighSpeed", "super_speed": "SuperSpeed", "usbd": "Usbd",
                   "high_speed_2": "HighSpeed2"}
USB_HOST_PORTS = {p: "CH32RV_USB_HOST_PORT_" + p.upper()
                  for p in ("full_speed", "high_speed", "high_speed_2", "super_speed")}
# build_opt.h lines staged beside a case's DUT sketch.
BUILD_OPTS = {
    # EspUsbHost 2.10.0 starts a bulk UVC stream but never reads it.
    "usb-peer-media": "-DUSB_MEDIA_ISOCHRONOUS=1\n",
    # X035 (a small series) has no format() by default; the test formats.
    "usb-peer-fs": "-DFF_USE_MKFS=1\n",
    # Rewrites the whole program flash: a part-written image stays reachable from the probe.
    "usb-peer-firmware": "-DCH32RV_BOOT_HOLD_MS=1000\n",
    "usb-peer-firmware-loader": "-DCH32RV_BOOT_HOLD_MS=1000\n",
    # One spi.ino for both: CH32V003's 16 KB keeps only the case's own slave (the hardware or the soft one).
    "spi": "-DBENCH_CASE_SPI=1\n",
    "softspi": "-DBENCH_CASE_SOFTSPI=1\n",
}
# The peer sketch directory staged beside a case's test (pytest-embedded-arduino-cli's peer_<name>/).
PEERS = {
    "usb-peer": TESTS / "sketch_support/usb_peer/device/peer_s3",
    "usb-peer-classes": TESTS / "sketch_support/usb_peer/device/peer_s3",
    "usb-peer-media": TESTS / "sketch_support/usb_peer/device/peer_s3",
    "usb-peer-net": TESTS / "sketch_support/usb_peer/device/peer_s3",
    "usb-peer-fs": TESTS / "sketch_support/usb_peer/device/peer_s3",
    "usb-peer-firmware": TESTS / "sketch_support/usb_peer/device/peer_s3",
    "usb-peer-firmware-loader": TESTS / "sketch_support/usb_peer/device/peer_s3",
    "usb-peer-input": TESTS / "sketch_support/usb_peer/device/peer_s3",
    "usb-peer-host": TESTS / "sketch_support/usb_peer/host_hid/peer_s3",
    "usb-peer-host-classes": TESTS / "sketch_support/usb_peer/host_classes/peer_s3",
    "usb-peer-host-input": TESTS / "sketch_support/usb_peer/host_input/peer_s3",
    "usb-peer-host-power": TESTS / "sketch_support/usb_peer/host_hid/peer_s3",
    "usb-peer-host-net": TESTS / "sketch_support/usb_peer/host_net/peer_s3",
    "usb-peer-host-media": TESTS / "sketch_support/usb_peer/host_media/peer_s3",
}
# The same cases with an RP2040 (Raspberry Pi Pico) as the peer: on the DUT's own OEP probe, written over SWD and
# talked to over SEGGER RTT (oep-client's pytest plugin writes it through the upload hook), staged as peer_pico/.
PICO_PEERS = {
    "usb-peer": TESTS / "sketch_support/usb_peer/device/peer_pico",
    "usb-peer-classes": TESTS / "sketch_support/usb_peer/device/peer_pico",
    "usb-peer-net": TESTS / "sketch_support/usb_peer/device/peer_pico",
    "usb-peer-fs": TESTS / "sketch_support/usb_peer/device/peer_pico",
    "usb-peer-firmware": TESTS / "sketch_support/usb_peer/device/peer_pico",
    "usb-peer-firmware-loader": TESTS / "sketch_support/usb_peer/device/peer_pico",
    "usb-peer-input": TESTS / "sketch_support/usb_peer/device/peer_pico",
    "usb-peer-host": TESTS / "sketch_support/usb_peer/host_hid/peer_pico",
    "usb-peer-host-classes": TESTS / "sketch_support/usb_peer/host_classes/peer_pico",
    "usb-peer-host-input": TESTS / "sketch_support/usb_peer/host_input/peer_pico",
    "usb-peer-host-storage": TESTS / "sketch_support/usb_peer/host_storage/peer_pico",
    "usb-peer-host-fs": TESTS / "sketch_support/usb_peer/host_storage/peer_pico",
    "usb-peer-host-power": TESTS / "sketch_support/usb_peer/host_hid/peer_pico",
}
# The same cases with another CH32RV board as the peer (the record's usb {to: ch32rv, port, controller}): written and
# talked to through its own address like a DUT (arduino-cli upload, the platform's monitor over SerialDMSeq), staged
# as peer_ch32rv/ with a sketch.yaml for its board. The device cases need it as the host (CH32RVUsbHost), the host
# cases as the device (CH32RVUsbDevice); place.CH32RV_PEER_LACKS says which cases its libraries cannot serve yet.
CH32RV_PEERS = {
    "usb-peer": TESTS / "sketch_support/usb_peer/device/peer_ch32rv",
    "usb-peer-classes": TESTS / "sketch_support/usb_peer/device/peer_ch32rv",
    "usb-peer-fs": TESTS / "sketch_support/usb_peer/device/peer_ch32rv",
    "usb-peer-input": TESTS / "sketch_support/usb_peer/device/peer_ch32rv",
    "usb-peer-power": TESTS / "sketch_support/usb_peer/device/peer_ch32rv",
    "usb-peer-firmware": TESTS / "sketch_support/usb_peer/device/peer_ch32rv",
    "usb-peer-firmware-loader": TESTS / "sketch_support/usb_peer/device/peer_ch32rv",
    "usb-peer-net": TESTS / "sketch_support/usb_peer/device/peer_ch32rv",
    "usb-peer-media": TESTS / "sketch_support/usb_peer/device/peer_ch32rv",
    "usb-peer-host": TESTS / "sketch_support/usb_peer/host_hid/peer_ch32rv",
    "usb-peer-host-classes": TESTS / "sketch_support/usb_peer/host_classes/peer_ch32rv",
    "usb-peer-host-input": TESTS / "sketch_support/usb_peer/host_input/peer_ch32rv",
    "usb-peer-host-storage": TESTS / "sketch_support/usb_peer/host_storage/peer_ch32rv",
    "usb-peer-host-fs": TESTS / "sketch_support/usb_peer/host_storage/peer_ch32rv",
    "usb-peer-host-power": TESTS / "sketch_support/usb_peer/host_hid/peer_ch32rv",
    "usb-peer-host-net": TESTS / "sketch_support/usb_peer/host_net/peer_ch32rv",
    "usb-peer-host-media": TESTS / "sketch_support/usb_peer/host_media/peer_ch32rv",
}
# The host peer's FAT (its own, apart from the DUT's FatFS) is the Pico's: staged beside the CH32RV peer's sketch.
PEER_FAT = TESTS / "sketch_support/usb_peer/device/peer_pico/peer_fat.h"
# The Pico peers' TinyUSB: Adafruit TinyUSB Library 3.8.0 (arduino-pico 6.5.0's; it must be the bundled one) with
# sketch_support/usb_peer/pico/adafruit-tinyusb-3.8.0.patch (the host's configuration, its MSC driver's failed
# stages, and the clearing of an endpoint halt).
PICO_TINYUSB = dict(version="3.8.0",
                    url="https://github.com/adafruit/Adafruit_TinyUSB_Arduino/archive/refs/tags/3.8.0.tar.gz",
                    sha256="d52b86fb494be87e6eb0aa25919c45a39ecbf37a6ca226be47f711cfb25ae2a4",
                    patch=TESTS / "sketch_support/usb_peer/pico/adafruit-tinyusb-3.8.0.patch")
HELPERS = {
    "eth-ota": [TESTS / "instrumented/eth/test_eth_update.py"],
    "eth-ota-loader": [TESTS / "instrumented/eth/test_eth_update.py"],
    "softusb": [TESTS / "instrumented/softusb/softusb_link.py"],
    "softusb-upload": [TESTS / "instrumented/softusb/softusb_link.py"],
    "usb": [TESTS / "instrumented/usb/usb_host.py"],
    "usb-upload": [TESTS / "instrumented/usb/usb_host.py"],
    "usb-classes": [TESTS / "instrumented/usb/usb_host.py"],
    "usb-media": [TESTS / "instrumented/usb/usb_host.py", TESTS / "instrumented/usb/usb_iso.py"],
    "usb-ss-iso": [TESTS / "instrumented/usb/usb_host.py", TESTS / "instrumented/usb/usb_iso.py"],
    "gpio": [TESTS / "instrumented/bench_lines.py"],
    "uart": [TESTS / "instrumented/bench_lines.py", TESTS / "instrumented/ws_capture.py"],
    "uart-dma": [TESTS / "instrumented/bench_lines.py", TESTS / "instrumented/ws_capture.py"],
    "software-serial": [TESTS / "instrumented/bench_lines.py", TESTS / "instrumented/ws_capture.py"],
    "uart-sync": [TESTS / "instrumented/bench_lines.py", TESTS / "instrumented/ws_capture.py"],
    "pioc": [TESTS / "instrumented/bench_lines.py", TESTS / "instrumented/ws_capture.py"],
    "sd": [TESTS / "instrumented/bench_lines.py"],
    "periph": [TESTS / "instrumented/bench_lines.py", TESTS / "instrumented/ws_capture.py"],
    "signals": [TESTS / "instrumented/bench_lines.py", TESTS / "instrumented/ws_capture.py"],
    "logicout": [TESTS / "instrumented/bench_lines.py", TESTS / "instrumented/ws_capture.py"],
    "system": [TESTS / "instrumented/bench_lines.py", TESTS / "instrumented/ws_capture.py"],
    "spi": [TESTS / "instrumented/bench_lines.py", TESTS / "instrumented/ws_capture.py"],
    "softspi": [TESTS / "instrumented/bench_lines.py", TESTS / "instrumented/ws_capture.py"],
    "wire": [TESTS / "instrumented/bench_lines.py", TESTS / "instrumented/ws_capture.py"],
    "softwire": [TESTS / "instrumented/bench_lines.py", TESTS / "instrumented/ws_capture.py"],
    "usb-peer": [TESTS / "peer/usb/device/device_peer.py"],
    "usb-peer-classes": [TESTS / "peer/usb/device/device_peer.py"],
    "usb-peer-media": [TESTS / "peer/usb/device/device_peer.py"],
    "usb-peer-net": [TESTS / "peer/usb/device/device_peer.py"],
    "usb-peer-fs": [TESTS / "peer/usb/device/device_peer.py"],
    "usb-peer-firmware": [TESTS / "peer/usb/device/device_peer.py"],
    "usb-peer-firmware-loader": [TESTS / "peer/usb/device/device_peer.py"],
    "usb-peer-input": [TESTS / "peer/usb/device/device_peer.py"],
    "usb-peer-power": [TESTS / "peer/usb/device/device_peer.py"],
    "usb-peer-host": [TESTS / "peer/usb/host/host_peer.py"],
    "usb-peer-host-classes": [TESTS / "peer/usb/host/host_peer.py"],
    "usb-peer-host-input": [TESTS / "peer/usb/host/host_peer.py"],
    "usb-peer-host-storage": [TESTS / "peer/usb/host/host_peer.py"],
    "usb-peer-host-fs": [TESTS / "peer/usb/host/host_peer.py"],
    "usb-peer-host-power": [TESTS / "peer/usb/host/host_peer.py"],
    "usb-peer-host-net": [TESTS / "peer/usb/host/host_peer.py"],
    "usb-peer-host-media": [TESTS / "peer/usb/host/host_peer.py"],
}
# Beside every case's test: the first exchange with the sketch, `ready` asked until it answers.
COMMON_HELPERS = [TESTS / "instrumented/bench_ready.py"]
PLUGINS = ["pytest_embedded.plugin",
           "pytest_embedded_arduino_cli.plugin", "pytest_embedded_arduino_cli_ch32rv.plugin",
           "pytest_embedded_wireskein.plugin", "oep_client.pytest_plugin",
           "harness.uiapduino_upload"]   # ahead of arduino-cli upload for a UIAPduino on an OEP probe


def invoke(command, log, *, env=None, timeout=180):
    """Run `command` in a process group of its own and take the whole group down when it times out or this runner
    stops (an exception, or SIGTERM / SIGHUP made one by main()): a pytest left behind holds its probe and kept
    running for hours after an outer `timeout` ended the runner (2026-11-18)."""
    log.parent.mkdir(parents=True, exist_ok=True)
    log.with_suffix(".command.json").write_text(json.dumps(command, indent=2))
    with log.open("w") as stream:
        process = subprocess.Popen(command, env=env, stdout=stream, stderr=subprocess.STDOUT, start_new_session=True)
        try:
            returncode = process.wait(timeout=timeout)
        except BaseException:
            try:
                os.killpg(process.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            process.wait()
            raise
    if returncode:
        raise RuntimeError(f"exit {returncode}: see {log}")
    return log.read_text()


def _stop_on_signal(signum, _frame):
    """SIGTERM / SIGHUP as an exception, so invoke() takes its process group down on the way out."""
    raise SystemExit(128 + signum)


def junit_skips(path):
    """The skip messages when every test of the junit file skipped, else None (also when there is no file)."""
    import xml.etree.ElementTree as ET
    try:
        cases = list(ET.parse(path).getroot().iter("testcase"))
    except (OSError, ET.ParseError):
        return None
    skips = [c.find("skipped") for c in cases]
    if not cases or any(s is None for s in skips):
        return None
    return [s.get("message", "") for s in skips]


CAPTURE_LOSS = "data lost while capturing"
# A probe that drops a capture's data (no room to send: the host fell behind reading it, on a host loaded by other
# builds, 2026-11-21: V006's wire and V003F4P6's softspi at 0 % idle) says nothing about the DUT: such a failed test
# runs again, up to this many times, and the case passes only if it then passes.
CAPTURE_LOSS_RETRIES = 2
# arduino-cli hanging in its own port watcher after the upload was over says nothing about the DUT either (twice running
# in one case at 0 % idle, 2026-12-30: h417 selfcheck): the case runs again from its upload, up to this many times.
CLI_HANG_RETRIES = 2


def junit_failed(path):
    """The names of the tests that failed or errored in a junit file ([] when there is none)."""
    import xml.etree.ElementTree as ET
    try:
        cases = list(ET.parse(path).getroot().iter("testcase"))
    except (OSError, ET.ParseError):
        return []
    return [c.get("name") for c in cases if c.find("failure") is not None or c.find("error") is not None]


def capture_lost(logs, test):
    """Whether a capture of `test` (its WireSkein report under logs) lost data on the probe."""
    for report in pathlib.Path(logs).glob(f"pytest-embedded/*/{test}/wireskein/report.json"):
        try:
            results = json.loads(report.read_text()).get("results", [])
        except (OSError, ValueError):
            continue
        if any(CAPTURE_LOSS in (r.get("reason") or "") for r in results):
            return True
    return False


def restarts(logs):
    """The DUT's restarts in the middle of a test: (test, reset reason) for each STARTUP line (every sketch prints
    `STARTUP <getResetReasonName()>` at boot) that comes after another line of the same test's dut.log. A STARTUP as
    the log's first line is the boot the console caught opening, not a restart."""
    found = []
    for log in sorted(pathlib.Path(logs).glob("**/dut.log")):
        lines = [line.strip() for line in log.read_text(errors="replace").splitlines() if line.strip()]
        for index, line in enumerate(lines):
            if index and line.startswith("STARTUP "):
                found.append((log.parent.name, line.split(None, 1)[1]))
    return found


def pico_tinyusb():
    """The patched Adafruit TinyUSB for the Pico peers, made once per patch in the bench's cache."""
    import tarfile
    import urllib.request
    patch = PICO_TINYUSB["patch"].read_bytes()
    cache = pathlib.Path(os.environ.get("CH32_TEST_ARDUINO_CACHE", pathlib.Path.home() / ".cache/ch32rv-core-bench/arduino"))
    root = cache / "pico-tinyusb" / f"{PICO_TINYUSB['version']}-{hashlib.sha256(patch).hexdigest()[:12]}"
    library = root / "Adafruit_TinyUSB_Arduino"
    if (root / "done").exists():
        return library
    shutil.rmtree(root, ignore_errors=True)
    root.mkdir(parents=True)
    archive = root / "source.tar.gz"
    with urllib.request.urlopen(PICO_TINYUSB["url"], timeout=60) as response:
        archive.write_bytes(response.read())
    if hashlib.sha256(archive.read_bytes()).hexdigest() != PICO_TINYUSB["sha256"]:
        raise RuntimeError(f"{PICO_TINYUSB['url']}: not the pinned archive (sha256)")
    with tarfile.open(archive) as tar:
        tar.extractall(root, filter="data")
    (root / f"Adafruit_TinyUSB_Arduino-{PICO_TINYUSB['version']}").rename(library)
    subprocess.run(["patch", "-p1", "-d", str(library), "-i", str(PICO_TINYUSB["patch"])], check=True,
                   capture_output=True)
    (root / "done").write_text("")
    return library


def stage_ch32rv_peer(directory, case, target):
    """peer_ch32rv/ beside the case: the peer's sketch, a sketch.yaml for the peer's board (its fqbn and chip, as
    place.peer_place resolved them) and a build_opt.h naming the controller of it the cable reaches - the host port
    for the device cases (the peer is the host), the device controller for the host cases."""
    peer = directory / "peer_ch32rv"
    shutil.copytree(CH32RV_PEERS[case], peer)
    if case in places.PEER_DEVICE_CASES:
        shutil.copyfile(PEER_FAT, peer / PEER_FAT.name)
    fqbn, controller = target["usb_peer_fqbn"], target["usb_peer_ch32rv_controller"]
    (peer / "sketch.yaml").write_text(
        f"profiles:\n  ch32rv:\n    fqbn: {json.dumps(fqbn)}\n"
        f"    port_config:\n      source: dmseq\n"
        + "default_profile: ch32rv\n")
    if case in places.PEER_DEVICE_CASES:
        if controller not in USB_HOST_PORTS:
            raise RuntimeError(f"{case}: the CH32RV peer's {controller} has no USB host the peer can run")
        opt = f"-DPEER_USB_HOST_PORT={USB_HOST_PORTS[controller]}\n"
        if case == "usb-peer-media":
            opt += "-DPEER_MEDIA=1\n"   # the audio and video host: only this case's build carries it (64 KB parts)
    else:
        opt = f"-DPEER_USB_CONTROLLER=CH32RVUsbController::{USB_CONTROLLERS[controller]}\n"
    (peer / "build_opt.h").write_text(opt)
    return dict(target, usb_peer_port=target["usb_peer_address"])


def stage_case(work, name, case, target):
    directory = work / "cases" / name / case
    directory.mkdir(parents=True)
    module = directory / MODULES[case].name
    shutil.copyfile(MODULES[case], module)
    for helper in COMMON_HELPERS + HELPERS.get(case, []):
        shutil.copyfile(helper, directory / helper.name)
    if case in PICO_PEERS and target.get("usb_peer") == "pico":
        peer = directory / "peer_pico"
        shutil.copytree(PICO_PEERS[case], peer)
        sketch = peer / "sketch.yaml"
        text = sketch.read_text()
        if "      - TINYUSB\n" not in text:
            raise RuntimeError(f"{PICO_PEERS[case]}/sketch.yaml: no '- TINYUSB' line in its libraries")
        sketch.write_text(text.replace("      - TINYUSB\n", f"      - dir: {json.dumps(str(pico_tinyusb()))}\n"))
        target = dict(target, usb_peer_port=target["usb_peer_address"])
    elif case in CH32RV_PEERS and target.get("usb_peer") == "ch32rv":
        target = stage_ch32rv_peer(directory, case, target)
    elif case in PEERS and target.get("usb_peer") != "ch32rv":
        shutil.copytree(PEERS[case], directory / "peer_s3")
        if target.get("usb_peer") == "p4":
            # The same sketch on the ESP32-P4: its sketch.yaml's p4 profile (the OTG HS port).
            sketch = directory / "peer_s3/sketch.yaml"
            text = sketch.read_text()
            m = re.search(r"^default_profile: s3_(\w+)\n", text, re.M)
            if not m or f"  p4_{m.group(1)}:\n" not in text:
                raise RuntimeError(f"{PEERS[case]}/sketch.yaml: no p4 profile beside the s3 one")
            sketch.write_text(text.replace(m.group(0), f"default_profile: p4_{m.group(1)}\n"))
        target = dict(target, usb_peer_port=places.peer_tty(target["usb_peer_serial"], mac=target.get("usb_peer_mac")))
    opts = BUILD_OPTS.get(case, "")
    # The DUT's controller the record's usb names for this kind of case (per controller: {full_speed: {...}, ...}); the
    # single form leaves the series' usual one (Auto), as before.
    controller = (target.get("usb_host_controller") if case in places.USB_CASES else
                  target.get("usb_peer_controller") if case in places.PEER_DEVICE_CASES + places.PEER_HOST_CASES else None)
    if controller and controller != "auto":
        if case in places.PEER_HOST_CASES:
            if controller not in USB_HOST_PORTS:
                raise RuntimeError(f"{case}: the record's usb.{controller} has no USB host the DUT can run")
            opts += f"-DUSB_PEER_HOST_PORT={USB_HOST_PORTS[controller]}\n"
        else:
            opts += f"-DUSB_TEST_CONTROLLER=CH32RVUsbController::{USB_CONTROLLERS[controller]}\n"
    elif case in places.PEER_HOST_CASES and target.get("usb_peer") == "p4":
        opts += "-DUSB_PEER_HOST_PORT=CH32RV_USB_HOST_PORT_HIGH_SPEED\n"   # the P4 is on the DUT's USBHS
    # Only a sketch on the bench console header can move its console (power has no sketch).
    sketch = SKETCHES.get(case, TESTS / "sketch_support/core_contracts/core_contracts.ino")
    uart = uart_console(case, target) if case != "power" and BENCH_CONSOLE.name in sketch.read_text() else None
    if uart:
        opts += f"-DCONSOLE_UART_RX={uart[0]}\n-DCONSOLE_UART_TX={uart[1]}\n"
    if opts:
        (directory / "build_opt.h").write_text(opts)
    # The probe's lines on the chip's debug pads are never test lines (bench_lines.gpio_lines).
    target = dict(target, debug_pads=places.debug_pads(target["chip"]))
    # A console on the probe's UART lines takes their pads: no test drives them (bench_lines.port_lines). The boards
    # label them plain too (<port>@PB14 beside <port>.rx): H417's complementary took PB14 / PB15 as TIM1's CH2N / CH3N
    # and the console stopped in the middle of a line (2026-11-21).
    if uart:
        target = dict(target, console_pads=list(uart))
    if case in ("selfcheck", "selfbus", "selfsys", "selfapi"):
        target = dict(target, gpio_keep_off=places.gpio_keep_off(target["chip"]))
    if case == "selfsys":
        target = dict(target, selfsys_pins=places.gpio_pads(target["chip"]))
    if case in ("eth", "eth-libs", "eth-http", "eth-update", "eth-update-loader", "eth-ota", "eth-ota-loader"):
        clocked = places.ethernet_clock(target["fqbn"])
        if clocked:
            target = dict(target, fqbn=clocked[0], f_cpu=clocked[1])
    if case in ("eth-update-loader", "eth-ota-loader", "usb-peer-firmware-loader"):
        # Tools > Remote Update: the loader in front of the sketch (the image the test serves starts with it).
        target = dict(target, fqbn=places.with_options(target["fqbn"], target["f_cpu"], "update=on")[0])
    build_id = uuid.uuid4().hex[:12]
    staged = {k: v for k, v in target.items() if k != "snapshot"}
    settings = dict(build_id=build_id, target=staged, f_cpu=target["f_cpu"], case=case)
    # The lines of gpio, spi, softspi, wire, softwire and sd come from the probe's labels (bench_lines.py).
    (directory / "case.json").write_text(json.dumps(settings, indent=2))
    if case != "power":
        shutil.copyfile(sketch, directory / f"{case}.ino")
        # Its assembly beside it (a PIOC program, sketch_support/pioc): arduino-cli builds a sketch's .S files.
        for extra in sorted(sketch.parent.glob("*.S")):
            shutil.copyfile(extra, directory / extra.name)
        shutil.copyfile(BENCH_CONSOLE, directory / BENCH_CONSOLE.name)
        # JSON strings are valid YAML scalars. No platform version is requested: use the isolated worktree platform.
        (directory / "sketch.yaml").write_text(
            f"profiles:\n  {name}:\n    fqbn: {json.dumps(target['fqbn'])}\n"
            + "".join(f"{'    libraries:' + chr(10) if i == 0 else ''}      - {lib}\n"
                      for i, lib in enumerate(CASE_LIBRARIES.get(case, ())))
            + ("    protocol: ch32rv-hid\n" if case == "hid" or target.get("upload_port", "").startswith("ch32rv-hid://") else "")
            +
            f"    port_config:\n      source: {'fixture-uart' if uart else CONSOLE_SOURCES.get(case, 'dmseq')}\n"
            + ("      baudrate: 115200\n" if uart else "")
        )
        flag = CONSOLE_FLAGS.get(case)
        (directory / "build_config.toml").write_text('[defines]\nCH32_TEST_BUILD_ID = "BENCH_BUILD_ID"\n'
                                                     + (f"[flags]\n{flag} = true\n" if flag else ""))
    return module, build_id, target


def swio_wire(host):
    """oep.wire.swio on the probe's one named port (host guide §5.3: the pins come from the port's saved
    labels, `S.swio`; since the reworked spec an attach names its pins). uiapduino attaches without pins,
    so they are put on the wire's attach."""
    from oep_client import riscv, settings
    labels = settings.labels(host)
    ports = settings.ports_named(labels)
    swio = settings.line_from_labels(labels, "swio", ports[0] if len(ports) == 1 else None)
    if swio is None:
        raise RuntimeError(f"no single swio line in the probe's labels (ports {ports}): label it <port>.swio")
    wire = riscv.Wire(host, "oep.wire.swio")
    attach = wire.attach
    wire.attach = lambda *args, **kw: attach(*args, **{"pins": (swio, 0xFFFF), **kw})
    return wire


def hid_bootloaders():
    root = pathlib.Path("/sys/bus/usb/devices")
    out = set()
    for dev in root.glob("*"):
        try:
            if (dev / "idVendor").read_text().strip() == "1209" and (dev / "idProduct").read_text().strip() == "b803":
                # With its device number: a bootloader left on the bus re-enumerates under the same name.
                out.add((dev.name, (dev / "devnum").read_text().strip()))
        except OSError:
            pass
    return out


# lui t0,0x20000 / addi t0,t0,0x780 / lui t1,0xB007B / addi t1,t1,7 / sw t1,0(t0): 0xB007B007 at 0x20000780, the
# request the UIAPduino's softreboot bootloader (bootloaders/uiapduino) stays on, as a sketch leaves it.
SOFTREBOOT_REQUEST = [0x200002B7, 0x78028293, 0xB007B337, 0x00730313, 0x0062A023]


def enter_hid(target):
    from oep_client import core, link, uiapduino
    before = hid_bootloaders()
    # The uploader's broker can retain the exclusive serial handle for a short idle period.
    deadline = time.monotonic() + 12
    while True:
        try:
            host = link.open_host(target["upload_port"])
            break
        except link.PortBusy:
            if time.monotonic() >= deadline:
                raise
            time.sleep(0.2)
    try:
        core.take(host, 30000, owner="ArduinoCore HID contract")
        # By the bootloader's own request, not by a RESET-pin reset: the test sketches read getResetReason() first
        # thing, which clears PINRSTF before the probe can halt the chip (16 ms after the pulse), and the bootloader
        # then went straight on to the sketch.
        uiapduino.run_payload(host, swio_wire(host), SOFTREBOOT_REQUEST + uiapduino.PREPARE_BOOT)
    finally:
        try:
            host.end()
        finally:
            host.link.close()
    # The board's own USB is the bootloader's: the 1209:b803 device that appears now (none was there before).
    deadline = time.monotonic() + 10
    usb = None
    while time.monotonic() < deadline and usb is None:
        new = hid_bootloaders() - before
        if len(new) > 1:
            raise RuntimeError(f"several HID bootloaders appeared: {sorted(new)}")
        usb = pathlib.Path("/sys/bus/usb/devices") / new.pop()[0] if new else None
        time.sleep(0.1)
    if usb is None:
        # What is on the bus instead says which way it went: the sketch's own device (the bootloader left at once,
        # or was never entered) or nothing of pid.codes at all (the board off the bus).
        seen = []
        for dev in sorted(pathlib.Path("/sys/bus/usb/devices").glob("*")):
            try:
                if (dev / "idVendor").read_text().strip() == "1209":
                    seen.append(f"{dev.name} 1209:{(dev / 'idProduct').read_text().strip()}")
            except OSError:
                pass
        raise RuntimeError(f"the HID bootloader did not enumerate (1209 devices now: {', '.join(seen) or 'none'})")
    target["soft_usb_topology"] = usb.name
    # Enumeration precedes udev permission assignment: wait for an accessible matching node.
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        for node in pathlib.Path("/sys/class/hidraw").glob("hidraw*"):
            if usb.resolve() in (node / "device").resolve().parents:
                try:
                    descriptor = os.open("/dev/" + node.name, os.O_RDWR | os.O_NONBLOCK)
                except (PermissionError, FileNotFoundError):
                    continue
                os.close(descriptor)
                return
        time.sleep(0.1)
    raise RuntimeError("HID bootloader has no accessible hidraw node after udev settling")


def wait_for_probe(address, tool, env, logs, chip, timeout=60):
    """The place again, once the probe answers after a power cycle (it boots for some seconds)."""
    deadline = time.monotonic() + timeout
    while True:
        time.sleep(2)
        try:
            return places.resolve(address, tool, env, logs, chip=chip)
        except Exception:
            if time.monotonic() > deadline:
                raise


def combo_addresses(names, pyproject=TESTS / "pyproject.toml", env_file=TESTS / ".env"):
    """The addresses of arduino_combos' primary profiles (NAME, or all): TEST_SERIAL_PORT_<PROFILE> from the
    environment or tests/.env, the profile upper-cased with - as _."""
    import tomllib
    combos = {}
    for line in tomllib.loads(pyproject.read_text(encoding="utf-8"))["tool"]["pytest"]["ini_options"]["arduino_combos"]:
        name, _, spec = line.partition(":")
        fields = dict(f.strip().split("=", 1) for f in spec.split(",") if "=" in f)
        combos[name.strip()] = fields["primary"]
    wanted = list(combos) if "all" in names else names
    unknown = [n for n in wanted if n not in combos]
    if unknown:
        raise ValueError(f"no combination {', '.join(unknown)} in arduino_combos")
    env = {}
    if env_file.exists():
        for line in env_file.read_text(encoding="utf-8").splitlines():
            m = re.fullmatch(r"\s*(TEST_SERIAL_PORT_[A-Z0-9_]+)\s*=\s*(\S+)\s*", line)
            if m:
                env[m.group(1)] = m.group(2).strip("'\"")
    out = []
    for name in wanted:
        key = "TEST_SERIAL_PORT_" + re.sub(r"[^A-Z0-9]", "_", combos[name].upper())
        address = os.environ.get(key) or env.get(key)
        if not address:
            raise ValueError(f"combination {name}: no {key} in the environment or tests/.env")
        out.append(address)
    return out


def load_env_file(path=TESTS / ".env", environ=os.environ):
    """tests/.env's KEY=VALUE lines into `environ` where the key is not set already, as uv's --env-file reads them (a
    value in single or double quotes taken as it is, a ` #` after an unquoted one a comment). The port records
    (OEP_PORT_MEMO_*) are what keeps the logic off a board's held pins (the M030's PA7): a run must have them,
    --env-file or not. -> the keys set."""
    if not path.exists():
        return []
    added = []
    for line in path.read_text(encoding="utf-8").splitlines():
        m = re.fullmatch(r"\s*(?:export\s+)?([A-Za-z_][A-Za-z0-9_]*)=(.*)", line)
        if not m:
            continue
        key, value = m.group(1), m.group(2).strip()
        if value[:1] in ("'", '"') and value.find(value[0], 1) > 0:
            value = value[1:value.find(value[0], 1)]
        else:
            value = re.split(r"\s+#", value, maxsplit=1)[0].strip()
        if key not in environ:
            environ[key] = value
            added.append(key)
    return added


def parse_options(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--probe", action="append",
                        help="a target's address (repeat for several); otherwise CH32RV_PROBE (tests/.env)")
    parser.add_argument("--out", type=pathlib.Path, help="new run directory; otherwise auto-number under OEP_HW_RESULTS")
    parser.add_argument("--combo", action="append", default=[], metavar="NAME|all",
                        help="a combination of tests/pyproject.toml's arduino_combos (all: every one, the full run); "
                             "its primary profile's port is TEST_SERIAL_PORT_<PROFILE> (tests/.env)")
    parser.add_argument("--case", action="append", choices=sorted(CASES), help="default: every case the target can run")
    parser.add_argument("--execute", action="store_true", help="upload test sketches, observe and operate the probe's USB power")
    args = parser.parse_args(argv)
    if args.combo:
        try:
            args.probe = (args.probe or []) + combo_addresses(args.combo)
        except ValueError as error:
            parser.error(str(error))
    if not args.probe:
        address = places.address_from_env()
        if not address:
            parser.error("--probe or CH32RV_PROBE (tests/.env) is required; no implicit equipment discovery")
        args.probe = [address]
    if len(set(a.lower() for a in args.probe)) != len(args.probe):
        parser.error("duplicate address")
    if args.out is None:
        root = os.environ.get("OEP_HW_RESULTS")
        if not root:
            parser.error("--out or OEP_HW_RESULTS is required")
        args.out = pathlib.Path(root) / ("core-" + time.strftime("%Y%m%dT%H%M%SZ", time.gmtime()) + "-" + uuid.uuid4().hex[:8])
    return args, parser


def main(argv=None):
    load_env_file()
    args, parser = parse_options(argv)
    chip = os.environ.get("CH32RV_CHIP")       # read before the isolated environment drops it (place.resolve)
    try:
        link_records = places.link_records_from_env()
    except places.PlaceError as error:
        parser.error(str(error))
    tool, toolchain, versions = tool_paths()
    work = args.out.resolve()
    work.mkdir(parents=True, exist_ok=False)
    env = isolated_environment(work, tool, toolchain)
    report = dict(execute=args.execute, tools=versions,
                  commit=subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=REPO, text=True).strip(),
                  dirty=bool(subprocess.check_output(["git", "status", "--porcelain"], cwd=REPO)), cases=[], probes={},
                  flash_backup=False, firmware_restore=False, probe_firmware_update=False, addresses=args.probe)
    packages = ("pytest", "pytest-embedded", "pytest-embedded-arduino-cli",
                "pytest-embedded-arduino-cli-ch32rv", "oep-client-python")
    report["host"] = dict(python=sys.version, packages={p: importlib.metadata.version(p) for p in packages},
        arduino_cli=invoke(["arduino-cli", "version"], work / "host/arduino-cli.log", env=env).strip(),
        ch32rv=json.loads(invoke([str(tool), "--json", "version"], work / "host/ch32rv.log", env=env)),
        uv_lock_sha256=hashlib.sha256((TESTS / "uv.lock").read_bytes()).hexdigest())
    resolved = {}

    def save():
        (work / "result.json").write_text(json.dumps(report, indent=2) + "\n")
        (work / "places.json").write_text(json.dumps(
            {n: {k: v for k, v in p.items() if k != "snapshot"} for n, p in resolved.items()}, indent=2) + "\n")
    save()
    try:
        for address in args.probe:
            try:
                target = places.resolve(address, tool, env, work / "preflight" / address.replace("://", "-").replace("/", "-"),
                                        chip=chip, record=link_records.get(places.canonical(address)))
            except Exception as error:
                name = address
                report["cases"].extend(dict(target=name, address=address, case=case, status="ENVIRONMENT_ERROR",
                                            error=str(error)) for case in (args.case or ["*"]))
                save()
                print(f"{address}: PREFLIGHT ERROR: {error}", flush=True)
                continue
            name = target["name"]
            if name in resolved:
                parser.error(f"two addresses name the target {name}")
            resolved[name] = target
            # A second port of the record's usb to the host (or to a peer): a place of its own, <target>-<port>, running
            # that kind's cases there (a part wired on several controllers alike).
            variants = [(name, target, None)]
            for kind, more in places.usb_more_ports(target.get("record")).items():
                for port in more:
                    vname = f"{name}-{port}"
                    try:
                        extra = places.resolve(address, tool, env, work / "preflight" / (address.replace("://", "-").replace("/", "-") + "-" + port),
                                               chip=chip, record=link_records.get(places.canonical(address)), usb_port=(kind, port))
                    except Exception as error:
                        report["cases"].append(dict(target=vname, address=address, case="*", status="ENVIRONMENT_ERROR",
                                                    error=str(error)))
                        print(f"{vname}: PREFLIGHT ERROR: {error}", flush=True)
                        continue
                    extra["name"] = vname
                    resolved[vname] = extra
                    variants.append((vname, extra, kind))
            for name, target, only in variants:
                report["probes"][name] = target.get("snapshot")
                for warning in target["warnings"]:
                    print(f"{name}: warning: {warning}", flush=True)
                def of_kind(c):
                    return (only is None or (only == "host" and (c in places.USB_CASES or c == "usb-upload")) or
                            (only == "peer" and c.startswith("usb-peer")))
                wanted = [c for c in (args.case or [c for c, why in target["cases"].items() if why == "run"]) if of_kind(c)]
                for case in [c for c in args.case or [] if of_kind(c)]:
                    if target["cases"].get(case, "run") != "run":
                        report["cases"].append(dict(target=name, case=case, status="SKIP", reason=target["cases"][case][6:]))
                skipped = [c for c, why in target["cases"].items() if why != "run" and c not in wanted and of_kind(c)]
                report.setdefault("not_chosen", {})[name] = {c: target["cases"][c] for c in skipped}
                save()
                for case in wanted:
                    if target["cases"].get(case, "run") != "run":
                        continue
                    result = dict(target=name, case=case, status="NOT_RUN")
                    module = None
                    report["cases"].append(result)
                    save()
                    load = hostload.IdleCpu().__enter__()
                    try:
                        if case == "power" and not args.execute:
                            result.update(status="NOT_RUN", reason="power requires --execute")
                            continue
                        module, build_id, staged = stage_case(work, name, case, target)
                        result["build_id"] = build_id
                        case_env = dict(env, CH32_TEST_BUILD_ID=build_id)
                        # harness.uiapduino_upload is loaded by -p, before pytest adds pythonpath.
                        case_env["PYTHONPATH"] = os.pathsep.join(filter(None, [str(TESTS), env.get("PYTHONPATH")]))
                        if target.get("record", {}).get("board") == places.UIAPDUINO_BOARD:
                            case_env["CH32_TEST_UIAPDUINO"] = "1"   # harness/uiapduino_upload.py writes it
                            if case not in places.SOFTUSB_CASES:
                                case_env["CH32_TEST_UIAPDUINO_NO_USB"] = "1"   # the sketch does not answer the host
                        if args.execute and (case == "hid" or (case != "power" and target.get("upload_port", "").startswith("ch32rv-hid://"))):
                            enter_hid(staged)
                        command = [sys.executable, "-m", "pytest", "-c", str(TESTS / "pyproject.toml")]
                        for plugin in PLUGINS:
                            command += ["-p", plugin]
                        command += [str(module), "--profile", name, "--port", staged["port"],
                                    "--run-mode", "all" if args.execute else "build",
                                    # arduino-cli can hang after the write is done and verified (its discoveries'
                                    # lock): the case says so after two minutes of silence. No upload is silent
                                    # that long while it works.
                                    "--upload-stall-timeout", "120",
                                    "--device-lock", "required", "--root-logdir", str(module.parent / "logs"),
                                    "--junitxml", str(module.parent / "junit.xml"), "-o", "junit_family=xunit1", "-s", "-q"]
                        if case in PEER_CASES and staged.get("usb_peer") == "pico":
                            case_env["TEST_SERIAL_PORT_PEER_PICO"] = staged["usb_peer_port"]
                        elif case in PEER_CASES and staged.get("usb_peer") == "ch32rv":
                            case_env["TEST_SERIAL_PORT_PEER_CH32RV"] = staged["usb_peer_port"]
                        elif case in PEER_CASES:
                            command += ["--peer-port", "s3:" + staged["usb_peer_port"]]
                        if case == "hid":
                            command += ["--flash-port", "ch32rv-hid://" + staged["soft_usb_topology"]]
                        elif staged.get("upload_port"):
                            command += ["--flash-port", staged["upload_port"]]
                        # A peer case builds the ESP32 sketch inside pytest too; on a loaded
                        # host that alone can take minutes. signals streams a capture per test (two dozen of them,
                        # 204 s on X035 with the probe busy, 2026-11-19).
                        # eth-update-loader installs five images, each copied twice by the loader (the
                        # previous sketch kept): minutes on the parts with 256-byte pages.
                        # The rest build and run in one to three minutes, but h417 selfcheck, with nothing wrong, ran
                        # past five on a PC with no idle CPU. An upload that hangs is stopped by --upload-stall-timeout below.
                        timeout = (900 if case in PEER_CASES or case in ("signals", "eth-update", "eth-ota",
                                                                         "eth-update-loader", "eth-ota-loader")
                                   else 600)
                        # A test still running at half of that writes every thread's stack to pytest.log (and goes
                        # on): a case killed at the timeout leaves where it hung. v407 signals once ran out its 600 s
                        # after the build with nothing logged.
                        command += ["-o", f"faulthandler_timeout={timeout // 2}"]
                        log = module.parent / "pytest.log"
                        try:
                            for attempt in range(CLI_HANG_RETRIES + 1):
                                try:
                                    invoke(command, log, env=case_env, timeout=timeout)
                                    break
                                except RuntimeError:
                                    if attempt == CLI_HANG_RETRIES or not only_own_deadlock(log.read_text(errors="replace")):
                                        raise
                                    kept = log.rename(log.with_name(f"pytest-cli-hang{attempt + 1}.log"))
                                    result.setdefault("arduino_cli_hangs", []).append(kept.name)
                                    save()
                        except RuntimeError:
                            failed = junit_failed(module.parent / "junit.xml") if args.execute else []
                            if not failed or case in ("power", "hid") or not all(
                                    capture_lost(module.parent / "logs", t) for t in failed):
                                raise
                            # Only captures that lost data failed: those tests again, on the build already made.
                            result["capture_loss_retries"] = []
                            for attempt in range(1, CAPTURE_LOSS_RETRIES + 1):
                                tag = f"retry{attempt}"
                                at = command.index(str(module))
                                again = command[:at] + [f"{module}::{t}" for t in failed] + command[at + 1:]
                                again[again.index("--run-mode") + 1] = "test"
                                again[again.index("--root-logdir") + 1] = str(module.parent / f"logs-{tag}")
                                again[again.index("--junitxml") + 1] = str(module.parent / f"junit-{tag}.xml")
                                result["capture_loss_retries"].append(dict(tests=failed, log=f"pytest-{tag}.log"))
                                save()
                                try:
                                    invoke(again, module.parent / f"pytest-{tag}.log", env=case_env, timeout=timeout)
                                    break
                                except RuntimeError:
                                    left = junit_failed(module.parent / f"junit-{tag}.xml")
                                    if attempt == CAPTURE_LOSS_RETRIES or not left or not all(
                                            capture_lost(module.parent / f"logs-{tag}", t) for t in left):
                                        raise
                                    failed = left
                        result["status"] = "PASS" if args.execute else "COMPILE_PASS"
                        skips = junit_skips(module.parent / "junit.xml") if args.execute else None
                        if skips:
                            # Every test skipped (its lines are not labelled): not a pass.
                            result.update(status="SKIP", reason="; ".join(skips))
                        if args.execute and case == "power":
                            # The probe came back: the same chip is still on the port.
                            again = wait_for_probe(address, tool, env, module.parent / "after", chip)
                            if again["target_name"] != target["target_name"]:
                                raise RuntimeError(f"after the power cycle the port has {again['target_name']}")
                    except Exception as error:
                        result.update(status="FAIL", error=str(error))
                        if args.execute and module is not None:
                            # A test that failed because the DUT restarted under it says so first.
                            restarted = restarts(module.parent / "logs")
                            if restarted:
                                result["restarted"] = [f"{test}: {reason}" for test, reason in restarted]
                                result["error"] = ("the DUT restarted (" + "; ".join(result["restarted"]) + "); "
                                                   + result["error"])
                        if args.execute and case == "power":
                            # Pass or fail, the next case must not start while the probe still boots.
                            try:
                                wait_for_probe(address, tool, env, module.parent / "after-fail", chip)
                            except Exception as again:
                                result["after"] = str(again)
                    finally:
                        load.__exit__()
                        result["cpu_idle_percent"] = load.facts()
                        save()
                        print(f"{name}/{case}: {result['status']}", flush=True)
                        if result["status"] == "FAIL" and result["cpu_idle_percent"]:
                            print("  the PC's idle CPU: {average} % on average, {busiest_10s} % in the busiest 10 s"
                                  .format(**result["cpu_idle_percent"]), flush=True)
    finally:
        save()
    print(work / "result.json")
    return int(any(r["status"] in {"FAIL", "ENVIRONMENT_ERROR"} for r in report["cases"]))


if __name__ == "__main__":
    signal.signal(signal.SIGTERM, _stop_on_signal)
    signal.signal(signal.SIGHUP, _stop_on_signal)
    raise SystemExit(main())
