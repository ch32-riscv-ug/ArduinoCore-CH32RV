# LogicOutputCounter

[日本語](README.ja.md)

A 4-bit counter on PC0-PC3, sent by DMA at a timer's pace: PC0 is a square at half the sample rate (1 kS/s), 500 Hz,
PC1 250 Hz, PC2 125 Hz, PC3 62.5 Hz. The 64-sample buffer goes round and round and `loop()` refills each half with the
next values as it goes out, so the counter never breaks.

## What you need and wiring

A board with PC0-PC3. Watch them with a logic analyzer or an oscilloscope (with LEDs, lower `RATE` to 4 or so to
follow them by eye). The serial monitor at 115200 baud.

## Operation and expected result

- At start it prints `rate 1000`, and PC0-PC3 carry the squares above.
- Every second, `halves <halves sent>, late <late ones>`: a half is 32 samples, so about 31 a second. `late` counts
  halves sent again before they were refilled, and should stay 0.

## API and flow

- `begin(CH32RVLogicPort::C, RATE, 0x000F)` makes PC0-PC3 outputs and takes the timer and the DMA channel.
- `sample(value)` turns a value into a word for the port's set / reset register (BSHR): PC4 and up and the other ports
  do not move.
- `startContinuous(buffer, 64)` starts it; `writeBuffer()` hands over the half that has gone out.

## Adapting it

- For other pins change `PORT` and `PINS`; bits outside `PINS` are ignored.
- The faster it goes, the less time there is to refill (a 32-sample half lasts 3.2 ms at 10 kS/s). When a refill is
  late, `late` grows and the old samples go out once more. A fixed pattern can just go round without refilling.
- On the families that use TIM2 (V00x, X035 and others) it cannot run beside `analogWrite()` or `tone()`
  (`begin()` fails).

## Related

- [Sketch](LogicOutputCounter.ino)
- [CH32RVLogicOutput](../../README.md)
- [CH32RVLogicCapture](../../../CH32RVLogicCapture/README.md) (the capture side, on the same timer and DMA)
