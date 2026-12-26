# ComparatorEdges

[日本語](README.ja.md)

Compare two voltages with the chip's comparator, and count by interrupt how often the higher one changes. The moment of a crossing is caught without reading the ADC over and over. For CH32V007 / M007, V205, L103 / M103, X033 / X035 and H415 / H416 / H417.

## Operation

As shipped (`SELF_TEST 1`) the sketch drives the two inputs high and low itself: no wiring. Every half second it prints:

```
+ is higher, crossings 1
- is higher, crossings 2
+ is higher, crossings 3
```

To compare outside voltages set `SELF_TEST 0`, feed the voltage to `PLUS_PIN` and a reference (the supply divided by two resistors, for example) to `MINUS_PIN`, with common GND. Keep both between 0 V and the supply. The output pin (`OUT_PIN`) carries the result as high / low, so it can drive an LED or another circuit.

| Series | `PLUS_PIN` | `MINUS_PIN` | `OUT_PIN` |
|---|---|---|---|
| X033 / X035 | PA0 | PC3 | PA1 |
| V205 | PA2 | PB1 | PB12 |
| L103 / M103 | PA2 | PB1 | PB0 |
| V007 / M007 | PC5 | PC2 | PC0 |
| H415 / H416 / H417 | PB0 | PB1 | PB12 |

## API and adaptation

- Each comparator has its own pins; the other combinations are in the [library README](../../README.md)'s table. `begin()` is false when the part does not have the pins, or they belong to another comparator.
- `setHysteresis(25)` keeps the output from chattering while the two voltages are close. The chip takes the nearest step it has. If the count still runs up, add a capacitor to the input.
- Only count or set a flag in the interrupt.
- Waking a sleeping chip on a crossing (`setWakeupEdge()`) and sending the result to a timer (`setOutputTarget()`) are in the library README too.

## Before running

Output is hardware `Serial` at 115200 baud, 8N1: connect adapter RX to board TX, adapter TX to board RX, and common GND. The generated `sketch.yaml` supplies build profiles. See [build rules](../../../../docs/dev/examples-build-rules.md) and [upload routes](../../../../docs/guide/upload-routes.md).
