# ArduinoCore-CH32RV

[日本語](README.ja.md)

An Arduino core for WCH's CH32 RISC-V microcontrollers. The same way of writing a sketch works from the CH32V003 with 2 KB of
RAM up to the CH32H417 with two cores, 400 MHz and 5 Gbit/s USB.

It is made by the community and is not an official WCH project.

- **Arduino's functions and libraries:** `Serial`, `Wire`, `SPI`, `Servo`, `SoftwareSerial`, interrupts, PWM, analog input
- **APIs in ESP32's form:** `Serial.setPins()`, `timerBegin()`, `Preferences`, `Network`, `WebServer`, `HTTPClient`, `SD`, `ArduinoOTA` and more
- **USB:** be a keyboard, mouse, serial port, MIDI device, drive, sound card or camera, or be the host that USB devices plug into
- **What the chips have:** capture and output by DMA, PWM for motors, op-amps, CAN, I2S, camera, LCD, the second core
- **Small:** an empty sketch is under 1 KB, one that prints to `Serial` about 2 KB (CH32V003)
- **One install brings all the tools:** compiler, upload, serial monitor and debugger, for Arduino IDE 2 and arduino-cli on Linux (x86_64, arm64), macOS (Apple Silicon) and 64-bit Windows

## Chips and boards

| Series | In short |
|---|---|
| CH32V002 / V003 / V004 / V005 / V006 / V007, M007 | 48 MHz, small and cheap, also run on 5 V |
| CH32X033 / X035 | 48 MHz, USB, also run on 5 V. X035 has USB PD |
| CH32V103, L103 / M103, M030 | 72 to 96 MHz, USB. L103 is for low power, M030 for motors |
| CH32V203 / V205 / V208 | 144 to 160 MHz, USB, CAN. V208 has Ethernet, V205 High Speed USB |
| CH32V303 / V305 / V307 / V317 | 144 MHz, FPU. V307 / V317 have Ethernet |
| CH32V407 / V467 | 200 MHz, 200 KB of RAM, High Speed USB, Ethernet, vector instructions |
| CH32X305 / X315 | 240 MHz, High Speed USB. X315 also SuperSpeed |
| CH32H415 / H416 / H417 | Two cores at 400 MHz + 100 MHz, 896 KB of RAM, High Speed and SuperSpeed USB, camera, LCD |

Every series has a `Generic <series>` board that fits any board with that chip. These products have boards of their own:

- UIAPduino Pro Micro CH32V003 V1.4
- WeAct CH32V003F4U6 CoreBoard, WeAct CH32V006F8U6 CoreBoard
- Seeed Studio XIAO CH32X035
- WeAct Logic Analyzer V2

Flash, RAM, supply voltage and how to choose are in [Choosing a chip](docs/guide/choosing-a-chip.md), and each series' limits in
[Support and limits by series](docs/reference/support-status.md). The Arm-based CH32F and the CH57x / CH58x / CH59x radio chips are not covered.

## Installation

Add this URL under Arduino IDE → Preferences → Additional Boards Manager URLs, then install **CH32 RISC-V** from the Boards Manager:

```text
https://ch32-riscv-ug.github.io/ArduinoCore-CH32RV/package_ch32-riscv-ug_index.json
```

With arduino-cli:

```sh
arduino-cli config add board_manager.additional_urls https://ch32-riscv-ug.github.io/ArduinoCore-CH32RV/package_ch32-riscv-ug_index.json
arduino-cli core update-index
arduino-cli core install ch32-riscv-ug:ch32rv
```

**On Linux, install the udev rules once first** ([how](docs/guide/getting-started.md#permissions-on-linux)). Without them the probe's port is not listed.

## First upload

Uploading takes a debug probe such as the WCH-LinkE. Some boards also upload over USB alone.

[Getting started](docs/guide/getting-started.md) goes from the wiring and choosing the board to a blinking LED and `Serial`'s output.
If something does not work, see [Troubleshooting](docs/guide/troubleshooting.md).

## Documentation

| You want to | Read |
|---|---|
| Start | [Getting started](docs/guide/getting-started.md) |
| Choose a chip | [Choosing a chip](docs/guide/choosing-a-chip.md) |
| Come from AVR, ESP32 or another CH32 core | [Moving from another environment](docs/guide/moving-from-other-cores.md) |
| Know the pin names, PWM, I2C, SPI | [Pins and peripherals](docs/guide/pins-and-peripherals.md) |
| Find an example | [Guide to the examples](docs/guide/examples.md) |
| See the libraries | [Bundled libraries](docs/reference/libraries.md) |
| Know what the Tools menu does | [Board menus](docs/guide/board-menus.md) |
| Use USB, the network, SD cards, low power, two cores | [All documents](docs/README.md) |

## Versions

The core is at 0.x: a new version may change APIs and menus. The [CHANGELOG](CHANGELOG.md) says what changed, and
[Public API](docs/reference/public-api.md) what is meant to stay from version to version.

Please send bugs and wishes as an [issue](https://github.com/ch32-riscv-ug/ArduinoCore-CH32RV/issues). The part number, the board menu
settings, the core's version and a short sketch make it quick to look into.

To work on the core itself, start from ["For developers" in the document list](docs/README.md#4-for-developers).

## License

Code and documentation authored by this project are licensed under the [MIT License](LICENSE).
Third-party material retains its own license.

| path | origin | license |
|---|---|---|
| `cores/arduino/api/` | ArduinoCore-API 1.5.2 | LGPL-2.1-or-later |
| `libraries/FS/src/fatfs/` | FatFs R0.16 with its author's patches 1 and 2 | FatFs license (1-clause BSD-style) |
| `libraries/Network/src/lwip-src/`, `lwip/`, `netif/` (its headers) | lwIP 2.2.1 | BSD-3-Clause |
| `libraries/NetworkClientSecure/src/mbedtls-src/`, `mbedtls/`, `psa/`, `tf-psa-crypto/` (its headers), `extras/mbedtls-config-check/` | Mbed TLS 4.1.1 | Apache-2.0 or GPL-2.0-or-later |
| USB serial chip sequences in `libraries/CH32RVUsbHost/src/CH32RVUsbHostCdc.cpp` | rewritten from TinyUSB's cdc_host.c (after the Linux drivers) | MIT |
| `bootloaders/uiapduino/` (three UIAPduino bootloader images and a patch) | UIAP's fork of rv003usb (YuukiUmeta-UIAP/rv003usb 7ae2940): the factory V1.41, its modified build, and softreboot built from it with a patch | MIT (`LICENSE.rv003usb`) |
| `bootloaders/rv003usb/` (three rv003usb bootloader images and a patch) | rv003usb 7f78d7b5's bootloader / bootloader_v006 (ch32fun a8242046) | MIT (`LICENSE.rv003usb`) |

Pinned revisions and file hashes are recorded in `vendor/*.lock.toml` and checked by the vendor tools.
