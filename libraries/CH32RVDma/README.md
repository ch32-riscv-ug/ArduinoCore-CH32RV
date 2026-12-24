# CH32RVDma

[日本語](README.ja.md)

Memory-to-memory copies and fills by a DMA channel: waiting for the end, or running in the background while the CPU
keeps working, with a callback when it ends. And a peripheral's own requests (a timer's update, a USART's receive
...) moving its register to or from a buffer in RAM, once or round and round. Every series.

```cpp
#include <CH32RVDma.h>
CH32RVDma dma;
dma.begin();                          // a free channel of its own
dma.copy(dst, src, n);                // waits until it is copied
dma.onDone(done);                     // done() after each background job (in the channel's interrupt)
dma.copyAsync(dst, src, n);           // returns at once; busy() / wait()
dma.fill(dst, 0, n);                  // n bytes of one value
```

## API

| Function | What it does |
|---|---|
| `begin()` / `end()` / `isAttached()` | Takes / gives back a channel: one nothing holds (`ch32rv_dma_claim()`) whose interrupt has no linked handler, searched from the last channel down (the first ones carry the peripherals' fixed requests: Serial's DMA buffers, CH32RVAdcStream, SD_MMC). false when there is none |
| `dma()` / `channel()` | The DMA block and channel taken (0 before) |
| `copy(dst, src, bytes)` / `fill(dst, value, bytes)` | Waits for the end. false, with nothing moved, before `begin()`, while a job runs, or for 0 bytes |
| `copyAsync(dst, src, bytes)` / `fillAsync(dst, value, bytes)` | Starts and returns; the CPU is free meanwhile |
| `onDone(cb)` | `cb()` in the channel's interrupt when a background job ends: a function, or a lambda with a small capture (`[&buf]` and the like; CH32RVCallback); `nullptr` for none. Not called by the waiting forms (`copy()` / `fill()`) |
| `busy()` / `wait()` / `abort()` | Whether a job runs; wait for it (it is driven from there with interrupts masked too); stop it (what it moved stays) |

### A peripheral's requests

```cpp
static uint16_t ring[64];
dma.beginRequest(CH32RV_TIM2_DMA_UP);           // the channel TIM2's update request reaches
CH32RV_REG16(tim2 + 0x0C) |= 1 << 8;            // UDE: the timer asks on each update (the sketch's to set)
dma.onHalf(firstHalfFull);                      // ring[0..31] is filled
dma.onDone(secondHalfFull);                     // ring[32..63]; it goes on at ring[0]
dma.startCircular(ring, &CH32RV_REG16(other + 0x24), 64, 2);   // a halfword each request
```

| Function | What it does |
|---|---|
| `beginRequest(line)` | Takes the channel a request reaches: a line the variant names, `CH32RV_<PERIPHERAL>_DMA_<REQUEST>` (`CH32RV_TIM2_DMA_UP`, `CH32RV_SPI1_DMA_RX`, `CH32RV_SERIAL1_DMA_TX` ..., and `CH32RV_TIM3_DMA_CC3` / `_CC4` for TIM3's compares on CH32V006 / V007 / M007; on CH32H41x DMAMUX gives the channel the request). false while another user holds that channel or links its interrupt |
| `startCircular(dst, src, count, width)` / `startOnce(...)` | `count` units (1..65535) of `width` bytes (1, 2 or 4), one each time the peripheral asks: round the buffer until `abort()`, or once through it. The direction follows the addresses: the one in the peripherals' space (from `0x40000000`) is the peripheral's end. false before `beginRequest()`, while a transfer runs, or for wrong arguments |
| `onHalf(cb)` / `onDone(cb)` | `cb()` in the channel's interrupt each time the transfer reaches the buffer's middle / its end |
| `halvesFilled()` | Halves the transfer has filled (or emptied) since its start: the reader takes the half it has not seen yet |

- The peripheral asks only once its own DMA enable is set: a timer's UDE or CCxDE, a USART's DMAR / DMAT, an SPI's
  RXDMAEN / TXDMAEN. Setting it and turning it back off is the sketch's.
- `copy()` / `fill()` on a `beginRequest()` channel are refused; `wait()` waits for `startOnce()` and returns at once
  for `startCircular()`.
- A timer's DMA burst is a `startOnce()` into its DMAADR: with DMACFGR set (DBA the first register, DBL the count)
  each update writes that many registers in a row - CH1CVR..CH3CVR from a table of triples, three PWM duties at once.
- A request lands within a few cycles of the event: a 10 kHz update copying a free-running timer's count gives the
  same step every time (V203, X035, H417, V006).

### Notes

- Words (32 bit) when both addresses and the length are multiples of 4, halfwords for multiples of 2, else bytes.
- A long transfer goes in parts of 65535 units (CNTR's 16 bits), each next part started from the interrupt.
- Speed: on some parts the CPU's `memcpy()` is faster (a 4 KiB copy: X035 218 us by memcpy against 140
  us by DMA, V203 24 against 44, H417 28 against 53). A DMA copy pays when the CPU has other work meanwhile.
- A sketch that waits in its own WFI (`__asm__("wfi")`) stops the DMA meanwhile on V003, V203 and X035 (V006 and
  L103 go on). `wait()` uses no WFI.
- The interrupt is attached at run time with `ch32rv_irq_attach()` ([ch32rv_priority.h](../../cores/arduino/ch32rv_priority.h)).

## Examples

| Example | What it does |
|---|---|
| [DmaCopy](examples/DmaCopy/README.md) | The CPU keeps counting during a copy, told of its end by the callback; a fill checked too |

Tests: selfapi's `test_dma` (a shifted byte copy, a word copy, a fill, a background copy with its callback, a fill
longer than 65535 units) and `test_dma_request` (a timer's update requests: `startOnce()`, then `startCircular()` for
50 ms with the halves counted and every step of the ring the update's period; a burst writing CH1CVR..CH3CVR on
each update).
