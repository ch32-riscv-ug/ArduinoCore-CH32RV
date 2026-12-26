# Getting started

[日本語](getting-started.ja.md)

From a new CH32 chip or board to a blinking LED and text from `Serial` on your PC.

1. [What you need](#1-what-you-need)
2. [Install](#2-install)
3. [Wire it up](#3-wire-it-up)
4. [Choose the board and the port](#4-choose-the-board-and-the-port)
5. [Blink an LED](#5-blink-an-led)
6. [See Serial's output](#6-see-serials-output)
7. [What to read next](#7-what-to-read-next)

## 1. What you need

- A board with a CH32 RISC-V chip. Note the chip's part number (`CH32V203C8T6`, for example)
- A way to upload, one of these two

| Way | Works with | What it is like |
|---|---|---|
| **A debug probe** (a WCH-LinkE is recommended) | Every chip | Recovers a chip whose sketch no longer runs. One cable does uploads, serial and the debugger |
| **A USB cable only** | Boards that upload over USB (table below) | No extra part. Depending on the sketch, the next upload may need a button press on the board |

For a bare chip, or if you are unsure which to buy, get a WCH-LinkE. The first WCH-Link (without the E) cannot upload to CH32V002 / V003 / V004.

Boards you can start with over USB alone:

| Board | The first upload |
|---|---|
| UIAPduino Pro Micro CH32V003 V1.4 | Hold RESET, plug in USB, and let go at once ([steps](uiapduino-hid-upload.md)) |
| Seeed Studio XIAO CH32X035 | Hold B (BOOT) and plug in USB |
| CH32X035 boards with a BOOT (DOWNLOAD) key, such as WeAct's | Hold the key and plug in USB |
| CH32V103 / V20x / V30x / L103 boards with a BOOT0 jumper or key | Set BOOT0 high and plug in USB |

On WeAct's CH32V003 / V006 CoreBoards, install the USB bootloader once with a probe; after that they upload over USB ([upload routes](upload-routes.md)).

## 2. Install

### Arduino IDE

1. Add this line under File > Preferences > Additional boards manager URLs:

   ```text
   https://ch32-riscv-ug.github.io/ArduinoCore-CH32RV/package_ch32-riscv-ug_index.json
   ```

2. Open Tools > Board > Boards Manager, find "CH32 RISC-V" and install it. The compiler and the upload tool come with it.

### arduino-cli

```sh
arduino-cli config add board_manager.additional_urls https://ch32-riscv-ug.github.io/ArduinoCore-CH32RV/package_ch32-riscv-ug_index.json
arduino-cli core update-index
arduino-cli core install ch32-riscv-ug:ch32rv
```

`arduino-cli core update-index` and `arduino-cli core upgrade` bring in newer versions.

With only a `sketch.yaml` profile, the `wchlink://` and `oep://` ports are not listed: arduino-cli does not run the port discovery of a core that a profile installed. Install the core as above, or name the port as in `-p wchlink://<serial> -l wchlink`.

### Permissions on Linux

On Linux, install the udev rules once so that an ordinary user can open probes and bootloaders. `<version>` is that of the installed `ch32rv`.

```sh
~/.arduino15/packages/ch32-riscv-ug/tools/ch32rv/<version>/ch32rv doctor --emit-udev | sudo tee /etc/udev/rules.d/60-ch32rv.rules
sudo udevadm control --reload-rules && sudo udevadm trigger
```

Then unplug the probe or the board and plug it in again.

## 3. Wire it up

If your board uploads over USB alone, skip to [4](#4-choose-the-board-and-the-port).

Connect the WCH-LinkE and the board with these three to six wires.

| WCH-LinkE | Board | For |
|---|---|---|
| GND | GND | Always needed |
| 3V3 | 3V3 | Powering the board. Leave it out if the board has its own supply |
| SWDIO | SWDIO in the table below | Uploading and debugging |
| SWCLK | SWCLK in the table below (not needed on one-wire chips) | The same |
| RX | The chip's TX (table below) | `Serial` output to the PC |
| TX | The chip's RX (table below) | From the PC to `Serial`. Leave it out if you send nothing |

| Series | SWDIO | SWCLK | `Serial` TX / RX |
|---|---|---|---|
| CH32V002 / V003 / V004 | PD1 | not needed | PD5 / PD6 |
| CH32V005 / V006 / V007 / M007 | PD1 | not needed | PD5 / PD6 |
| CH32V103, V203, V208, V303, V305, V307, V317 | PA13 | PA14 | PA9 / PA10 |
| CH32V205 | PA13 | PA14 | PB6 / PB7 |
| CH32V407 / V467 | PA13 | PA14 | PA9 / PA10 |
| CH32X033 | PC18 | PC19 | PA10 / PA11 |
| CH32X035 | PC18 | PC19 | PB10 / PB11 |
| CH32X305 / X315 | PA13 | PA14 | PD4 / PD5 |
| CH32L103 | PA13 | PA14 | PA9 / PA10 |
| CH32M103 | PA13 | PA14 | PB6 / PB7 |
| CH32M030 | PA3 | PA2 | PC1 / PC2 |
| CH32H415 / H417 | PB9 | PB8 | PB14 / PB15 |
| CH32H416 | PB9 | PB8 | PB6 / PB7 |

On some parts with fewer pins, `Serial` is on other pins:

| Part | `Serial` TX / RX |
|---|---|
| CH32V208GBU6, CH32V305FBP6 / GBU6, CH32L103F8P6 | PB6 / PB7 |
| CH32M030C8U3 / G8R7 / K8U7 | PB6 / PB5 |
| CH32H417MEU6 | PA9 / PA10 |
| CH32H417WEU6 | PD13 / PD12 |
| CH32V002D4U6, CH32V005D6U6, CH32V006D8U7 | No default pins: choose them with `Serial.setPins(rx, tx)` |

You can move `Serial` to other pins too ([pins and peripherals](pins-and-peripherals.md)).

- **Voltage:** the WCH-LinkE's signals are 3.3 V. On CH32H41x some pins run at 1.2 V at boot, so read [VIO18 Supply](board-menus.md#vio18-supply-vio18) before you connect 3.3 V signals to them.
- Check the power wires before you plug in USB.

## 4. Choose the board and the port

1. Pick your board under Tools > Board > CH32 RISC-V. If its product name is not there, pick the chip series' Generic board (for a CH32V203C8T6, **Generic CH32V203**).
2. Pick the part number under Tools > Part Number. If you do not know it, `ANY` works.
3. Pick what to upload to under Tools > Port.

| Way | Port |
|---|---|
| WCH-Link / WCH-LinkE | `wchlink://...` |
| OEP probe | `oep://...` |
| USB only, the first upload | `ch32rv-bootloader://WAIT_FOR_BOOT` (press Upload first, then put the board in its bootloader) |
| USB only, from the second upload | `ch32rv-app://...` with the board's name, or its serial port |

Leave the other menus as they are.

## 5. Blink an LED

1. Open File > Examples > CH32RV > 01.Basics > Blink.
2. If you picked a Generic board, name the pin your LED is on at the top of the sketch. A product board does not need this.

   ```cpp
   #define LED_BUILTIN PA1   // look the LED's pin up in your board's schematic
   ```

   If the board has no LED, connect pin → resistor (330 Ω to 1 kΩ) → the LED's long leg, and its short leg → GND.
3. Press Upload.

With `WAIT_FOR_BOOT`, put the board in its bootloader within 60 seconds of pressing Upload, as described in [1](#1-what-you-need).

It works if the LED blinks every half second. If you do not know which pin the LED is on, the example `CH32RV > 02.GPIO > PinCapabilities` prints the pins your chip has to `Serial`.

## 6. See Serial's output

Upload this sketch:

```cpp
void setup() {
  Serial.begin(115200);
}

void loop() {
  Serial.print("millis = ");
  Serial.println(millis());
  delay(1000);
}
```

Keep the `wchlink://...` port you uploaded to and open the Serial Monitor at 115200 bps. It works if a line appears every second.

`Serial` is the chip's UART, on the TX / RX pins in the table above. Without the UART wires, or on a board that uploads over USB alone, print another way:

| What is connected | Use in the sketch |
|---|---|
| The UART wires | `Serial` |
| The debug wires only | `SerialDMSeq` (`#include <SerialDMSeq.h>`; used like `Serial`) |
| The chip's USB to the PC | `SerialUSB` (`#include <CH32RVUsbDevice.h>`) |

The Serial Monitor reads all of them, on `wchlink://...` or the board's own port. [Debug output](debug-output.md) compares them.

On a board that uploads over USB alone, a sketch that calls `SerialUSB.begin()` lets you upload the next one without pressing a button.

## When it does not work

| What you see | What to check |
|---|---|
| The probe is not in the port list | On Linux, the [udev rules](#permissions-on-linux). Unplug the probe and plug it in again |
| The upload cannot connect | The GND, SWDIO and SWCLK wires, and whether the chip has power |
| `error[target-protected]` | The chip is read-protected: [troubleshooting](troubleshooting.md) |
| The upload is refused because the series differs (exit 23) | Tools > Board does not match the chip on the board |
| `no LED_BUILTIN on this board` | Write `#define LED_BUILTIN` at the top of the sketch |
| The sketch is too big | Set Part Number to the real part, then see [making a sketch small](small-sketch.md) |
| Nothing in the Serial Monitor | TX and RX swapped, or the Generic default pins are not the ones your board wires |

More symptoms are in [troubleshooting](troubleshooting.md).

## 7. What to read next

| What you want | Document |
|---|---|
| Pin names, PWM, analog input, I2C, SPI | [Pins and peripherals](pins-and-peripherals.md) |
| Sketches that do not lean on `delay()` | [How to structure a sketch](sketch-guide.md) |
| An example close to what you are making | [Guide to the examples](examples.md) |
| Another chip | [Choosing a chip](choosing-a-chip.md) |
| To move from another Arduino | [Moving from another environment](moving-from-other-cores.md) |
| What a menu does | [Board menus](board-menus.md) |
