# CH32H417 dual core (measured)

[日本語](h417-multicore.ja.md)

Measurements of speed, contention and lock cost with the V5F and V3F running together. The core's current shape (the
sketch on the V5F, the V3F as a second core) is decided in [How the CH32H417 cores are used](h417-cores.md), with these
numbers as its basis. At measurement time the V3F ran the sketch and the V5F ran a small separately built program.

How it was measured:
- The V3F runs an Arduino sketch (the core as is, 100 MHz).
- The V5F runs a separate program placed in ITCM (0x200A0000): a small one with only start-up code and command
  handling, built apart from the sketch.
- The two cores talk through a mailbox at 0x20170000 in shared SRAM. The V3F writes a command and a number; the V5F
  writes the same number back when done.
- Measurement commands were sent to the V3F over UART, and the results came back over UART.

## Start-up

| Item | Result |
|---|---|
| How to wake it | Write the start address (1 KB-aligned) to `PFIC_WAKEIP1` (0xE000E724) and set bit 5 (SETEVENT) of `PFIC_SCTLR` (0xE000ED10). Same as the EVT's `NVIC_WakeUp_V5F` |
| Change in CSTAR1 (0xE000E784) | 0xC000 before waking (deep sleep, locked) → 0x4000 after writing WAKEIP1 → 0 (running) after SETEVENT |
| From waking until the V5F writes its first word | 103 µs, of which 41,065 cycles (103 µs) are the V5F's own start-up (zeroing 32 KB of .bss). Waking itself takes under 1 µs |
| Clock right after start | 399-400 MHz measured from 16 ms after waking (ratio of the V5F's mcycle to the V3F's micros()). 400 MHz from the start |
| After reset | `CH32RV.restart()` also puts the V5F back into deep sleep, and it could be woken again (3 times) |
| Waking a running V5F again | Not possible. Overwriting ITCM and writing WAKEIP did not restart the V5F |

- The V5F's start-up code keeps interrupts masked (MIE of mstatus 0) and points mtvec at its own exception handler.
  - Starting as in the EVT, with mstatus 0x6088 (MIE 1) and no mtvec, a pending interrupt (mcause 0x8000005D, TIM12) sent
    the V5F to address 0.
  - Address 0 holds the V3F's image; the V5F ran its start-up code and wrecked the V3F.
- The routing of interrupts 32 and up (`PFIC_IALLOCR`) has no defined value after reset. Read back, most pointed at C1
  (the V5F).
  - They are re-routed automatically to the core that enables the interrupt (RM).

### Relation to the debugger (WCH-LinkE)

- ch32rv's commands other than dbg resume, when they finish, the harts that were running before connecting. A hart halted
  at pc 0 (right after reset) is left alone.
  - Running core 1 right after reset (pc 0) makes the V5F run the V3F's image. Both cores run the same sketch on the same
    stack, and the V3F stops in the middle of an interrupt.
- dbg commands do not restart the other hart. `dbg resume --all` runs both harts.
- **Once LinkE has connected, core 1 stays in debug mode (bit 12 of CSTAR1).**
  - It stays through reset, and WAKEIP does not wake it.
  - reset with `--release-dm` deactivates the DM (dmcontrol = 0) and then resets with NRST. Core 1 returns to deep sleep
    (0xC000) and wakes on the V3F's WAKEIP.
- After LinkE is power-cycled, udev's board-identify connects to the target, which can leave the V3F halted (item 6 of
  [Writing to and recovering the CH32H417 evaluation board](h417-bench.md)).

## Speed

| Item | V3F (100 MHz) | V5F (400 MHz) |
|---|---|---|
| The same C computation (a loop mixing CRC and float, 200000 rounds) | 170-184 ms | 32.0-35.5 ms (12.8M-14.2M cycles) |
| Speed ratio | 1 | 4.9-5.8 times; 1.2-1.4 times per clock |
| Loop counting a volatile variable | — | 12 cycles per round |

The V5F's time varied by about ±10 % with where each build placed the code. The V3F's time gets slightly slower while
the V5F polls the mailbox ("Bus contention" below).

## Shared memory

### Mailbox round trip

- 520-630 ns from the V3F writing a number until it reads the V5F's write-back (average of 10000).
  - The V5F polls with a pause of 16 rounds of the volatile loop.
  - Another build gave 1.33 µs.

### memcpy (V5F, 32 KB, word by word)

| Source → destination | Cycles | MB/s |
|---|---|---|
| DTCM → DTCM | 41,004 | 319 |
| DTCM → SRAM | 41,003 | 319 |
| SRAM → DTCM | 49,219 | 266 |
| SRAM → SRAM (same bank) | 98,335 | 133 |
| SRAM → SRAM (another bank) | 81,955 | 159 |

The V3F copies SRAM to SRAM at about 80 MB/s ([CH32H417 continuous GPIO capture](h417-capture.md)).

### Bus contention

The V3F ran the same computation (50000 rounds) while the V5F kept reading one location. The V3F's code and data are in
SRAM bank 0 (from 0x20100000) and its stack in bank 3 (up to 0x2017FFFF).

| What the V5F does | V3F's time |
|---|---|
| Polling the mailbox (bank 3, with pauses) | 43.0 ms |
| Waiting in DTCM only | 43.1 ms |
| Reading bank 0 (the V3F's code) continuously (0.3 s) | **300 ms** |
| Reading bank 2 continuously | 43.1 ms |
| Reading bank 3 (the V3F's stack) continuously | 49.4 ms (15 % slower) |
| Reading DTCM continuously | 43.1 ms |

- **While the V5F kept reading bank 0, the V3F stopped.** 300 ms is exactly the time the V5F kept reading. The V5F has
  priority on the bus.
- **When the V5F waited without pause for a word the V3F writes, the whole chip stopped (3 times).**
  - The word was in bank 3 with the mailbox. The V5F kept reading, so the V3F could not get into that bank and could not
    write the word the V5F waited for, it seems.
  - Once stopped, not even the debugger can connect (`no target detected`). Recovered by power-cycling LinkE and
    connecting with reset held.
  - Reading only once every 100 cycles, the same test did not stop.

## Atomics and HSEM

### V5F alone (100000 rounds)

| Instruction | DTCM | SRAM bank 2 | ITCM | Mailbox word (bank 3) |
|---|---|---|---|---|
| amoadd.w | 8.0 ns | 13.0 ns | 8.0 ns | 13.0 ns |
| Add with lr.w / sc.w | 14.0 ns (0 sc failures) | 19.0 ns (0 sc failures) | — | — |
| amoswap.w | 10.0 ns | 15.0 ns | — | — |
| Add with plain load/store | — | 6.0 ns | — | — |

### Both cores incrementing the same word (bank 3) (200000 rounds each)

| Method | Result | Time per round |
|---|---|---|
| amoadd.w | 400000 / 400000 (none lost) | V3F 189 ns (122 ns alone), V5F 18.9 ns |
| Plain load/store | 300369 / 400000 (25 % lost) | V3F 85 ns, V5F 5.0 ns |

### HSEM (0xE000C000)

- Lock is "read `HSEM_RLRx`; 0 means success" (1-step), unlock is "write 0 to `HSEM_Rx`".
- One lock/unlock pair takes 50 ns on the V5F alone and 70 ns on the V3F alone.
- Both cores increment a shared count with plain load/store inside the same channel's lock (100000 rounds each).
  - 200000 / 200000: the exclusion worked.
  - The V3F took 28.1 ms (about 280 ns per pair). Failed reads: 174,370 on the V3F, 75,192 on the V5F.

## GPIO

### Reading (GPIOE's INDR, 16384 samples, 100 kHz PWM on PE3)

| Loop | Destination | Per sample | Speed | PE3 period (samples) |
|---|---|---|---|---|
| Nothing added (another loop layout) | DTCM | 12.0 cycles | 33.3 MS/s | 333-334 |
| Nothing added (another loop layout) | SRAM | 14.0 cycles | 28.6 MS/s | 285-286 |
| 0-10 nops | DTCM | 16.0 cycles | 25.0 MS/s | 250-250 |
| 12 or 16 nops | DTCM | 20.0 cycles | 20.0 MS/s | 200-200 |
| 0-10 nops | SRAM bank 2 | 16.0 cycles | 25.0 MS/s | 250-250 |
| 12 or 16 nops | SRAM bank 2 | 28.0 cycles | 14.3 MS/s | 142-143 |

- The time per sample snaps to integer multiples of HCLK (100 MHz; units of 4 V5F cycles). nops do not add to the loop
  time until the next step.
- At 25 MS/s and 20 MS/s (DTCM), PE3's period was the same count throughout the 16384 samples: no gaps, no jitter.
- Reading at intervals measured with mcycle took more than 20 cycles per sample and could not keep up with 20 MS/s. The
  interval is set by instruction counts.
- Only 16384 samples (0.65-0.82 ms) were tried. The V5F's interrupts are masked.

### Writing

- Toggling PE4 with `BSHR` gives a period of 8 cycles, 50 MHz.

### Streaming over USB SS while capturing (measured with SS connected)

The V5F reads GPIOE and writes into a ring in shared SRAM (64 KB, from 0x20138000). The ring is two 32 KB halves that
straddle exactly the boundary of banks 1 and 2. The V5F advances the mailbox count each time a half fills, and the V3F
sends that half as it is with vendor bulk IN (writeDirect). The host checked every PE3 period in the transfer.

Time per sample when writing to shared SRAM (without sending over USB; from the cycle count of one 16384-sample half):

| Loop | Per sample | Speed |
|---|---|---|
| Writing each sample as 16 bits; 0-11 nops, or 2-10 dependent additions | 16 cycles (4 HCLK) | 25 MS/s |
| Same; 12 nops, or 12-20 additions | 28 cycles (7 clocks) | 14.3 MS/s |
| Packing 2 samples into a 32-bit write; 0-8 nops | 14 cycles | 28.6 MS/s |
| Same; 10-14 nops | 16 cycles | 25 MS/s |
| **Same; 16 nops** | **20 cycles (5 clocks)** | **20 MS/s** |
| Same; 18-24 nops | 22 cycles | 18.2 MS/s |

Writing one sample at a time jumps from 4 clocks to 7, so 20 MS/s cannot be made. Writing to DTCM, even one sample at a
time gives 20 MS/s (5 clocks) (table above).

Results of streaming:

| Speed | Ring | Duration | USB | Period deviation | Halves not sent |
|---|---|---|---|---|---|
| 25 MS/s | 2 halves (in separate banks) | 10 s × 6 | 50.5 MB/s | 730-1750 ppm (all 1 sample short) | 0 after the first second |
| 25 MS/s | 4 quarters (the one being written and the one being sent can share a bank) | 10 s × 2 | 50.5 MB/s | about 14000 ppm (1-5 samples short) | Same |
| 20 MS/s | 2 halves | 10 s × 2, 30 s × 1 | 40.4 MB/s | 717-738 ppm (almost all 1 sample short) | Same |

- A deviation is one sample interval stretched by one HCLK, not a lost sample. At 20 MS/s about 74 times a second.
- The cause is USB's DMA. The longest half the V5F recorded was within +20 cycles of the shortest without USB sending
  (even with the V3F just watching the mailbox), and +200 to +388 cycles while sending. It applies even when reading
  another bank.
- With USB reading the same bank, the deviation was 10 times larger (4 quarters).
- Sending margin: a half fills every 0.66 ms (25 MS/s) / 0.82 ms (20 MS/s), and sending 32 KB takes about 0.65 / 0.81 ms.
  Even 2 halves kept up. USB read a half the V5F was still writing (stale) only once, when stopping.
- In comparison, the two-DMA form ([CH32H417 continuous GPIO capture](h417-capture.md)) deviates about 0.3
  times per 30 s at 20 MS/s. DMA is 4 orders of magnitude more precise. The V5F form makes sense for 25 MS/s, or for
  processing on the spot while capturing (triggers, compression).

## Relation to 20 MS/s capture (a summary of findings, not a design)

- The two-DMA form in [CH32H417 continuous GPIO capture](h417-capture.md) deviates about 0.3 times per 30 s
  while streaming 20 MS/s over USB.
- With the V5F reading GPIO, 20 MS/s and 25 MS/s were captured without a single sample of jitter (to DTCM, for a short
  time).
- Even while streaming over USB SS, 20 MS/s and 25 MS/s continued without dropping halves ("Streaming over USB SS while
  capturing" above).
  - But pushed by USB's DMA, a sample interval stretches by one HCLK about 70 times a second.
  - The two-DMA form is 4 orders of magnitude more precise.
- The V3F stops while the V5F keeps reading its bank, so the V5F's placement (code, data, how it waits) must avoid the
  V3F's banks.

## Not measured

- Notification through IPC (0xE000D000) and its latency. Interrupts on the V5F side (with a vector table and MIE 1).
- Captures longer than 16384 samples, and what the V3F does meanwhile (USB interrupts and so on).
- The V5F's instruction cache. Measured with the 0x20000000-0x3FFFFFFF range left off by the start-up code. It does not
  affect code in ITCM.
- Current consumption.

## What the tests used (scratch work, not in the repository)

- The V3F sketch (Dual5): the mailbox commands and the measurements in the tables above. With UsbFallback (DFU).
- The V5F program: `start.S` (stack, mtvec, .bss, recording mcycle) and `v5main.c` (command handling). Placed in ITCM and
  DTCM by the linker settings.
