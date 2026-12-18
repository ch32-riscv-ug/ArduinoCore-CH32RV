# CH32H417 continuous GPIO capture (SRAM banks and DMA limits)

[日本語](h417-capture.ja.md)

The properties of H417 that matter when one port (16 bits) is captured continuously at 20 MS/s and streamed over USB
SuperSpeed. They are the basis for how CH32RVLogicCapture is built and for where fast-streaming buffers go
(`CH32RV_DMA_MEM`).

How it was measured: a 100 kHz PWM on PE3 of the same port, and every interval between rising edges in the captured data
was checked. The PWM and the capture timer both come from 100 MHz, so a correct capture always gives the same number of
samples per period. A short period marks a lost sample.

## Conclusion

**Running DMA1 and DMA2 half a period apart on two compare channels of TIM1, each capturing at 10 MS/s, gives 20 MS/s
together.** With both double-buffered, and the side the DMA writes and the side USB reads in different SRAM banks, no
samples are lost even while streaming 40 MB/s over USB.

- In 5 runs of 30 s (15.06 million periods) there was 1 deviation (about 0.3 per 30 s).
- The CPU copies no data. Its only work is the interrupts and issuing USB transfers.
- The host pairs the two 32 KB transfers (A, B) and interleaves them back as a0 b0 a1 b1 ….

## Findings

### SRAM is divided into 128 KB banks

In shared SRAM (from 0x20100000, 512 KB), contention appeared only when two DMAs hit the same 128 KB range: here, the
side USB reads and the side the capture writes.

| Capture destination | Buffer USB reads | Loss at 10 MS/s |
|---|---|---|
| 0x20140000 | 0x20120000 (another bank) | 0-1 ppm |
| 0x20140000 | 0x20150000 / 0x2015C000 (same bank) | 1564-1722 ppm |
| One circular buffer read directly by USB | — | 1800-2900 ppm |
| The two halves of a circular buffer straddling a bank boundary (0x20138000) | Each half directly | 0 (9.09-11.1 MS/s, 3 million periods) |

### Limits of one DMA

- Reading a peripheral on timer requests takes 8 HCLK (100 MHz) clocks each. One DMA tops out at 12.5 MS/s.
- Without USB streaming, even 12.5 MS/s loses nothing.
- With USB streaming, 12.5 MS/s loses 1300-2000 ppm even with separate banks. Some contention applies even outside the
  same bank. At 11.1 MS/s or less, 0.
- Memory-to-memory transfers without a timer (CH32RVLogicCapture's captureBurst) take 5 clocks each, but cannot use
  circular or double-buffer mode.

### Two DMAs

- DMA1 and DMA2 run side by side. Without USB streaming they were exact up to 25 MS/s together (12.5 MS/s each).
- While streaming over USB, 20 MS/s (10 MS/s each) lost nothing. 25 MS/s lost 57 %.
- With a timer compare value of 0, whether a request comes in the first period after the counter starts varies from
  start to start. There were runs where B was one sample ahead of A. The compare values are 1 and 1 + P/2.

### TCM

- DMA writes to DTCM (from 0x200C0000) and ITCM (from 0x200A0000) are slow and cannot keep up with 12.5 MS/s (about half
  lost). They keep up to 10 MS/s.
- When USB read a buffer in DTCM, the contention moved to DTCM and things got worse.
- DMA1 memory-to-memory could not read DTCM correctly (the data was garbled).
- DTCM and ITCM are the V5F's memory, so a library using them would have to reserve them in the linker script. The
  conclusion above does not use them.

### Copying with the CPU

- Copying 32 KB from SRAM to SRAM takes 410 µs (about 80 MB/s); DTCM to SRAM takes 478 µs.
- The CPU reading the bank being captured into also contends (963 ppm at 12.5 MS/s).

### Receiving on the host

- Receiving 40 MB/s in Python while analysing every transfer does not keep up. The device cannot send B and waits, and
  meanwhile the DMA overwrites that buffer (data from different laps get paired).
- On the device side, if a buffer has gone round again since the lap whose A was sent, the pair is dropped without
  sending B. As a marker, the lap number was put in the first sample of each buffer to check this (a product would not
  spend a sample on the marker).

## Multicore (V5F)

Details in [CH32H417 dual core (measured)](h417-multicore.md).

- Capture speed: the V5F's GPIO-reading loop snapped to one sample every 4 or 5 HCLK. To DTCM, at 25 MS/s and 20 MS/s,
  not a single sample of jitter over 16384 samples.
- While streaming over USB SS: writing into a ring in shared SRAM (two halves straddling a bank boundary), 20 MS/s
  (40.4 MB/s) and 25 MS/s (50.5 MB/s) could continue. But pushed by USB's DMA, a sample interval stretches by one clock
  about 70 times a second (about 740 ppm of periods), 4 orders of magnitude more than the two-DMA form (about 0.3 per
  30 s).
- When the V5F keeps reading the bank with the V3F's code, the V3F stops. Whatever the V5F does must avoid the V3F's
  banks.

## Shape for the library (a proposal, not decided)

- Run `startContinuous()` with two DMAs, up to 20 MS/s. The library places the buffers in separate banks.
- At speeds one DMA can handle (11.1 MS/s or less), keep today's single-DMA form with the two halves of the circular
  buffer on a bank boundary.
- Decide whether to hand the receiver the two streams to interleave, or to interleave on the device (whether the CPU has
  room to interleave 40 MB/s is not measured).
