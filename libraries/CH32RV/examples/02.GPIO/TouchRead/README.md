# TouchRead

[日本語](README.ja.md)

Read a touch pad with `touchRead()` and say when a finger is on it: a button with no parts. The name and meaning are arduino-esp32's `touchRead()`: the raw count.

## What you need and wiring

A metal pad or a short wire on `PAD` (`A0` by default). It works with nothing attached too, with the finger on the pin itself. A UART monitor.

## Operation and expected result

Keep fingers off for the first half second: that is the untouched value. Then a touch prints `touched` and letting go `released`.

- TouchKey (the ADC's TKey) measures on V006, V007 / M007, X033 / X035, V20x and V30x.
- V002-V005 have no TouchKey (CH32V003, the UIAPduino included): the pin's input pull is flipped and the ADC takes the pad partway along its charge and its discharge. A touch raises the count (checked with a finger on a UIAPduino).
- Elsewhere `touchRead()` returns 0 and the sketch prints `No TouchKey on this series or this pin`.
- Whether a touch raises or lowers the TouchKey count has not been checked yet, so the sketch only looks at how far it moved.

## API and flow

- `touchRead(pin)`: the touch count of an analog pin. With TouchKey, 0 to 4095, set up so that an unconnected pin reads around mid-scale. On V002-V005, 0 to 16 times the ADC's full scale (16368 on V003, 65520 on V002 / V004 / V005), higher with a finger.
- `touchSetCycles(measure, sleep)`: with TouchKey the charging time, in ADC clocks; on V002-V005 the samples each way (16 by default, up to 1024: more is steadier and slower). 0 is the default. `sleep` is ESP32's and unused here.
- One measurement borrows ADC1 briefly and waits for it, as `analogRead()` does (0.2-0.5 ms on V003).
- On V002-V005 the pin is driven for moments while it is measured (high and low in turn): keep a driven signal off a touch pin. It is left an analog input afterwards.

## Adapting it

- A bigger pad moves the count further: raise `THRESHOLD`. If the count sticks at 4095, shorten the charging time with `touchSetCycles()`. If it sticks at 0, lengthen it.
- If supply or noise drifts the count slowly, let `baseline` follow it while nothing is touched.

## Related

- [Sketch](TouchRead.ino)
- [Basic examples: setup and list](../../README.md)
