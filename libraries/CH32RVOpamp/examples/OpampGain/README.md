# OpampGain

[日本語](README.ja.md)

Amplify a small voltage with the chip's op-amp, then read it with `analogRead()`. A few tens of mV from a shunt resistor or a sensor can be read finely without extra resistors or an op-amp IC. It runs on the series whose op-amp has the gain circuit (PGA): CH32V005 to V007 / M007, V205, V407 / V467, L103 / M103, X033 / X035 and H415 / H416 / H417. The op-amps of V003, V20x and V30x have no such circuit.

## Operation

As shipped (`SELF_TEST 1`) the sketch drives the input pin low and high itself: no wiring. It first prints the pins and the gain, then the output voltage every half second: near 0 mV with the input low, and stopped near the supply with it high.

```
Input PB0, output PA3, gain 4
input low, output 6 mV
input high, output 3290 mV
```

To amplify your own voltage set `SELF_TEST 0` and feed it to the input pin printed at start, with common GND. The sketch reads and prints both the input and the output, so comparing them shows the gain. The output cannot go above the supply: keep the input below the supply divided by the gain (0.8 V for a gain of 4 at 3.3 V).

## API and adaptation

- The pins are the first ones op-amp 1 can use that `analogRead()` can read and `Serial` does not use. To choose them yourself, take them from the [library README](../../README.md)'s table and put them in `plusPin` and `outPin`.
- `GAINS` sets the gain. Which gains there are depends on the series; `beginPga()` is false for one it does not have.
- When you choose the pins, make sure nothing drives the output pin: the op-amp puts a voltage on it.
- Near 0 V and near the supply the result is a little off.

## Before running

Output is hardware `Serial` at 115200 baud, 8N1: connect adapter RX to board TX, adapter TX to board RX, and common GND. The generated `sketch.yaml` supplies build profiles. See [build rules](../../../../docs/dev/examples-build-rules.md) and [upload routes](../../../../docs/guide/upload-routes.md).
