# CH32RVLogicOutput

[日本語](README.ja.md)

Patterns out on the pins of one GPIO port by DMA: one sample per timer update, written to the port's set / reset
register (BSHR). The output side of [CH32RVLogicCapture](../CH32RVLogicCapture/README.md), on the same timer and DMA
channel (one of the two at a time). Every family.

```cpp
#include <CH32RVLogicOutput.h>

CH32RVLogicOutput out;
static uint32_t buf[64];
out.begin(CH32RVLogicPort::C, 100000, 0x00FF);   // port, samples per second, the pins it drives (bit n = PCn)
for (int i = 0; i < 64; i++) buf[i] = out.sample(i);
out.play(buf, 64);                     // once; busy() / wait()
out.startContinuous(buf, 64);          // round and round; refill what went out with writeBuffer()
uint32_t rate = out.playBurst(buf, 64);   // once, as fast as the DMA goes
```

## API

| Function | What it does |
|---|---|
| `begin(port, sampleRate, pins)` / `end()` | Makes `pins` (bit n = Pxn) push-pull outputs and takes the timer and the DMA channel. The rate goes up to `maxRate()` (F_CPU / 11), rounded to what the timer reaches (`sampleRate()`). False when the port or a pin does not exist, or the timer, the channel or its interrupt is held by someone else |
| `sample(value)` | The word that puts the value (bit n = Pxn) on the pins; bits outside `pins` are ignored |
| `play(samples, count)` / `busy()` / `wait()` | Once, at the timer's pace (1-65535 samples); returns at once. The pins keep the last sample |
| `startContinuous(buffer, count)` / `writeBuffer()` | Round and round (even, 2-65534). `writeBuffer()` hands over the half that has just gone out (count / 2 words), to refill before the DMA comes back to it, or nullptr |
| `underruns()` / `halvesSent()` | Halves that went out again before they were refilled (the old samples once more), halves sent |
| `playBurst(samples, count)` | Once, at the DMA's own speed with no timer, interrupts off while it runs; returns the rate it ran at (samples a second), 0 on failure |
| `stop()` / `timer()` | Stops (the pins keep what was out), the timer it paces with |

- A sample is a BSHR word, so only the pins given to `begin()` move: another output on the port, a pull on an input, a
  peripheral's pin stay as they are (unlike writing the port's output register whole). 4 bytes a sample.
- The timer and the DMA channel are CH32RVLogicCapture's (the core's `internal/ch32rv_logic_dma.h`).

| Family | Timer | DMA |
|---|---|---|
| CH32H415-H417 | TIM6 | DMA2 channel 8 (DMAMUX request 122) |
| CH32V303 / V305 / V307 / V317, V407 / V467 | TIM6 | DMA2 channel 3 |
| CH32V103, V203 / V208, V205, L103 / M103, X305 / X315 | TIM4 | DMA1 channel 7 |
| CH32V002-V007, M007, V003, X033 / X035 | TIM2 | DMA1 channel 2 |
| CH32M030 | TIM3 | DMA1 channel 3 |

- The timer is borrowed through the core's timer manager (`CH32RVTimer.h`): on the small parts, whose TIM2 also drives
  PWM and `tone()`, `begin()` fails while they hold it.
- The channel's interrupt is attached at run time (`ch32rv_irq_attach()`): in a sketch that links CH32RVLogicCapture,
  whose handler owns it, `begin()` fails.
- Keep the buffer in RAM (globals and statics).

## Speed (the bench's logicout case, 2026-12-04)

The samples the DMA moved (from its half count) over 200 ms.

| Board | Ceiling (`maxRate()`) | Moved | `playBurst()` |
|---|---|---|---|
| CH32V003F4P6 (48 MHz) | 4.36 MS/s | 4.34 MS/s | about 5.3 MS/s |
| CH32V006K8U6 | 4.36 MS/s | 4.35 MS/s | about 4.9 MS/s |
| CH32X035C8T6 | 4.36 MS/s | 4.36 MS/s | about 4.9 MS/s |
| CH32V203C8T6 | 9.0 MS/s | 8.98 MS/s | about 12.8 MS/s |
| CH32H417 | 9.09 MS/s | 9.09 MS/s | about 12.8 MS/s |

`playBurst()`'s figure is 64 samples timed by `micros()`: a rough one. When refilling fast, check that the CPU keeps
up (V003 at 10 kS/s with 32-sample halves: no half late).

## Test

`tests/instrumented/logicout`: a 10 kS/s counter on four pins of a port, captured by the probe; WireSkein judges each
line's frequency (10000 / 2^(k+1) Hz) and duty - round and round, with refilled halves, and stopped (low). The speeds
above are counted there too.

## Examples

| Example | What it shows |
|---|---|
| [LogicOutputCounter](examples/LogicOutputCounter/README.md) | A 4-bit counter on PC0-PC3, each half refilled as it goes out |
