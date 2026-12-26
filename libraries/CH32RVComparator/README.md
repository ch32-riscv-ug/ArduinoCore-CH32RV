# CH32RVComparator

[日本語](README.ja.md)

The chip's built-in comparators (CMP), their inputs and output chosen by pin.

```cpp
#include <CH32RVComparator.h>

CH32RVComparator cmp(1);                // CMP1

void onEdge() { /* the output changed */ }

void setup() {
  cmp.setHysteresis(25);                // mV: the nearest level the chip has, 0 off
  cmp.begin(PA2, PB1, PB12);            // +, -, output: that comparator's pads (the variant's CH32RV_CMP_PADS)
  attachInterrupt(digitalPinToInterrupt(PB12), onEdge, CHANGE);
}

void loop() {
  int above = cmp.read();               // 1: + above -
}
```

- `read()` takes the comparator's status bit where there is one (H41x), else the output pad's level: -1 with
  neither (no output pad, `outPin` -1).
- The output's edges come from `attachInterrupt()` on the output pad.
- Input pads stay as the sketch set them (an analog input, or a GPIO driving them); the output pad becomes the
  comparator's and goes back to an input at `end()`. `isBegun()` is true from `begin()` to `end()`.
- Inner inputs: `CH32RVComparator::OPA_OUTPUT` as + (V205: the op-amp of the same number; H41x: OPA1),
  `CH32RVComparator::REFERENCE` as - (H41x: 1/4, 2/4 or 3/4 of the supply, `setReference(quarters)`, 2/4 by
  default).

## Families

| Series | CMPs | Pads (+ / - / output) | Hysteresis |
|---|---|---|---|
| V007 / M007 | 1 | PC5, PB3, PD2 / PC2, PD5, PA6 / PC0 | 24 mV |
| V205 | 2 | CMP1: PA2, PB2 / PB1, PB3 / PB12; CMP2: PB8, PA8 / PA9, PB11 / PA12 | 12.5, 25, 50 mV |
| L103 / M103 | 3 | CMP1: PA2, PB2 / PB1, PB3 / PB0, PB10; CMP2: PB8, PB6 / PB3, PB7 / PB5, PB11; CMP3: PB5, PB10 / PB3, PB11 / PB4, PB12 | 15 mV |
| X035 / X033 | 3 | CMP1: PC19, PA0 / PC3, PA23 / PA1; CMP2: PA12, PA11 / PA22, PC3 / PB2; CMP3: PA13, PA14 / PA2, PC3 / PB3 | on (no value in the manual) |
| H41x | 1 | PB0, PB2 / PB1, PC4, PA5 (DAC2) / PA6, PA8, PB12, PC5, PE6, PE12, PE15 | 10, 20, 30 mV |

The pads and their selection values come from device-data's opa_cmp_selects.csv (the reference manuals, measured where they disagree).
M030's comparators (the motor stage's) are not covered; V205's 4-bit DAC as - is not supported.

## Output into a timer

`setOutputTarget(timer, channel)` sends the output into a timer instead of the output pad: the timer's input
capture on that channel sees the result (set the channel up for capture as for a pad), or with
`CH32RVComparator::BREAK` as the channel the timer's break input (its outputs turn off when + rises above -, as
the timer's break settings say). `setOutputTarget(0, 0)` goes back to `begin()`'s pad. It may come before
`begin()` or after it; false for a timer the chip does not wire to that comparator.

```cpp
cmp.setOutputTarget(2, 4);                       // TIM2's channel 4
cmp.setOutputTarget(1, CH32RVComparator::BREAK); // TIM1's break input
cmp.setOutputTarget(CH32RVComparator::LPTIM1, 1);
```

| Series | Where the output can go |
|---|---|
| V007 / M007 | TIM1 CH4, TIM2 CH4 |
| V205 | CMP1: TIM1 CH4, TIM2 CH4, TIM4 CH4; CMP2: TIM3 CH4, TIM2 CH3, TIM1 CH3 |
| L103 / M103 | CMPn: TIM2 CHn |
| X035 / X033 | CMPn: TIM2 CHn |
| H41x | TIM1 / TIM8 break; CH4 of TIM1, 2, 3, 4, 5, 8, 9, 10, 11, 12; LPTIM1 / LPTIM2 CH1 |

## Wake-up

`setWakeupEdge(RISING)` (or `FALLING`, `CHANGE`; 0 to stop) makes the output's edge end `CH32RV.lightSleep()` /
`deepSleep()`: the comparators' EXTI line joins the wake sources, and `CH32RV.getWakeupCause()` says
`CH32RVWakeupCause::ExtiLine`. A callback on the line (`CH32RV.attachExtiLine(CH32RV_EXTI_COMP_WAKEUP, cb)`) is
kept and runs on each edge, awake or not.

```cpp
cmp.begin(PA2, PB1);
cmp.setWakeupEdge(RISING);
CH32RV.lightSleep();                    // until + rises above -
```

- V205: one comparator wakes at a time, the last one given an edge.
- L103 / M103: one edge for all three, the last one given.
- V007 / M007, X035 / X033, H41x: false (no wake-up line for the comparators).

## Examples

- [ComparatorEdges](examples/ComparatorEdges/README.md): compares two voltages and counts the crossings by interrupt.
