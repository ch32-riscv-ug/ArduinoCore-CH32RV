# Support and limits by series

[日本語](support-status.ja.md)

Use this page once you have a chip, to look up what to watch out for on its series. The table of clocks, flash, RAM and USB, and how to
choose, is in [Choosing a chip](../guide/choosing-a-chip.md); what works peripheral by peripheral is in the
[Peripheral support table](peripheral-support.md); what to know when you write to registers yourself is in [Chip caveats](chip-caveats.md).

- [What works on every series](#what-works-on-every-series)
- [What to watch out for on each series](#what-to-watch-out-for-on-each-series)
- [How much flash and RAM](#how-much-flash-and-ram)
- [The supply of the high-speed pins (VIO18)](#the-supply-of-the-high-speed-pins-vio18)
- [Product boards](#product-boards)
- [Not there yet](#not-there-yet)

## What works on every series

CH32V002 to V007, M007, V103, V203, V205, V208, V303, V305, V307, V317, V407, V467, X033, X035, X305, X315, L103, M103, M030, H415, H416 and H417 each
have a board (`Generic <series>`), and on all of them you can use:

- Arduino's functions: `digitalWrite()`, `attachInterrupt()`, `analogRead()`, `analogWrite()`, `tone()`, `pulseIn()` and so on
- `Serial`, `Wire` (controller and target), `SPI`, `Servo`, `SoftwareSerial`
- sleep, the watchdog, the reset reason, the chip's ID
- values kept in the built-in flash (`Preferences`)
- uploading, the serial monitor and the debugger, with a WCH-LinkE or an OEP probe (the first WCH-Link cannot write V002 to V007 and M007)

What each library supports is in [Bundled libraries](libraries.md).

## What to watch out for on each series

| Series | Watch out for |
|---|---|
| V003 | 2 KB of RAM: see [Writing for a small chip](../guide/small-sketch.md). `analogRead()` has 10 bits |
| V002, V004 to V007, M007 | No USB. On V002 to V006 PD7 leaves the factory as the reset pin and is no GPIO then ([Reset Pin](../guide/board-menus.md#reset-pin-resetpin)) |
| V103 | USB works with CPU Clock at 72 or 48 MHz |
| V203 | The part numbers differ a lot in what they have: choose yours in Part Number. Only the RB has Ethernet |
| V205 | Chips with 0 as the 5th digit of the lot number have no USB PD |
| V208, V203RB | Ethernet needs CPU Clock at 120 or 60 MHz, and USB does not work meanwhile. CH32V208CBU6 has no Ethernet. V208's Bluetooth LE is not supported |
| V303 | No High Speed USB and no Ethernet |
| V305 | No Ethernet |
| V307, V317 | Ethernet needs an 8 MHz crystal (tell `ETH.setHseFrequency()` about another one). HTTPS needs 96 KB of RAM or more |
| V407, V467 | USB is High Speed only and needs the 25 MHz crystal. Ethernet uses the same crystal |
| X033, X035 | No open-drain output: the core imitates it by switching to input. On early lots the hardware I2C and some ADC channels do not work ([how to tell](chip-caveats.md#ch32x035--x033)). Only X035's R8T6, C8T6, G8U6 and G8R6 can be a USB host |
| X305, X315 | USB is High Speed (X315 also SuperSpeed, as a device). There is no separate Full Speed port |
| L103, M103 | USB does not work with CPU Clock at 8 MHz |
| M030 | Has gate drivers for motors. On a board where the pins go to a motor stage, do not make them outputs without knowing the circuit. `lightSleep()` counts in steps of about 150 ms |
| H415, H416, H417 | [Two cores](../guide/dual-core.md), and [pins that run on a low voltage](#the-supply-of-the-high-speed-pins-vio18). The High Speed USB pins (PB8 / PB9) are the upload wires too: no debugger while they are in use. Only H417 has Ethernet |

## How much flash and RAM

The build's limits follow the [Part Number](../guide/board-menus.md#part-number-part) you choose. The default, `ANY`, is the size of the smallest part in the series.

- **The larger V303, V307 and V317, V203RB, V208, V407 and V467:** [Flash / RAM Split](../guide/board-menus.md#flash--ram-split-ramsplit) divides the memory between flash and RAM. The menu also appears for V303's CB and RB, for V203 parts other than the RB and for V407's KE, but does nothing there: their sizes stay the part's own.
- **X305 and X315:** a sketch can use the 192 KB that read without wait states. The chip has slower flash behind it, which is not counted in the limit.
- **H415, H416 and H417:** the sketch is stored in flash and copied to RAM at startup, where it runs. Where code and variables go depends on CPU Core.

| CPU Core | Code | Variables and stack | Heap |
|---|---|---|---|
| V5F (default) | Fast RAM of its own (128 KB); the rest in the shared RAM (512 KB) | Fast RAM of its own (256 KB) | The shared RAM |
| V3F | The shared RAM (512 KB) | The shared RAM | The shared RAM |

How to see what a sketch uses is in [Memory and sizes](../guide/memory.md).

## The supply of the high-speed pins (VIO18)

On CH32H415, H416 and H417 these pins do not run on 3.3 V but on VIO18, a supply made inside the chip:

PA13 to PA15, PB0 to PB1, PB10 to PB14, PC0 to PC3, PC6 to PC12, PD0 to PD7, PD9 to PD15, PE0 to PE1, PE7 to PE15, PF0 to PF5, PF11 to PF14

- At startup VIO18 has the voltage that the board's wiring of the XO pin selects. On the evaluation board that is 1.2 V, so a High is not 3.3 V.
- **An input may go up to VIO18 + 0.3 V. Connecting a 3.3 V signal while VIO18 is 1.2 V damages the chip.** None of these pins tolerates 5 V.
- To connect 3.3 V parts, set Tools > [VIO18 Supply](../guide/board-menus.md#vio18-supply-vio18) to 3.3 V, or call `CH32RV.setVio18Millivolts(3300)`. The menu's voltage is set before `setup()`, but for a short time after power-on the pins still have the old one.
- On a board with 1.8 V parts on VIO18, do not raise it.
- To measure 0 to 3.3 V on PC0 to PC3 with the high-speed ADC (HSADC), set VIO18 to 3.3 V too.

## Product boards

A board listed by name has the pin names and the upload method of that product. The peripherals are used as on the same chip's Generic board.

| Board | Chip | What is special |
|---|---|---|
| UIAPduino Pro Micro CH32V003 V1.4 | CH32V003F4U6 | Uploads over USB ([how](../guide/uiapduino-hid-upload.md)). Pins can be written as the board's numbers and as `D0` and up |
| WeAct CH32V003F4U6 CoreBoard | CH32V003F4U6 | Uploads over USB once a bootloader has been written with a probe ([how](../../bootloaders/README.md)) |
| WeAct CH32V006F8U6 CoreBoard | CH32V006F8U6 | The same |
| Seeed Studio XIAO CH32X035 | CH32X035G8U6 | Uploads over USB. Pins can be written as `D0` and up. The board does not stand more than 5 V, so the USB PD library is a build error on it |
| WeAct Logic Analyzer V2 | CH32H417WEU6 | Keeps the factory firmware and uploads over USB through its bootloader ([App Start](../guide/board-menus.md#app-start-appstart-weact-logic-analyzer-v2)). `D0` to `D15`, `PIN_BUTTON`, `PIN_RGB_LED`, `PIN_LEVEL_DAC` |

Examples for each are in [libraries/CH32RV/examples/08.Boards](../../libraries/CH32RV/examples/README.md).

## Not there yet

The main things the chips have and this core cannot use yet:

- **Radio:** V208's Bluetooth LE. There is no plan to support it.
- **Network:** an external PHY (100 Mbit/s and 1 Gbit/s), Ethernet over SPI, IPv6, HTTPS on V208.
- **USB:** both ports of V407 / V467 at once, USB 2.0 devices on H41x's SuperSpeed port, switching between source and sink in USB PD.
- **External memory:** FSMC / FMC, V467's built-in PSRAM, the fast modes of eMMC.
- **Buses:** CAN FD, I3C, smart cards (UART).
- **File systems:** none on the built-in flash. Keep named values with [Preferences](../../libraries/Preferences/README.md) and files on an SD card. There is no `EEPROM.h` either.
- **RTOS:** none is included. To divide the work, use [CH32RVTaskKit](../../libraries/CH32RVTaskKit/README.md) and [CH32RVSyncKit](../../libraries/CH32RVSyncKit/README.md).

If you miss something, tell us in an [issue](https://github.com/ch32-riscv-ug/ArduinoCore-CH32RV/issues). The complete list, for people working on the core, is [Unimplemented features](../dev/unimplemented.md).
