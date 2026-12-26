# AdcWatchdog

[日本語](README.ja.md)

Has the ADC itself watch whether a voltage leaves a range. The hardware compares every conversion with the two limits and sets a flag, so the sketch does not have to keep reading values and still does not miss a voltage that was outside for a moment only.

## Operation

As shipped (`SELF_TEST 1`), the pin's own pull-up and pull-down make the voltage. No wiring is needed (connect nothing to `INPUT_PIN`). It prints a line a second. The number is a recent ADC value; its top is 4095 on the 12-bit series and 1023 on V003.

```
OUTSIDE the range, now 4093
inside the range, now 2
OUTSIDE the range, now 4093
```

To watch an outside voltage, set `SELF_TEST 0`, put a voltage between 0 V and the supply on `INPUT_PIN` (default `A0`) and share GND. `LOW_PERCENT` and `HIGH_PERCENT` are the range, in percent of the supply voltage.

## API and changes

- `setWatchdog(low, high)` takes the converter's own numbers (`analogReadResolution()` does not apply; `CH32RV_ADC_BITS` bits). To watch only the low side or only the high side, set the other to 0 or to the largest value.
- When several pins are captured together, the third argument chooses the pin to watch; without it all of them are watched.
- `watchdogTripped()` reads the flag and clears it. No interrupt is used: the flag is still there when `loop()` was late with other work. `clearWatchdog()` stops the watch.
- The higher `RATE` is, the shorter a change it catches. The rate a chip can reach depends on the series; `sampleRate()` tells the real one.
- To use every captured value, see [AdcStreamStats](../AdcStreamStats/README.md); to compare two pins' voltages faster than an ADC does, [CH32RVComparator](../../../CH32RVComparator/README.md).

## Before running

Output is hardware `Serial` at 115200 baud, 8N1: connect adapter RX to board TX, adapter TX to board RX, and common GND. The generated `sketch.yaml` supplies build profiles. See [build rules](../../../../docs/dev/examples-build-rules.md) and [upload routes](../../../../docs/guide/upload-routes.md).
