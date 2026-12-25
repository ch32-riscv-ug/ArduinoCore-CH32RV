# Analysis of the CH32H417 UHSIF

[日本語](h417-uhsif.ja.md)

The results of checking whether CH32H417's UHSIF (Universal High-Speed Interface, a parallel bus of up to 125 MHz and
8-32 bits) can be used for logic analyser capture, and how its registers are built. WCH does not publish the registers
and ships only `libUHSIF.a` (no source) in the EVT
([The .a files in WCH's EVT](wch-evt-binary-libraries.md)). **Without the library, 16 data lines are captured
continuously on the internal clock without losing a single sample** (SYSCLK ÷ 2 = 200 MS/s and ÷ 1 = 400 MS/s into SRAM;
"Keeping the DMA going" below). This is packaged as [CH32RVUhsif](../../libraries/CH32RVUhsif/README.md), and
[CH32RVLogicCapture](../../libraries/CH32RVLogicCapture/README.md)'s `begin(CH32RVLogicUhsif::Data, rate)` uses it
(neither contains WCH library code or FX3 SDK text).

How it was examined:

- Disassembling `libUHSIF.a` (about 3 KB of code).
- On hardware (the bench's H417 evaluation board, QEU6), running a sketch linked with the library and reading the
  registers. The library's call to `GPIO_Init` was replaced with a function that only records its arguments without
  touching the pins. No output pins were driven.

## What it is: built like Cypress FX3's GPIF II

The layout and meaning of the UHSIF registers match Cypress (Infineon) EZ-USB FX3's GPIF II and PIB (socket and
descriptor DMA) register by register. For the comparison, the FX3 SDK headers (`gpif_regs.h`, `sock_regs.h`,
`cyu3gpif.h`) were read for reference. The FX3 SDK is under Cypress's license and nothing of it is copied into this
repository.

Points confirmed to match:

- 76 configuration registers (0x000-0x12C), the same range and order as FX3's GPIF_CONFIG to GPIF_BETA_DEASSERT. The
  values in the library's tables take the same form as FX3's GPIF II Designer output, some even with the same values
  (SERIAL_IN/OUT_CONFIG, THREAD_CONFIG, BETA_DEASSERT).
- `UHSIF_Start()` sets bit 0 of +0x118 and +0x11C: in FX3, WAVEFORM_CTRL_STAT.WAVEFORM_VALID and WAVEFORM_SWITCH.
- State descriptors are two 12-byte sets, left and right, per state, with the same field order as FX3 (next state, inputs
  FA-FD to the transition functions, function numbers F0 and F1, alpha, beta, repeat count, VALID).
- The input (lambda) assignment is the same too. Bit 28 of LAMBDA_STAT (+0x10C) (always 1) is set on hardware.
- DMA is 32-byte descriptors in RAM (buffer address, sync, next number, size) and socket registers (SCK_DSCR, SCK_SIZE,
  SCK_COUNT, SCK_STATUS, SCK_INTR, SCK_INTR_MASK). A descriptor's number is "address ÷ 32".

Where it differs from FX3:

| Item | FX3 | UHSIF |
|---|---|---|
| Block base | 0xE0014000 | 0x40038000 (not the 0x40013400 in the RM's address table) |
| Transition functions (16-bit truth table × 32) | +0x130 | +0x180 (+0x130-0x17C read 0 even when written) |
| Waveform memory (left / right) | +0x1000 / +0x2000 | +0x2000 / +0x3000 (0x4003A000 / 0x4003B000), every 16 bytes |
| Sockets | PIB sockets | 0x40039000 + 0x100 × buffer + 0x40 × line. The number is 4 × buffer + line |
| Clock | GCTL | UHSIFSRC (SYSCLK / PLL / USBHS PLL / ETH PLL) and UHSIFDIV in RCC_CFGR2 (+0x30) |

## What the library's API does

| Function | What it does |
|---|---|
| `UHSIF_GPIO_Init(mode, port_rm, clk_rm, div, width)` | Enables the UHSIF clock in RCC and writes div to UHSIFDIV. Writes port_rm and clk_rm to AFIO's PCFR1. Configures the pins with `GPIO_Init` (for 16-bit master, the 16 data lines are AF outputs, the clock PF11 and control lines are outputs, some are inputs) |
| `UHSIF_Cfg()` | Writes the 76 registers, transition functions and waveform from a table per mode (master, slave FPGA, slave SOC) (11 states for master, up to 199 for slave) |
| `UHSIF_Line_Cfg(line, dir, n, buf, wm)` | Builds descriptors and a socket for n buffers (16 KB each) and binds the socket in THREAD_CONFIG |
| `UHSIF_Start(on)` | Sets WAVEFORM_VALID and SWITCH and enables the interrupt. off resets UHSIF through RCC |
| `UHSIF_Trans_Cfg(line, idx, size)` | Restarts the socket of a finished buffer |
| `UHSIF_Reg_Cfg(mode, n, value)` | Writes 0x40038000 + 4n and reads it back (n is 0-75) |
| Interrupt | Each time a buffer finishes, advances the thread's socket to the next (+4) and calls `UHSIF_LineN_IN_Callback(bytes)` |

- The library's interrupt handler does not save registers itself (it assumes HPE). This core's H417 enables HPE
  (INTSYSCR 0x07), so it connects to the vector as it is.
- The library uses the soft-float ABI; this core's H417 uses ilp32f. The library has no floating-point code, so it links
  after rewriting the ELF's ABI flags and removing the attributes section. It also contains WCH's own instructions (Xw).

## Meaning of the state machine (confirmed on hardware)

Points the FX3 documents do not describe, or that are easy to misread.

- A state's outputs (alpha, beta) come out on the **transition into it**. On a transition back to itself, alpha does not
  come out again.
- **Bit 2 of alpha latches the data lines.** Bit 7 of beta (PUSH_WQ) only pushes the latched value to DMA. PUSH_WQ
  without a latch keeps pushing the previously latched value (which survives reset), which looks like a constant that
  does not match the pins (such as 0xFEF7).
- The path from the pins needs no separate enable (like FX3's IOMATRIX). The data lines can be read whatever the pin
  mode (a GPIO input, or PC6 outputting TIM3's PWM).
- For one sample per clock, two states alternate every clock, and both transitions output alpha bit 2 and PUSH_WQ.
- lambda 0-15 are the control line pins, 20 is the data counter at its limit, 26 is DMA ready (DMA_DREADY), 28 is always
  1. The transition function table index is "a + 2b + 4c + 8d" (a-d are the values of FA-FD).

### Left and right, deciding one step ahead

- The waveform memory has two entries per state, left and right. An entry is one transition, holding the state it enters
  (the next state) and the outputs at that moment.
- **Which entry leaves state s is decided by the inputs (FA-FD) and functions (F0, F1) written in the entry that entered
  s.** s's own entries' FA-FD and F0, F1 are used in the state each entry goes to. As in FX3, it reads one step ahead.
  Experiment: making only F1 of state 1's left entry true, the move to the right happened not at state 1 but at the next
  state.
- With F1 true and F0 false it went right; otherwise left (left even with both false). CH32RVUhsif makes F0 and F1
  opposite tables.
- The outputs of the entry taken come out (not those of the side not taken). An entry's alpha is w1 13:6 (confirmed for
  both left and right entries). The meaning of 21:14 is unknown.
- With bit 15 of GPIF_CONFIG (THREAD_IN_STATE) set, the thread PUSH_WQ goes to is chosen by bits 5:4 of the taken
  entry's beta.

Bit layout of one waveform entry (16 bytes):

| Word | Bits | Contents |
|---|---|---|
| w0 | 7:0 | Next state |
| w0 | 12:8 / 17:13 / 22:18 / 27:23 | FA / FB / FC / FD (lambda numbers, used to decide at the next state) |
| w0, w1 | w0 31:28 and w1 0 | F0 (number of the function that goes left, 5 bits) |
| w1 | 5:1 | F1 (number of the function that goes right) |
| w1 | 13:6 / 21:14 | This entry's alpha / unknown |
| w1, w2 | w1 31:22 and w2 21:0 | beta (32 bits) |
| w2 | 29:22 / 30 / 31 | Repeat count (unconfirmed) / restore beta / VALID |

### Data counter

- DATA_COUNT_CONFIG (+0x094): bit 0 enable, bit 1 reload at the limit, bit 3 count up, 15:8 increment. RESET (+0x098)
  is the value it returns to, LIMIT (+0x09C) the limit. beta bit 16 (INC_DATA) adds 1, bit 17 (RST_DATA) resets.
- With reload enabled, the limit flag (lambda 20) stays up for only one clock and is too late for the one-step-ahead
  decision. Reload is off, and a transition's RST_DATA resets the counter that stopped at the limit.
- RST_DATA does not yet affect the decision of the state that transition enters (it saw the old "limit" and switched
  again at once). States entered by a reset are states that do not look at the counter.
- For n samples per buffer, set the limit to n − 2 (8189 and 8190 give 8192, 8191 gives 8194).

### Interrupts

- beta bit 18 (INTR_CPU) sets bit 1 of GPIF_INTR, and with bit 1 of INTR_MASK set, IRQ 145 arrives.
- Each thread's socket interrupt (bits 11-14 of GPIF_INTR) is not used in the ring usage.

## Keeping the DMA going

### Stop after each buffer and advance from the interrupt (CH32RVUhsif's form)

- Chain descriptors in a ring on one socket (the low 16 bits of a descriptor's third word are the next number). The
  fourth word is "size << 16 | size", filling the byte count from the start.
- Set SCK_SIZE (transfer size) to one buffer, SCK_STATUS to GO_ENABLE, SUSP_EOP, SUSP_TRANS and TRUNCATE (0x8C200000),
  and SCK_INTR_MASK to TRANS_DONE (bit 7). The socket stops after writing one buffer and sets bits 11-14 of GPIF_INTR
  (the thread socket interrupts).
- In the interrupt, clear every set bit of SCK_INTR by writing 1 (including SUSPEND and DSCR_IS_LOW), set SCK_COUNT to 0,
  and pulse bit 30 (GO_SUSPEND) of SCK_STATUS once. The socket moves on to the next descriptor.
- Samples arriving while it is stopped are discarded. In the two-thread alternating form, the other thread writes
  meanwhile.
- **Wait a little between enabling the socket and starting the state machine.** Starting at once worked in some builds
  and not in others. Waiting 100 µs worked every time.

How it was checked: fill the whole ring with a marker (0xAAAA) before capturing, and after stopping check for leftover
markers and the PWM periods. At 6.25, 100 and 200 MS/s with chunks of 4096 and 32768 bytes, no markers remained and the
periods were even, including across boundaries and wrap-around.

### Two threads writing alternately

Threads 0 and 1 get their own socket and ring, and the data counter switches threads after each buffer. While one socket
is stopped waiting to resume, the other writes. Four states (a = lambda 20):

| State | Decision | Left | Right |
|---|---|---|---|
| A0 | Always left | → B0 (thread 0, +1) | — |
| B0 | Right if a | → A0 (thread 0, +1) | → A1 (thread 1, reset, interrupt) |
| A1 | Always left | → B1 (thread 1, +1) | — |
| B1 | Right if a | → A1 (thread 1, +1) | → A0 (thread 0, reset, interrupt) |

Every transition latches and pushes. CH32RVLogicCapture's `begin(CH32RVLogicUhsif::Data, rate)` uses this form. With a
single thread, samples are lost while the socket is stopped (until the interrupt resumes it).

- **The first sample**: a push hands over what was latched before its transition. Pushing from the first transition on
  makes sample 0 an old value from before the start, so one state that only latches comes before A0.
- **A deeper ring**: thread 0 has the even blocks and thread 1 the odd ones (a ring of blocks ÷ 2 descriptors each, two
  blocks apart). The state machine is the same.
- **An interrupt held off for longer than a block**: the turn comes to a socket that is still stopped, and those samples
  are dropped. From then on the buffers no longer begin where the threads' turns do: blocks have gaps, or change places
  with their neighbours, and it does not mend by itself. Two interrupts also merge into one. At each interrupt
  CH32RVLogicCapture compares the thread of the current state with the parity of the turns it has counted, looks at the
  blocks finished as well, and stops when they disagree; once the reader has taken the blocks that are whole, it starts
  again at the front. The current state reads in WAVEFORM_CTRL_STAT (+0x118) bits 31-24 (FX3's CURRENT_STATE).

### Running on without stopping loses the last 16 bytes of every buffer

With SCK_SIZE 0 (no size), no SUSP_* and a ring of descriptors with the byte count filled, the socket keeps going without
the CPU. But:

- The last 16 bytes (8 samples) of every buffer were not written (the markers remained).
- Measuring the phase across boundaries with a PWM of period 1000 samples, exactly 8 samples were skipped. The samples at
  the unwritten positions are discarded (not shifted later either).
- Neither changing the state machine's counter limit nor adding 16 to the descriptor's size field fixed it. Increasing
  the byte count field stopped the CPU.
- With a PWM of period 16 or 512, when the 8 lost samples fall in the PWM's low phase, the period check cannot see them.

### With a byte count of 0

This looks like FX3's intended form (a filled buffer becomes in use and the CPU frees it). Each socket wrote only its
first lap and stopped, and neither writing the descriptors back nor writing the number to SCK_EVENT (socket +0x3C) got it
going (some ways of writing stopped the CPU).

### Size and position

- When the buffer size was not a multiple of 32 (4112, 32784 bytes), the CPU stopped right after starting. The DMA is
  thought to have written outside the buffer. CH32RVUhsif requires multiples of 64 (the thread's burst).
- At 65520 bytes (not a multiple of 64), data near the start of a chunk was corrupted every time.

### Data counter limit

In the example state machine (A does not look at the counter, B does), a thread pushes "limit + 2" samples before
switching. For n samples per buffer, the limit is n − 2.

## Speed (the bench's H417, SYSCLK 400 MHz)

### Into SRAM

| Clock | Result |
|---|---|
| 6.25, 100, 200 MHz | No loss (checked as above) |
| 400 MHz (SYSCLK ÷ 1) | Streamed at 800 MB/s. One period of a 390 kHz PWM split in two at a single place (thought to be a disturbance from sampling near an edge). The RM's UHSIF spec goes up to 125 MHz |

### To a PC over USB SuperSpeed

How it was measured: the device fills a ring of 8 × 32 KB with two threads and sends each filled contiguous stretch at
once with `writeDirect()` (dropping the oldest if the ring is about to lap before sending finishes). The PC receives
with libusb asynchronous transfers (8 × 4 MB) and checks every period of a 300 kHz PWM on DATA9 (the period does not
divide the chunk length, so even a whole lost chunk shows). USB is handled on the V3F (100 MHz), through one hub. With
today's core, which runs USB on the V5F, 200 MS/s streams for 120 s at an average of 400.1 MB/s
([How the CH32H417 cores are used](h417-cores.md)). CH32RVLogicCapture's `startRing()` and `readBlock()` (8 × 32 KB), one
block a `writeDirect()`, give 200.0 MB/s at 100 MS/s, 320.0 MB/s at 160 MS/s and 399.9 MB/s at 200 MS/s.

| Capture | Needed | Received | Loss in 30 s |
|---|---|---|---|
| 100 MS/s (SYSCLK ÷ 4) | 200 MB/s | 203 MB/s | 0 (except 3 places at the start) |
| 133 MS/s (SYSCLK ÷ 3) | 267 MB/s | 268 MB/s | 0 (except 1 place at the start) |
| 160 MS/s (USBHS PLL ÷ 3) | 320 MB/s | 320 MB/s | A few places in 8 s |
| 200 MS/s (SYSCLK ÷ 2) | 400 MB/s | about 365 MB/s | About 10 % |

- Streaming USB alone without capture gave 375-392 MB/s. Raising bMaxBurst from 4 to 16 made no difference.
- Even with UHSIF writing 400 MB/s to another bank, USB gave 366 MB/s. It is thought to be not bus contention but the
  wait while the interrupt sets up the next chain after each USB chain (16 packets = 16 KB).
- With only a first and second half (CH32RVLogicCapture's `startContinuous()`), each send inserts a "complete → next"
  wait, and even at 100 MS/s some halves were overwritten before sending finished. Streaming to a PC takes a ring of more
  blocks (`startRing()`).
- With blocks that are not a multiple of 1024 bytes, each ends in a short packet that ends the PC's transfer, and at
  200 MS/s only about half gets through (4 × 65472 bytes).
- At 400 MB/s the PC's own margin counts too (the reads it has queued): enough that its program may stop for
  milliseconds.
- Printing on the UART during the measurement (the loop stops for a few ms at 115200 bps) exceeds the ring's margin
  (about 1 ms) and loses data.

### Reference: the original firmware of WeAct's LogicAnalyzerV2

https://github.com/Calvariaa/CH32H417_Logic_Analyzer_Mini (GPL v3). No code is copied into this repository. Another agent
read it and reported only facts.

- It uses a modified WCH `libUHSIF.a` (`ch32h417_uhsif_it.o`). Its state machine alternates threads on every sample.
  One socket per buffer, moving to the next socket in the interrupt.
- SYSCLK 400 MHz and HCLK 100 MHz, the same as this core. But USB and UHSIF handling run on the V5F at 400 MHz.
- Capture rates are made by changing the SYSCLK PLL multiplier (200, 187.5, 175, 162.5 … MHz).
- USB uses bMaxBurst 16, setting up one 16 KB chain at a time from main-loop polling.
- No measured speeds are given. When it cannot keep up it only shows "logic_over".

## Checking the features that come from FX3

Besides capture, FX3's GPIF II has comparators, counters, serial I/O, CRC, DDR and pin assignment settings. How far they
work on UHSIF, and especially whether anything helps "capture any pin at any bit position" or "repack to reduce what goes
out over USB", was checked on the bench's H417 (`vio18=3v3`).

### How it was measured

- An experimental sketch (DMSeq console) drove register reads and writes, the state machine, the ring and the pins by
  command, and the experiments were composed from host Python. The sketch and steps are not in this repository
  (throwaway).
- The mapping from pins to ports (UHSIF_PORT0-47, PORT_RM = 00 in RM table 9-33) was found by the DUT itself driving its
  48 pins high one at a time (walking 1) and seeing which bit of the captured value rose for each setting.
- Speed and comparators were checked with the DUT's timer PWM (on PD12-PD15) and `tone()`. The probe's PWM (PA13 / PA14)
  gave the same results.
- A one-shot capture moved to a non-pushing state when the data counter reached its limit. A ring of one buffer running
  on is a patchwork of new and old data when stopped, which looked like "lost samples" and "false pulses" ("Care points"
  below).

### Which registers exist

All ones were written to the configuration registers and read back (the writable bits).

| Register | Writable bits | Experimental result |
|---|---|---|
| CONFIG (+0x000) | — | Comparator enables (bit 0 / 2), ENDIAN (bit 10) and the comparator change mode (bit 13) work. DDR (bit 6) and SERIAL_MODE (bit 14) do not |
| BUS_CONFIG (+0x004) | ffffffff | Width (3:2); bit 21 reverses the data bit order (a WCH addition); bit 23 (CE_CLKSTOP) makes CTRL0 stop the clock. Others such as PIN_COUNT (1:0) and ADR_CTRL (8:5) do not affect capture |
| BUS_CONFIG2 (+0x008) | 1f1f1f07 | Not examined (making control lines the state number) |
| AD_CONFIG (+0x00C) | 000f03ff | With AIN_SELECT = 1 the address input (control line pins) goes into INGRESS_ADDRESS. It could not be pushed to DMA |
| SERIAL_IN / SERIAL_OUT (+0x01C / 0x020) | 0 | **Absent.** Setting SERIAL_MODE stays 16-bit parallel |
| CTRL_BUS_DIRECTION / DEFAULT / POLARITY / TOGGLE / SELECT (+0x024-0x070) | Present | Control line output settings. As in FX3, CTRL_BUS_SELECT chooses what to output; input pins cannot be chosen. Output not tried |
| Control, address, state and data counters (+0x074-0x09C) | Present | The data counter is used. The others not tried |
| Control, data and address comparators (+0x0A0-0x0B4) | Present | Control and data work (below) |
| WAVEFORM_SWITCH_TIMEOUT (+0x120) | ffffffff | Not tried |
| CRC_CONFIG / CRC_DATA (+0x124 / 0x128) | 0 | **Absent** |
| +0x130-0x17C | 0 | Not writable |

### Pins and bits: the assignment is fixed

| Setting | Data bits ← ports | One sample |
|---|---|---|
| Width 8 (BUS_CONFIG 3:2 = 0) | bits 0-7 ← PORT16-23 | 1 byte (4 samples per word, DATA0 low) |
| Width 16 (= 1, the form used so far) | bits 0-15 ← PORT16-31 | 2 bytes |
| Width 24 (= 2) | bits 0-23 ← PORT16-39 | Packed 3 bytes at a time across words (the first word looked shifted; not fully examined) |
| Width 32 (= 3) | bits 0-31 ← PORT16-47 | 4 bytes |
| BUS_CONFIG bit 21 | Order reversed (for 16 bits, bit 0 ← PORT31 … bit 15 ← PORT16) | — |
| CONFIG bit 10 (ENDIAN) | Swaps the high and low bytes within 16 bits | — |

- Data always starts at PORT16. WCH's development document (the EVT's `UHSIF Development Reference Manual`) says
  "DATA[31:0] is PORT[31:0] or PORT[47:16]", but no setting starting at PORT0 was found, even setting every bit of
  BUS_CONFIG, BUS_CONFIG2, AD_CONFIG and CONFIG one at a time.
- Control line inputs are fixed as **CTRL n ← PORT(15 − n)** (CTRL0 = PB14 … CTRL15 = PF12). Changing ADR_CTRL does not
  change them. WCH's "address and control lines can be assigned flexibly" is taken to mean which control line the state
  machine uses for what, not pin selection.
- AFIO's UHSIF_PORT_RM (RM table 9-33) only re-routes the pins of PORT0-7; the data lines (PORT16 and up) do not change.
- **Conclusion: the hardware has no path to capture any pin at any bit position.** Only a contiguous run from PORT16 cut
  by the width, reversed, or byte-swapped. For "any 8 pins in any order", wire the signals to PD10-PD15, PF0, PF1, or
  reorder with the CPU after capture (the V5F's SRAM-to-SRAM copy is 133-159 MB/s, short of 200 MS/s × 2 bytes).

### Speed per width

A PWM on PD12 (about 390 kHz; expected half-periods of 128 / 256 / 512 samples at 100 / 200 / 400 MS/s), one buffer per
capture.

| Capture | 8 bits | 16 bits | 32 bits |
|---|---|---|---|
| 100 MS/s (SYSCLK ÷ 4) | 128, no loss | 128, no loss | 128, no loss |
| 200 MS/s (÷ 2) | 256, no loss | 256, no loss | 256, no loss |
| 400 MS/s (÷ 1) | 512, no loss | 512, no loss | 512, no loss |

- 32 bits at 400 MS/s writes 1.6 GB/s. It passed for one buffer (4 KB); whether it can stream continuously is not
  checked.
- Clock accuracy: with SYSCLK on the HSI PLL, the probe's 10 kHz PWM had a half-period of 315 samples at 6.25 MS/s
  (expected 312.5, +0.8 %). With Clock Source set to the crystal (HSE, 25 MHz; H41x's default) it was 312 / 313 samples
  and the error disappeared.
- 8 bits at 200 MS/s is 200 MB/s and fits USB SS bulk IN (about 400 MB/s) with room to spare. When 16 lines are not
  needed, this is the plainest way to "reduce what goes out over USB".

### Comparators: they work

| Feature | Result |
|---|---|
| Data comparator (match) | lambda 23 is true when "the masked bits equal the value". It follows the pins' current value even with the state machine stopped |
| Data comparator (change; CONFIG bit 13) | Works. **The mask means the opposite of FX3's documents**: 1 bits are ignored and 0 bits are watched. It also picks up noise on floating pins as changes |
| Control line comparator (match) | lambda 21 is true when "the masked control lines equal the value" (confirmed with CTRL0 = PB14) |
| Edge trigger | Waiting for "no match" and then "match" before capturing, the first edge came half a period later (312 / 313 samples, 10 kHz at 6.25 MS/s). Captured from the instant of the rising edge |
| Push only on change | The pushed values alternate one by one with no duplicates. But the time of the change is not kept |

- The stages waiting on a comparator also alternate between two states. Perhaps because a transition back to the same
  state does not decide again, waiting in a single state did not move on.
- No way was found to attach times to the push-on-change form, because there is no path to push the counter value to DMA
  (DOUT_SELECT connects counters to the output side). A list of changes without times is only good for looking at the
  sequence of states on a slow bus, so the library has only the function (`setDataChange()`) and no example.

### What did not work

| Feature | Result |
|---|---|
| State repeat count (entry w2 29:22) | Writable and reads back, but the capture interval does not change |
| DDR (CONFIG bit 6) | No change |
| Serial input (SERIAL_MODE and SERIAL_IN_CONFIG) | The registers are absent |
| CRC | The registers are absent |
| Pushing the address input to DMA (PUSH_AWQ, AIN_SELECT = 2) | Not pushed. It does go into INGRESS_ADDRESS (a register the CPU reads) |

Decimation (slow capture) can be made with the clock divider (÷ 1-64, from SYSCLK or the USBHS PLL) and a chain of
non-pushing states in between (up to 255 states).

### What went into the library

Only what is practical went into CH32RVUhsif.

- `setBusWidth(8 / 16 / 32)`. 24 bits is not included because its packing is awkward.
- `setDataMatch(value, mask)`, `setDataChange(watch)` (the inverted mask is handled inside), `setControlMatch(value,
  mask)`, and the state machine inputs `DataMatch` (23) and `ControlMatch` (21).
- Example UhsifTrigger: triggers on DATA2's rising edge and captures 4096 samples once at 8 bits and 200 MS/s (a 100 kHz,
  duty 1/4 PWM shows High 500 / period 2000 samples, no unwritten samples).

Not included: bit reversal and byte swapping (narrow use), and the CPU reading control and address inputs (slow).

### Care points (found in this examination)

- **When pushing stops, a remainder under 64 bytes stays in the block and is not written out** (the thread's burst is 64
  bytes). For a one-shot capture, push 64 bytes more than needed. Both at 16 and 8 bits, the last 32 bytes remained.
- Capturing on with a ring of one buffer, the library's interrupt keeps rewriting the same buffer, so its contents when
  stopped are a patchwork, which looks like lost samples.
- If, during an experiment, every port is left as a GPIO output and not returned to input, the probe's PWM collides with
  the output (PA13's signal disappeared).

## Bench care points

- **While UHSIF is running, writing with LinkE fails with `transfer-failed` (read-back mismatch).** Halting the CPU does
  not stop the DMA, which is thought to overwrite the flash loader placed in RAM. Stop UHSIF from the sketch before
  writing (the test sketch's UART `stop`).

## What remains

1. Accuracy on fast signals (50-200 MHz from an external oscillator or the OEP probe).
2. w1 21:14, external clock, output direction, and the intended hand-off with a byte count of 0. Widths (8 / 32),
   comparator triggers and the repeat count (no effect) are in "Checking the features that come from FX3" above. Whether
   32 bits at 400 MS/s can stream continuously.
