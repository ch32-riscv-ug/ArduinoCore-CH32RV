# Board menus

[日本語](board-menus.ja.md)

What the settings in the Tools menu do. **Uploads work with the defaults.** Read this when you want to change the clock, the size, or how pins are chosen.

The menus differ from board to board: one that means nothing for a chip is not shown. The name in brackets, such as `part`, is the one an arduino-cli FQBN and `sketch.yaml` use.

```sh
arduino-cli compile --fqbn ch32-riscv-ug:ch32rv:CH32V203:part=CH32V203C8T6,clock=96,opt=os MySketch
```

## Where to look first

| What you want | Menu |
|---|---|
| The build stops because the sketch is too big | Set [Part Number](#part-number-part) to the real part, then see [making a sketch small](small-sketch.md) |
| Less power, or USB or Ethernet | [CPU Clock](#cpu-clock-clock) |
| A more exact UART rate or clock | [Clock Source](#clock-source-clocksrc), [RTC Clock](#rtc-clock-rtcclock) |
| Faster code | [Optimize](#optimize-opt) |
| `printf("%f")`, or double precision | [Floating Point](#floating-point-float) |
| Drop an unused UART or I2C, or fix the pins | [USARTn / I2Cn / SPIn](#usartn--i2cn--spin-pin_usart1-and-so-on) |
| Uploads stop with `error[target-protected]` | [Remove Read Protection](#remove-read-protection-before-sketch-upload-unprotect) |
| Updates over the network or USB | [Remote Update](#remote-update-update) |
| A fault you cannot explain | [Core Debug Level](#core-debug-level-debuglevel), [Stack Check](#stack-check-stackcheck) |

## The chip and its clock

### Part Number (`part`)

The default is `ANY`. It builds for the smallest flash and RAM of the series, so the result fits every part in it.

- Choosing the real part gives you all of its flash and RAM. CH32V006's `ANY`, for example, is 16 KB + 4 KB, and CH32V006K8U6 is 62 KB + 8 KB.
- Parts have different pin counts, so the pin names (`PA0` and so on) follow the part. Naming a pin the part does not have stops the build.
- If a sketch keeps data in the internal flash with `CH32RV_FLASH_STORE` or Preferences, changing the part moves where that data is kept ([saving to flash](flash-store.md)).

### CPU Clock (`clock`)

The system clock. Each entry says what works at that frequency (USB, Ethernet).

| Series | Default | Choices (MHz) |
|---|---|---|
| V00x / M007 | 48 | 48, 24, 8 |
| V103 | 72 | 72, 48, 8 |
| V203 / V208 | 144 | 144, 120, 96, 72, 60, 48, 8 |
| V205 | 160 | 160, 120, 80, 40, 8 |
| V303 / V305 / V307 / V317 | 144 | 144, 96, 72, 48, 8 |
| V407 / V467 | 200 | 200, 120, 60, 20 |
| X033 / X035 | 48 | 48, 24, 12, 8 |
| X305 / X315 | 240 | 240, 20 |
| L103 / M103 | 96 | 96, 72, 48, 8 |
| M030 | 72 | 72, 48, 24, 8 |
| H415 / H416 / H417 | V5F 400, V3F 100 | one setting |

- `F_CPU` becomes the frequency you choose. `Serial`, `SPI`, `Wire` and the timers work out their rates from their own bus clock, so the sketch needs no change.
- **USB:** at an entry marked "no USB", neither the USB device nor the USB host runs.
- **Ethernet on V208 and V203RB:** it runs only at 120 MHz or 60 MHz, and USB does not run at those two. Calling `ETH.begin()` at any other clock stops the build.
- **8 MHz on X033 / X035:** the ADC's lower limit (3 MHz) cannot be reached, so calling `analogRead()` and the like stops the build.
- **H41x:** the entry names the frequencies of both cores. [CPU Core](#cpu-core-core) decides which one is `F_CPU`.
- `getCpuFrequencyMhz()` and `getApbFrequency()` read the clock. Nothing changes it at run time.

### Clock Source (`clocksrc`)

What the CPU Clock frequency is made from.

| Entry | What it is |
|---|---|
| `internal` | The chip's own oscillator (HSI). Needs no part; about 1 % off |
| `crystal` | An external crystal (HSE). Exact |

The default is `internal`, and `crystal` on V208 and H41x: V208's Ethernet needs a crystal's accuracy, and H41x boards carry one for USB.

- The crystal's frequency is fixed: 24 MHz on V00x / M007; 8 MHz on V103, V20x, V205, V30x, L103 and M030; 32 MHz on V208; 20 MHz on X305 / X315; 25 MHz on V407 / V467 and H41x. On a board with another crystal, choose `internal`.
- If the crystal does not start (the core waits about 10 ms), the chip does not stop: it makes the same frequency from HSI. `CH32RV.getClockSource()` says which one is in use.
- V208's 8 MHz entry and V407 / V467's 20 MHz entry run from HSI even with `crystal`.
- X033 / X035 have no crystal input, so they have no such menu.

### RTC Clock (`rtcclock`)

The clock behind `time()`. Series with an RTC have this menu: V103, V20x, V205, V30x, V4x7, L103 / M103 and H41x.

| Entry | What it is |
|---|---|
| `internal` (default) | The chip's low-speed oscillator (LSI). Measured and adjusted at boot, and still up to minutes a day off |
| `crystal` | A 32.768 kHz crystal on PC14 / PC15 (LSE). Within seconds a day |

- If the crystal does not start (the core waits 2 seconds), the RTC runs from LSI. `CH32RV.getRtcClock()` says which.
- Changing this menu clears the RTC's time and the backup words.

See also [Sleep and time](low-power-and-time.md).

### Flash / RAM Split (`ramsplit`)

How the internal SRAM is shared between flash that runs without wait states and RAM. The larger parts of V303, V307 and V317, and V203RB, V208 and V407 / V467 have it.

| Series | Splits (flash + RAM; the factory one first) |
|---|---|
| V303 / V307 / V317 (RC, VC, WC) | 256 + 64, 224 + 96, 192 + 128, 288 + 32, 128 + 192 KB (128 + 192 on newer lots only) |
| V203RB, V208 | 128 + 64, 144 + 48, 160 + 32 KB |
| V407 / V467 (RE, VE, WE) | 512 + 200, 576 + 136 KB |

- The size limits of the sketch and of RAM follow the split.
- The split is stored in the chip's option bytes. If it differs, the core rewrites it once at boot and resets.
- On a read-protected chip, or a lot without the chosen split, the core rewrites nothing and stops before `setup()`.

## Size and speed

### Optimize (`opt`)

| Entry | What it does |
|---|---|
| `oz` (default) | The smallest code (`-Oz` with LTO) |
| `oz_saverestore` | Another 4-5 % smaller; code with many function calls runs 7-9 % slower |
| `os` | About 8 % larger than `oz`, and faster |
| `o2`, `o3` | Speed first |
| `oz_nolto` | No LTO, for reading the map or the disassembly function by function |

LTO in `oz` takes 9-24 % off the flash at the same speed. To follow a sketch in the debugger, use "Optimize for Debugging" instead of this menu ([GDB debugger](debugger.md)).

### Floating Point (`float`)

Whether decimals are computed in 32 bits (float) or 64 bits (double), and whether `printf` prints `%f`.

| When | Entry |
|---|---|
| Normally | `float_printf` (default): the precision of Arduino on AVR (about 7 digits), with `%f` |
| `printf` without decimals, and every kilobyte counts | `float` |
| 15 digits, for coordinates and the like | `double` or `double_printf` |
| `%e`, `%g` or `sscanf("%f")` | An entry with `libc` (5-11 KB more) |

A sketch that uses neither decimals nor `printf` is the same size with every entry. The reasons for the default, the measured sizes and the differences from C's `printf` are in [printf and floating point](printf-float.md).

### parseFloat (`parsefloat`)

How `Serial.parseFloat()` computes. The default, `auto`, follows Floating Point. `int` is exact up to 11 digits and small, `float` is the smallest but can be off by the last bit, and `double` is always exact.

### Stack Size (`stack`)

The stack reserved at the top of RAM. The default is a sixteenth of the RAM (512 B to 4 KB; 16 KB on H41x).

- Raise it for a sketch with deep recursion or large local arrays that also uses much `malloc()` or `String`: a stack deeper than its reservation silently writes over the heap.
- The heap's limit comes down by as much as you raise it. On parts with 4 KB of RAM or less you can lower it (384 B) and use the RAM for global variables.
- [Stack Check](#stack-check-stackcheck) shows whether it is enough.

How this works is in [how a sketch is put together](sketch-guide.md#6-the-boundary-between-stack-and-heap).

## Pins

### USARTn / I2Cn / SPIn (`pin_usart1` and so on)

How each serial port, I2C and SPI gets its pins.

| Entry | What it does |
|---|---|
| Auto (default) | The sketch decides: the default pins, or those given to `setPins()` |
| Pin names (`TX:PA9, RX:PA10` ...) | Fixes the pins in the build. The sketch needs no `setPins()`, and comes out smaller than with it (0.5-1 KB for Serial, 28-100 B for Wire) |
| Off | The peripheral is not used and nothing of it is linked |
| Software (I2C and SPI) | A software I2C / SPI (SoftWire, SoftSPI) on the default pins: small, but slow |

- `Serial`, `Serial1` ... name the enabled USARTs in number order. With USART1 Off, `Serial` is USART2. `Wire` and `SPI` work the same way.
- Pins marked `[debug/strap pin]` are used by the upload wires or by the boot settings.
- A peripheral you do not use costs nothing as long as you use none of its kind. Once you use one, the others left on Auto keep their pin tables (about 200-300 B of flash per kind). Set them to Off to save that.

Choosing pins is explained in [pins and peripherals](pins-and-peripherals.md).

### Reset Pin (`resetpin`)

Whether the reset pin resets the chip or is an ordinary GPIO, on the series where the chip's option bytes decide it: V00x, M007, X033 / X035, M030 and X305 / X315.

- `keep` (default) does nothing. From the factory it is the reset pin on V002-V006 and a GPIO on the others.
- `reset` and `gpio` compare the chip's setting at boot, and rewrite it once and reset if it differs. The setting survives power-off; to go back, upload a sketch built with the other entry.

## Uploading

### Erase All Flash Before Sketch Upload (`erase`)

- **Disabled (default):** only the sketch's own area is rewritten. Data saved with `CH32RV_FLASH_STORE` or Preferences stays.
- **Enabled:** the whole flash is erased first, saved data included. H41x's DFU and the HID bootloaders cannot do this, and the upload is refused.

### Remove Read Protection Before Sketch Upload (`unprotect`)

- **Disabled (default):** a read-protected chip is not written; the upload stops with `error[target-protected]`.
- **Enabled:** protection is removed first if it is on. **Removing it erases all of the flash.** If it is off, nothing happens.

Some boards are shipped protected. If the first upload stops with this error, choose Enabled ([troubleshooting](troubleshooting.md)).

### Remote Update (`update`)

How a running sketch replaces itself with a new one received over the network or USB. V20x, V30x, V4x7 and H41x have it.

| Entry | Space for the sketch | Power lost half way | The previous sketch |
|---|---|---|---|
| Off (default) | The whole flash; an update must fit in what the sketch leaves free | The sketch is left half written and must be uploaded again | Not kept |
| On | Up to the limit in the entry's name (the received image and the previous sketch need room too) | The next boot carries on | Kept: if the new sketch fails to start, the old one comes back |

Leave it Off for a sketch that takes no updates. For a device you cannot easily reach, choose On. [Using the network](networking.md) and [Update](../../libraries/Update/README.md) show how to use it.

## Finding faults

### Core Debug Level (`debuglevel`)

Has the core and the bundled libraries print to `Serial` why something failed. None, the default, adds nothing. Error and above add about 2.6-2.8 KB. See [Logging](logging.md).

### Stack Check (`stackcheck`)

With `on`, the chip resets when the stack reaches the bottom of its reservation. At the next boot `CH32RV.getResetReason()` returns `CH32RVResetReason::Panic`, so you know it was the stack. `CH32RV.getMinFreeStack()` also works then. It takes about 80 B of flash and 4 B of RAM.

### Watchdog Auto Start (`wdtautostart`)

Whether the watchdog (IWDG) runs from power-on. The setting stays in the chip's option bytes.

- `keep` (default) leaves the chip's setting alone. From the factory, the watchdog starts when the sketch calls `CH32RV.wdtEnable()`.
- A sketch built with `on` must set the period with `CH32RV.wdtEnable()` early in `setup()` and call `CH32RV.wdtFeed()` in `loop()`. Otherwise the chip keeps resetting after a short period (about 128 ms on V003).
- To go back, upload a sketch built with `off`.

M030 has no such watchdog.

## Only on CH32H415 / H416 / H417

### CPU Core (`core`)

The core that runs the sketch.

- **V5F (default):** 400 MHz. The other core (V3F, 100 MHz) runs as a second one when the sketch has `setup1()` and `loop1()`.
- **V3F:** 100 MHz. V5F stays asleep.

Peripherals and timers run at 100 MHz (`CH32RV_HCLK_HZ`) either way. See [Using both cores of CH32H41x](dual-core.md).

### V5F Branch Erratum (`v5ferratum`)

V5F has an erratum: with some instruction layouts it jumps to a wrong address. This menu chooses how to avoid it.

| Entry | What it does |
|---|---|
| `noc` (default) | Builds without compressed instructions. Code is about 30 % larger and runs about 5 % slower |
| `nlpoff` | Keeps compressed instructions and turns one of the chip's branch predictors off. About 21 % slower |
| `none` | Avoids nothing. There is no telling which sketch will hit the erratum, so do not choose it normally |

### VIO18 Supply (`vio18`)

The supply voltage (VIO18) of the high-speed pins. The default, `strap`, keeps the voltage set by the board's wiring of the XO pin.

**A signal above this voltage damages the chip.** On the evaluation board it is 1.2 V at boot, so set this menu to 3.3 V before you connect 3.3 V parts to those pins. On a board that feeds 1.8 V parts from VIO18, do not raise it. The pins concerned are listed in [support and limits by series](../reference/support-status.md#the-supply-of-the-high-speed-pins-vio18).

## Only on one product board

### App Start (`appstart`, WeAct Logic Analyzer V2)

Where the sketch goes. This board comes with firmware of its own, and uploads go through its bootloader (IAP).

- **Slot 2 (default):** the user's slot. The logic analyzer and the USB-serial firmware stay.
- **Slot 0, Slot 1:** overwrite the factory logic analyzer and the USB-serial firmware respectively.
- **0x08000000:** overwrites the factory bootloader too. Do not choose it on this board.
