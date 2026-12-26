# AdcTimedRounds

[日本語](README.ja.md)

Converts two pins, one right after the other, a thousand times a second on a timer's tick. The sketch keeps calling `analogRead()` on a third pin all the while, and the rounds still come at the timer's rate. This is the ADC's injected group: a round goes ahead of the ordinary conversions. Use it for samples that must be taken at a set instant, such as a motor's currents or a control loop's input.

## Operation

As shipped (`SELF_TEST 1`), the pins' own pull-up (`A0`) and pull-down (`A1`) make the voltages. No wiring is needed (connect nothing to the two pins). It prints a line a second: the rounds in that second, the two pins' averages, and how often the sketch called `analogRead()` meanwhile. The top of the values is 4095 on the 12-bit series and 1023 on V003.

```
1000 rounds, averages 4088 9, analogRead() 129978 times meanwhile
1000 rounds, averages 4089 9, analogRead() 129978 times meanwhile
```

For outside voltages, set `SELF_TEST 0`, put voltages between 0 V and the supply on the pins in `PINS` and share GND.

## API and changes

- `begin(pins, count)` takes up to four pins. They are converted in that order.
- `startTimer(rate)` picks a free timer that can start the group on this chip. It returns false when none is free; `rate()` tells the real rate.
- The function given to `onRound()` runs in the ADC's interrupt after every round. Keep it short, and take over what it adds up with interrupts off, as `loop()` does here.
- For one round at a moment the sketch chooses, call `convert(values)` instead of `startTimer()`.
- To capture without a break and leave storing to DMA, see [AdcStreamStats](../AdcStreamStats/README.md). The whole API is in the [library's README](../../README.md#injected-group-ch32rvadcinjected).

## Before running

Output is hardware `Serial` at 115200 baud, 8N1: connect adapter RX to board TX, adapter TX to board RX, and common GND. The generated `sketch.yaml` supplies build profiles. See [build rules](../../../../docs/dev/examples-build-rules.md) and [upload routes](../../../../docs/guide/upload-routes.md).
