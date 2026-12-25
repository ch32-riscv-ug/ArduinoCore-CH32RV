# How the CH32H417 cores are used

[日本語](h417-cores.ja.md)

How this core uses the three cores of CH32H41x (V5F, V3F, PIOC), and why. Usage is under "The two cores of H41x" in the
[CH32RV README](../../libraries/CH32RV/README.md) and in the examples DualCoreV3F and DualCoreMessages. The speed and
contention figures with both cores running are in [CH32H417 dual core (measured)](h417-multicore.md).

## 1. What is settled

- **Sketches run on the V5F (400 MHz) by default** (`v5f` in the CPU Core menu). The core running after reset is always
  the V3F; within a few start-up instructions it wakes the V5F and waits itself (`crt0_ch32.S`, `CH32RV_RUN_V5F`). With
  CPU Core set to `v3f`, the sketch runs on the V3F (100 MHz) and the V5F stays asleep.
- **The V3F is used as a second core within the same sketch.** If the sketch has `setup1()` / `loop1()`, they run on the
  V3F before `setup()` (with a 4 KB stack from the heap). To hand over a function while running, use
  `CH32RV.startV3F(fn, arg, stack, size)`. One build, one upload.
- **The cores talk through IPC and HSEM.** `CH32RV.ipcSend/Receive/OnReceive()` (channel 0 to the V5F, 1 to the V3F) and
  `CH32RV.hsemTake/TryTake/Release()` (`ch32rv_multicore.h`). Registers shared by several drivers (RCC clock enables,
  port configuration, AFIO, EXTI) are written inside the core lock using HSEM channel 31 (`internal/ch32rv_cores.h`).
- **Core features such as Serial are used on the V5F.** `delay()` on the V3F does not run the system services (USB and
  so on). Interrupts enabled on the V3F are taken on the V3F.
- **The instruction set is the one common to both cores** (`rv32imafc_zicsr_zba_zbb_zbs`), because everything a function
  running on the V3F calls must run on the V3F.
- **PIOC programs are written in the sketch's `.S` with the core's macros and assembled by the same clang as the sketch**
  ([CH32RVPioc](../../libraries/CH32RVPioc/README.md)). No prebuilt binaries are bundled.

## 2. Hardware conditions

| Item | Contents | Source |
|---|---|---|
| Core running after reset | Always the V3F (C0). There is no setting to choose the boot core | RM chapter 4, the EVT's Run_Core |
| Waking the other core | Write a 1 KB-aligned address to WAKEIP0 (C0) or WAKEIP1 (C1) and set SETEVENT in PFIC_SCTLR. A running core cannot be woken again | RM 4.7.5.51-52 |
| Instruction set | Both have I, C, M, A, B, F. Only the V5F has the WCH-X (Xw) extension | Start of RM chapter 4 |
| Memory | ITCM 128 KB and DTCM 256 KB are for the V5F (the V3F can also read and write them in 2 HCLK, and fetch instructions). The 512 KB shared SRAM is zero-wait from both | RM 1.2.1 |
| V5F instruction cache | 32 KB. Off after reset (bit 1 of CSR 0xBC2). No data cache | RM 4.2.3.9 |
| SysTick | One per core (SysTick0 at 0xE000F000, SysTick1 at 0xE000F080). The status word is in SysTick0 and shared | EVT core_riscv.h |
| Inter-core communication | IPC: 4 channels, 8 status bits per channel, receive and send interrupts (the target core can be chosen), 4 × 32-bit data. HSEM: 1-step and 2-step locks | RM 4.4, 4.5 |
| Interrupt routing | PFIC_IALLOCR. Re-routed to the core that enabled the interrupt | Measured |
| PIOC | An 8-bit RISC8B core. 66 single-cycle instructions, runs at the system clock. 2K words of program. 2 I/Os. On H417 the program SRAM is separate at 0x50040000 | RM chapter 34 |

Reading `csrr mcycle` on the V5F raises an exception (as does `mhartid` on the V3F). Measure time with `micros()` or the
SysTick1 count (0xE000F088, HCLK).

## 3. Measurements behind it

### Why the V5F

| Item | V3F | V5F (code in shared SRAM, instruction cache on) |
|---|---|---|
| CRC loop (20000 rounds) | 13,621 µs | 2,103 µs (6.5 times) |
| USB SS bulk IN | 385 MB/s | 407 MB/s |
| UHSIF 200 MS/s × 16 lines to the PC | About 10 % dropped | 120 s, average 400.1 MB/s |

### Why B (Zba, Zbb, Zbs) is in -march

In µs. libc is prebuilt (without B), so memcpy, qsort and float do not change.

| Work | V3F | V3F + B | V5F | V5F + B |
|---|---|---|---|---|
| CRC (bit operations) | 15,024 | 15,024 | 2,153 | 1,903 |
| popcount, ctz, andn | 122,210 | 26,058 | 18,035 | 4,016 |
| Array index arithmetic | 8,232 | 8,229 | 1,721 | 1,377 |
| memcpy 640 KB | 10,693 | 10,694 | 4,526 | 4,528 |
| qsort of 2000 | 5,761 | 5,763 | 2,277 | 2,278 |
| float | 387,559 | 387,558 | 64,917 | 64,287 |

Nothing got slower with B, and the code shrank by 552 bytes. `__attribute__((target("arch=+zbb")))`, which adds the
extension per function, is not used: such a function can be inlined into functions without the attribute, and calling it
from the V3F stops with an illegal instruction at run time (invisible at compile time).

### Where the V5F's code and data go

Only the code (.text) was placed in ITCM for comparison (data and stack in shared SRAM).

| | Calling 64 KB of code in turn | Only 8 functions (fit the cache) |
|---|---|---|
| V5F, code in shared SRAM | 24,530 µs | 9,461 µs |
| V5F, code in ITCM | 9,860 µs | 9,453 µs |
| V3F | 29,218 µs | 28,484 µs |

While the code fits the instruction cache, its location makes no difference; when it does not, shared SRAM is 2.5 times
slower (only 1.2 times the V3F's speed). Sketches using USB or networking exceed 32 KB, so the V5F build places things
as follows.

- **Code:** functions marked `CH32RV_RAMFUNC` (.highcode) go at the start of ITCM, the rest fills ITCM in link order, and
  what does not fit goes to shared SRAM (lld's `--enable-non-contiguous-regions`). Functions marked `CH32RV_RAMFUNC` are
  guaranteed ITCM, and a link error results if they do not fit. Unmarked code is not guaranteed. The largest example,
  MutualTlsClient, uses 115 KB of ITCM and 36 KB of shared SRAM.
- **Data:** as in the EVT's V5F linker script (EXAM/SRC/Ld/V5F/Link_v5f.ld), .data, .bss and the stack go in DTCM (the
  first 1 KB is left free for HPE to stack into). Shared SRAM holds the vector table, read-only data, the image of the
  constructor table, buffers marked `CH32RV_DMA_MEM`, and the heap (everything left). With .bss in shared SRAM, the V5F
  stopped within a few hundred replies in a pin test and could not even be halted from outside (moved to DTCM it did not
  stop in 10,000; the mechanism is unknown).
- **DMA buffers:** DMA reaches DTCM too (no corruption with DMA1 memory-to-memory, ECDC, GPHA, HSADC). But a USBSS
  packet sent again out of DTCM or flash can go out with data from the wrong place, as a device and as a host (the drivers send from
  shared SRAM only, `ch32rv_usbss_sendable()`), and timer-paced DMA1 capture could not keep up writing to TCM at 12.5 MS/s
  ([CH32H417 continuous GPIO capture (SRAM banks and DMA limits)](h417-capture.md)), so buffers that stream
  fast are marked `CH32RV_DMA_MEM` and placed in shared SRAM. The USB, ETH and USB PD drivers' buffers are marked too.

### How the V3F is started

The V3F's start-up snippet (crt0) works like this.

1. Clear the hand-over words `ch32rv_v3f_mailbox` ({function, argument, top of stack, running flag}, in .bss; in V5F
   builds they are in DTCM, which the V3F reads in 2 HCLK).
2. Wake the V5F.
3. Set WFITOWFE in PFIC_SCTLR and wait with wfi.
4. On waking, look at the words; if there is a function, set up the V3F's CSRs, gp, mtvec and mstatus and call it. When
   the function returns, wait again.

The V5F writes the stack and argument, then the function, and sets SETEVENT in PFIC_SCTLR.

| How it waits | Result |
|---|---|
| WFITOWFE and SETEVENT | Runs 1000 times out of 1000. 6.7-9.3 µs (average 7.8 µs) from the request to the V3F's first write |
| Plain wfi | The V3F does not wake (its interrupts are masked) |

- The linker's relaxation rewrites the snippet's address loads to gp-relative ones (the V3F has not set gp, so it would
  look at the wrong address). The snippet is wrapped in `.option norelax`.
- The waiting V3F waits in stop, so the V5F's `lightSleep()` stops the whole chip.
- When started from the bootloader, the application runs on the 0x08000000 side and 0x0 shows the system flash. The V5F's
  entry is passed on the 0x08000000 side (0x08000400), so the same address works for either start.

### Contention for shared SRAM

The V5F has no data cache, so reading a variable without pause pushes aside the V3F using that bank. Counts of a volatile
variable incremented by the V3F in 1 second:

| Location of V3F code | V3F's variable | V5F reads without pause | V5F in wfi | V5F reads with pauses |
|---|---|---|---|---|
| Shared SRAM | Same bank as the variable the V5F reads | 12,700 | 10 million | 9.99 million |
| Shared SRAM | Another bank | 4.16 million | 11.1 million | 7.71 million |
| ITCM | Same bank | 5.55 million | 8.33 million | 5.56 million |
| ITCM | Another bank | 8.32 million | 9.08 million | 5.28 million |

- The V5F's waits (`delay()` and the like) pause with nop on every read (`ch32rv_spin_pause()`, `wiring_time.c`).
- The extreme stall happens only when the V3F's code and variable are in the same bank as the variable the V5F reads.
- The RM has no setting to change shared SRAM bank arbitration (TCM has TCM_RRDUTY_CFGR and others).

### Debugger

- `ch32rv --core 1 dbg halt` / `regs` can stop and read a running V5F.
- `dbg` commands do not restart the other core (after debugging the V5F, the V3F stays halted). When done,
  `dbg resume --all` resumes both.

## 4. Shapes not chosen

The current shape was chosen after comparing with other ways of using multiple cores (arduino-pico, Portenta H7 / GIGA,
ESP32, ESP-IDF's ULP, nRF5340 and others).

| Shape | Similar example | Why not |
|---|---|---|
| Build each core separately and write them to different places in flash | Portenta H7 / GIGA | Much to build: menus, linker scripts, upload tools, RPC. Two uploads, with the problems of one side being stale or RPC not starting. If a use appears for running a large program on the V3F with other compile settings, it can be built on today's "pass an address and start" mechanism |
| Build the secondary program separately and embed it | ESP-IDF's ULP, ESP-AMP | Needs build hooks in the Arduino IDE |
| Run both cores under one RTOS (SMP) | ESP32 | Does not suit cores with different instruction sets and speeds, and is not worth the cost of making every library thread-safe |
| The V3F as main, the V5F as a compute helper | — | The V5F's speed (table above) would not be available to the whole sketch |
