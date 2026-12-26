# ClockOutput

[日本語](README.ja.md)

Puts one of the chip's clocks on a pin with `CH32RV.setClockOutput()`: to measure how far the oscillator is off, or to clock another chip. It is on for five seconds and off for one.

## Wiring

The pin is `CH32RV_MCO_PIN`, set by the chip: `PC4` on V00x / M007, `PA8` on V103, V20x, V30x, V317, V407 / V467, L103 and M030, `PB9` on X035, `PA15` on X305 / X315 and `PB0` on H41x. X033 and M103 have none, and some packages do not bring the pin out. Connect a frequency counter, an oscilloscope or a logic analyzer to it, and share GND.

## Operation

The UART monitor shows `clock on` and `clock off` in turn. The pin carries the internal oscillator (HSI) while it is on. Its nominal frequency is 24 MHz on V00x / M007, 48 MHz on X035, 25 MHz on H41x, 20 MHz on V407 / V467 and X305 / X315, and 8 MHz on the others.

## API and changes

- `SOURCE` can be any of the variant's `CH32RV_MCO_...` names. `CH32RV_MCO_HSI` and `CH32RV_MCO_SYSCLK` are there on every series that has the output. The others, such as `CH32RV_MCO_HSE` and `CH32RV_MCO_PLL`, depend on the series, and `CH32RV_MCO_SOURCES` lists them all.
- The source has to be running. `CH32RV_MCO_HSE` gives a clock only when the CPU Clock menu uses a crystal.
- The output has no divider. On most series a pin cannot follow a SYSCLK above about 50 MHz; choose a slower CPU Clock to look at it.
- `setClockOutput(0)` stops the clock and makes the pin an input again.
- For a frequency of your own choice, use `analogWriteFrequency()` and `analogWrite()`, or [PulseMeasure](../../../../CH32RVTimerInput/examples/PulseMeasure/README.md) to measure one.

## Before running

Output is hardware `Serial` at 115200 baud, 8N1: connect adapter RX to board TX, adapter TX to board RX, and common GND. The generated `sketch.yaml` supplies build profiles. See [build rules](../../../../../docs/dev/examples-build-rules.md) and [upload routes](../../../../../docs/guide/upload-routes.md).
