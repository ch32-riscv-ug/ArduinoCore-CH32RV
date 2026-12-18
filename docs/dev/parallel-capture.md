# Candidates for parallel input

[日本語](parallel-capture.ja.md)

A comparison of the peripherals that can take in many GPIOs at once at fixed intervals (as a logic analyser does). It is
the basis for how CH32RVLogicCapture and CH32RVUhsif are built, and the starting point for adding another method. Values
marked "estimated" are calculated from figures in the documents, not measured. Speeds are at each series' maximum clock.

## 1. Candidates

### H417

| Candidate | Width | External clock | Internal clock | Continuous | Limit (documented / estimated) | Weak points |
|---|---|---|---|---|---|---|
| UHSIF | 8/16/24/32 bit | Up to 125 MHz as slave | SYSCLK divided as master (e.g. 100 MHz) | 4 lines × 8 buffers in rotation | Nominal 500 MB/s | The registers are not public (the EVT has the closed library `libUHSIF.a`). With registers worked out by measurement, 16 bits with the internal clock capture into SRAM without gaps up to 400 MHz (CH32RVUhsif, [Analysis of the CH32H417 UHSIF](h417-uhsif.ja.md) (Japanese)). Every pin is on VIO18 |
| DVP | 8/10/12 bit | PCLK 150 MHz (DS) / 96 MHz (RM body; they disagree) | If a TIM PWM is wired to PCLK | A dedicated DMA alternates BUF0/BUF1 | Estimated 50 MS/s or more at 12 bits | HSYNC/VSYNC handling and the seams between lines are not documented. The FIFO is 4 B |
| FMC reads | 8/16/32 bit | Only stalling with NWAIT | Asynchronous read cycles | DMA memory-to-memory only (cannot loop) | Estimated 20-33 MS/s at 16 bits | Jittery intervals. May need external circuitry |
| QSPI dual-flash reads | 8 bit (16 bit with two) | Not possible (SCK is an output) | SCK = HCLK/(N+1), up to 75 MHz (DS) | Reads on with unlimited length | Estimated 50 MS/s at 8 bits | When the FIFO is full SCK stops, leaving a hole in the time axis (undetectable) |
| TIM + DMA reading GPIO (CH32RVLogicCapture) | 16 bit | ETR, CHx capture events | TIM6 | Can continue | Measured 12.5 MS/s with one, 20 MS/s with two | — |
| Reading with the V5F | 16/32 bit | — | Core clock | Can continue | Measured 20 / 25 MS/s ([CH32H417 dual core (measured)](h417-multicore.ja.md) (Japanese)) | Jitters when pushed by USB's DMA |
| SPI ×4 slave receive | 1 bit each | Up to 75 MHz (DS) | Wire a TIM output to SCK | DMA circular / double buffer | Estimated 4.7M half-words/s each | Word boundaries of the four do not line up |

Not usable for parallel input: SDMMC/SDIO (assumes the SD framing), ETH (assumes frames), DFSDM (its parallel input comes
from CPU or DMA writes), PIOC (two pins).

### Other series

| Candidate | Series | Width | Clock | Limit (documented / estimated) | Weak points |
|---|---|---|---|---|---|
| DVP | V407/V467 (except KEU6), V307VC/V317VC (100 pins) | 8/10/12 bit | External PCLK (V407 150 MHz, V30x 96 MHz) | Around 100 MS/s at 8 bits for short bursts is possible (bus not checked). Streaming continuously is about 40 MB/s over USBHS | Shares pins with USART1 (PA9/10) and SDIO. Pins are scattered over four ports |
| TIM + DMA reading GPIO | X315/X305 | 24 bit | Internal (TIM), external (ETR/TIx) | 313 MHz ÷ 8 ≈ 39 MS/s (estimated). DMA double buffering, USBSS | Transfer clock counts not measured |
| TIM + DMA reading GPIO | Every series | 8 bit (V003/V00x), 24 bit (X035), 16 bit elsewhere | Internal (TIM update), external (ETR up to TIMxCLK/4) | HCLK ÷ 8: about 18 MS/s on V30x, 24 on V205, 25 on V407, 6 on V003 (estimated) | The EVT has no example of DMA reading GPIO |
| QSPI dual-flash reads | V205, V203CCT6 | 8 bit | Internal SCK (up to HCLK directly) | Not checked | As on H417 (SCK stops when the FIFO is full) |
| FSMC reads | V303VC, V307VC, V205VCT6, V407/V467 VET6 | 16 bit | Internal (NOE), NWAIT | About 20 MS/s at 144 MHz (estimated) | 100 pins only, multiplexed address and data only. Needs an external latch or FIFO |
| Timer capture recording edge times and levels | V003, V00x, X035, V205, L103, X315, M030 (CAPLVL). M030 captures both edges | 4 channels | Internal | Depends on the number of edges | Suits signals that change little. V103, V20x, V30x and V407 have no CAPLVL |
| SDIO 8-bit receive, PIOC | — | — | — | — | Not suited to parallel input |

## 2. Unknowns and contradictions

- DVP: H417's PCLK limit differs between the DS (150 MHz) and the RM body (96 MHz). The seams between lines and the
  behaviour of the form without HSYNC (JPEG mode) are not described.
- How fast the dedicated DMAs (DVP, UHSIF, SerDes, SDMMC) write to SRAM, and how they contend for banks, are not described.
  USB versus DMA contention was measured on H417
  ([Continuous GPIO capture on CH32H417 (SRAM banks and DMA limits)](h417-capture.ja.md) (Japanese),
  [CH32H417 dual core (measured)](h417-multicore.ja.md) (Japanese)).
- Outside H417, the clocks a DMA needs for one GPIO read have not been measured. The MS/s figures above are estimates using
  H417's 8 HCLK.
- Many of H417's fast pins are on VIO18. PE7-15, used by CH32RVLogicCapture, overlap the UHSIF, FMC, QSPI and SDIO pins.
- Read with pdftotext, the DS tables can shift columns. Re-check per-package DVP and FSMC availability in the PDF tables.
