# Pins and peripherals

[日本語](pins-and-peripherals.ja.md)

How to name a pin, and the essentials of digital and analog I/O, PWM, interrupts, serial, I2C and SPI. Everything is written the Arduino way;
this page is mostly about what is different on a CH32.

## Naming a pin

Write a pin by the name the datasheet gives it: `PA0`, `PC13`, `PD4`.

```cpp
const int LED = PC13;
const int BUTTON = PA0;
```

- **Do not write a number.** The 13 of `digitalWrite(13, HIGH)` is no pin at all on the Generic boards. Only on a product board with numbers printed on it (UIAPduino, XIAO and so on) can you use that number, or a name such as `D0`.
- There are other names too: `A0`, `A1`… for the analog inputs, `SDA` / `SCL`, `SCK` / `MISO` / `MOSI` / `SS`, and `PIN_SERIAL_TX` / `PIN_SERIAL_RX` for what others call `TX` / `RX`.
- A pin name that the part you chose does not have is a build error.
- `LED_BUILTIN` exists on product boards only.

If you do not know which pins the chip has, upload the example [PinCapabilities](../../libraries/CH32RV/examples/02.GPIO/PinCapabilities/README.md): it prints the pins and what each of them can do.

### Pins to check before use

| Pin | Why |
|---|---|
| The debug pins (PD1 on V00x, PA13 / PA14 on most series, PC18 / PC19 on X03x, PB8 / PB9 on H41x) | The upload wires. Every reset gives them back to debugging. To use them, call [`CH32RV.releaseDebugPins()`](../../libraries/CH32RV/README.md#the-debug-pads-releasedebugpins); from then until the next reset a probe cannot connect |
| The pin shared with reset (PD7 on V002 to V006) | Which of the two it is from the factory differs by chip; the [Reset Pin](board-menus.md#reset-pin-resetpin) menu changes it. As GPIO there is no way left to reset the chip from outside |
| The USB pins | They belong to USB in a sketch that uses it |
| The crystal pins | Not usable as GPIO on a board with a crystal |
| H41x's high-speed pins | They run at 1.2 V after power-up. Do not connect 3.3 V to them ([the supply of the high-speed pins](../reference/support-status.md#the-supply-of-the-high-speed-pins-vio18)) |

Signals must be at the chip's supply voltage. V00x / M007, V103 and X03x can also run from 5 V. Before connecting a 5 V signal to any other series, look in the datasheet's pin table whether that pin tolerates 5 V (FT).

## Digital I/O

```cpp
pinMode(BUTTON, INPUT_PULLUP);
pinMode(LED, OUTPUT);
digitalWrite(LED, digitalRead(BUTTON));
```

- `INPUT`, `INPUT_PULLUP`, `INPUT_PULLDOWN`, `OUTPUT` and `OUTPUT_OPENDRAIN` (`OUTPUT_OPEN_DRAIN` is the same) are available.
- `digitalRead()` reads the present level of an output too.
- With a constant pin, `digitalWrite()` compiles to a few instructions.
- `CH32RV.setPinSpeed()` slows an output's edges down to reduce noise.

Drive anything that needs more current than the pin allows, such as a bright LED or a buzzer, through a transistor.

## Interrupts

```cpp
volatile bool pressed;
void onPress() { pressed = true; }

attachInterrupt(digitalPinToInterrupt(BUTTON), onPress, FALLING);
```

- Any pin will do, but **only one pin of the same number at a time**: `PA3` and `PB3` share a line, and only the one attached last works.
- Do no more than set a flag in the interrupt ([How to structure a sketch](sketch-guide.md#2-interrupts-only-signal)).

## Analog input

```cpp
int raw = analogRead(A1);              // the converter's value
uint32_t mv = analogReadMilliVolts(A1); // mV
```

- Values are 12 bits (0 to 4095). **V003 alone has 10 bits (0 to 1023).** `analogReadResolution(10)` and the like give the same range everywhere.
- The reference is the supply voltage and cannot be changed. `analogReadMilliVolts()` measures the supply just before it reads and converts to mV, so it is right at supplies other than 3.3 V too, to within a few percent. M030 alone assumes 3.3 V.
- Never put anything outside 0 V to the supply voltage on the pin.
- Which pin an analog number is differs by chip. On most series `A0` to `A7` are `PA0` to `PA7`, `A8` is `PB0` and `A9` is `PB1`. On V003, `A0` onwards are PA2, PA1, PC4, PD2, PD3, PD5, PD6, PD4.

For fast continuous sampling use [CH32RVAdcStream](../../libraries/CH32RVAdcStream/README.md), for samples at set instants the same library's `CH32RVAdcInjected` (example [AdcTimedRounds](../../libraries/CH32RVAdcStream/examples/AdcTimedRounds/README.md)), for the chip's temperature `analogReadTemp()`, and to detect a touched pin `touchRead()`.

## PWM (`analogWrite()`)

```cpp
analogWrite(LED, 64);                  // 0 to 255
analogWriteFrequency(LED, 20000);      // change to 20 kHz
```

- The default is 1 kHz and 8 bits (0 to 255). `analogWriteResolution()` changes the width.
- `analogWriteFrequency()` applies to every PWM pin.
- Only pins with a timer output can do it. On any other pin `analogWrite()` just sets it low for 0 and high for anything above.
- On the series with a DAC (V30x, V4x7, H41x), `analogWrite(CH32RV_DAC1_PIN, value)` puts out a real voltage.
- For slow PWM on a pin without a timer output there is [SoftPWM](../../libraries/SoftPWM/README.md).

### Sharing the timers

`tone()` and `Servo` each use one timer. On the series with few timers (V00x, M007, X03x, M030) that timer is shared with PWM, so `analogWrite()` stops on some pins while a tone sounds or a servo runs. Which pins those are is written in the series' `variants/<series>/pins_arduino.h`.

Timers you ask for yourself with `timerBegin()` and the like are also taken from the free ones.

## Serial (UART)

```cpp
Serial.begin(115200);
Serial1.setPins(PA3, PA2);             // RX, then TX (as on ESP32)
Serial1.begin(9600);
```

- `Serial` is the first UART. USB serial is a separate object, `SerialUSB` ([Using USB](usb.md)).
- The second and later ones are `Serial1`, `Serial2`… How many there are depends on the chip.
- **The pins are chosen from fixed sets.** The chip's circuit decides which sets of pins each UART can come out on. Given pins that are not a set, `setPins()` returns `false` and changes nothing, so check the return value. The sets are in the datasheet's "remap" or "alternate function" table, and in the menus such as Tools > USART1.
- To use any pins at all, there is [SoftwareSerial](../../libraries/SoftwareSerial/README.md).
- The receive buffer is 64 bytes. Make it larger with `setRxBufferSize()` before `begin()` and reception goes through DMA, so nothing is lost at high speeds either.
- RS485, single-wire and flow control modes are available as well ([Guide to the examples](examples.md)).

## I2C (Wire)

```cpp
#include <Wire.h>
Wire.begin(PB7, PB6);                  // SDA, then SCL (as on ESP32)
```

- Without pins it uses the default ones (table below).
- **SDA and SCL need pull-ups of about 4.7 kΩ.** Without them every transfer times out. Module boards often have them; check yours.
- As with UARTs, the pins come from fixed sets. `SoftWire bus(PA1, PA2);` works on any pins. It has the same type as `Wire`, so you can pass `&bus` to a library.
- Start with the example [I2CScanner](../../libraries/Wire/examples/I2CScanner/README.md) and see whether the device's address shows up.

## SPI

```cpp
#include <SPI.h>
SPI.begin(PA5, PA6, PA7);              // SCK, MISO, MOSI (as on ESP32)
SPI.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));
```

- Drive the chip select with an ordinary `digitalWrite()`.
- `SoftSPI` works on any pins.
- `transferAsync()` for large transfers in the background, and what suits displays, are in [SPI](../../libraries/SPI/README.md).

## The default pins

These are the pins used when you give none to `begin()`, on the Generic boards with `ANY` chosen; a part with few pins can differ. Ask the chip for the exact value with, for example, `Serial.println(SDA)`.

| Series | Serial TX / RX | Wire SDA / SCL | SPI SCK / MISO / MOSI |
|---|---|---|---|
| V002 to V006 | PD5 / PD6 | PC1 / PC2 | PC5 / PC7 / PC6 |
| V007 | PD5 / PD6 | PC1 / PC2 | PB1 / PB2 / PC0 |
| M007 | PD5 / PD6 | PC1 / PC2 | PD4 / PD5 / PD6 |
| V103, V203, V208, V30x, V317, V4x7, L103 | PA9 / PA10 | PB7 / PB6 | PA5 / PA6 / PA7 |
| M103 | PB6 / PB7 | PB7 / PB6 | PA5 / PA6 / PA7 |
| V205 | PB6 / PB7 | PB9 / PB8 | PB3 / PB4 / PB5 |
| X033 | PA10 / PA11 | PA11 / PA10 | PA5 / PA6 / PA7 |
| X035 | PB10 / PB11 | C8T6 and R8T6: PA11 / PA10. Others: PC17 / PC16 | PA5 / PA6 / PA7 |
| X305 / X315 | PD4 / PD5 | PD5 / PD4 | PA5 / PD3 / PA6 |
| M030 | PC1 / PC2 | PB2 / PB3 | PA1 / PC4 / PC3 |
| H415 | PB14 / PB15 | PB7 / PB6 | PF5 / PF3 / PA7 |
| H416 | PB6 / PB7 | PB7 / PB6 | PB3 / PB4 / PB5 |
| H417 | PB14 / PB15 | PB11 / PB10 | PF5 / PF3 / PD7 |

**On some series the defaults overlap:** Serial and SPI on M007; Serial and Wire on M103, X033, X305 / X315 and H416; USB and Wire on X035 (PC16 / PC17). To use both, move one of them to other pins with `begin()` or `setPins()`.

## When there are not enough pins, or they do not fit together

1. Move a peripheral to another set (`setPins()`, or the [USARTn / I2Cn / SPIn menus](board-menus.md#usartn--i2cn--spin-pin_usart1-and-so-on)).
2. Use a software implementation (SoftWire, SoftSPI, SoftwareSerial, SoftPWM). They work on any pins, but are slower and use the CPU.
3. Take a part with more pins ([Choosing a chip](choosing-a-chip.md)).
