# AdcFourTogether

[日本語](README.ja.md)

Converts four pins at the same instant on the four ADCs of CH32X305 / X315. With `DELAY` at 4 the four take one signal a quarter of a conversion apart instead: four times one ADC's rate.

## What you need and the wiring

- `DELAY = 0`: the four voltages to measure (0 V to the supply) on PA2 (ADC1), PB6 (ADC2), PA8 (ADC3) and PA0 (ADC4).
- `DELAY = 4`: one signal on all four. This is the fastest step, so give it a source of low impedance.

A UART monitor at 115200 baud 8N1 on `RX` / `TX`.

## What happens

1. At start: `ADC_FOUR begin=1 rate=... each` (the conversions per second of one ADC: about 3,730,000 at a CPU Clock of 240 MHz).
2. Each second, eight lines from `ADC_FOUR 0: a b c d`. A line holds the four ADCs' samples of one number: of one instant with `DELAY = 0`, in time order from left to right and on to the next line with `DELAY = 4`.

## Settings and limits

- Change the pins in `PINS`, one of each ADC. The datasheet's ADCn_INx column says which ADC a pin is on, and so does `CH32RV_PIN_TO_ADC_INSTANCE(pin)`.
- `DELAY` counts ADC clocks. A conversion at the fastest step takes 16, so 4 spaces the four evenly.
- ADC2 shares its DMA channel with USART4, ADC3 and ADC4 theirs with SPI3 (I2S): `begin()` is false when one of those has it.

## Related

- [CH32RVAdcStream API](../../README.md)

[AdcFourTogether.ino](AdcFourTogether.ino)
