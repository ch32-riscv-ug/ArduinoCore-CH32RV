# Code flash behaviour (measured)

[日本語](flash-raw.ja.md)

Values measured from a running sketch by driving the flash controller registers directly, following the EVT's steps.
They are the basis for the constraints and design of [Saving to flash](../guide/flash-store.md) (`ch32rv_flash.h`).

- Times were measured with TIM2 running at 1 MHz, which keeps counting while the CPU stalls. The range is the last 4 KB
  of flash.
- Measured: V003F4U6 (24 MHz), V103R8T6 (72 MHz), V307VCT6 (96 MHz), X035C8T6 (48 MHz), L103C8T6 (8 MHz), H417QEU6
  (V3F 100 MHz). V20x, V006, V205, V407, X315 and M030 were not measured.
- Endurance and times at other clocks were not measured.

## Erase and write times

| Series | Standard page erase | Fast page erase | 32 KB block erase | Fast page write | 2-byte write |
|---|---|---|---|---|---|
| V003 | 1 KB: 50.0 ms | 64 B: 3.13 ms | — | 64 B: 2.81 ms | 2.81 ms |
| V103 | 1 KB: 25.0 ms | 128 B: 3.13 ms | — | 128 B: 2.80 ms | 2.80 ms |
| V307 | 4 KB: 17.2 ms | 256 B: 17.0 ms | 18.4 ms | 256 B: 1.50 ms | 2.11 ms |
| X035 | 1 KB: 3.12 ms | 256 B: 2.92 ms | (not tried) | 256 B: 1.62 ms | none |
| L103 | 2 KB: 6.62 ms | 256 B: 6.42 ms | (not tried) | 256 B: 2.12 ms | none |
| H417 | 8 KB: 2.4 ms (the core's ch32rv_flash_erase) | — | — | 256 B: 0.67 ms, 4 KB: 10.7 ms | — |

- V307's erase takes about 17 ms regardless of size.
- In fast page writes, filling the page buffer takes extra time: 86 µs on V003, 35 µs on V103, 22 µs on V307, 68 µs on
  X035, 281 µs on L103 (8 MHz).
- Writing 2 bytes at a time costs about as much per write as one fast page. Writing 256 B 2 bytes at a time takes about
  270 ms on V307 (1.5 ms with a fast page).
- Whether the times change with the clock was not measured.

## CPU and interrupts during an operation

| Series | Code in RAM | Calling code in flash | Interrupts (handlers in flash) |
|---|---|---|---|
| V003, V103, X035, L103 | Keeps running | Stalls until the operation ends (3-50 ms for an erase) | Not taken until the operation ends. When one arrives, the CPU stalls |
| V307 | Keeps running | Does not stall | Taken (SysTick 17 times / 17 ms, as normal) |
| H417 (runs entirely from RAM) | Keeps running | — (code is in RAM) | Taken. millis() does not fall behind |

- On the stalling series, only one SysTick interrupt gets through during an operation, so `millis()` falls behind. A 3 ms
  erase on X035 puts it about 2 ms behind.
- On the stalling series, with interrupts masked the RAM loop ran 3 times as many iterations (X035). When an interrupt
  arrives, the CPU tries to enter a handler in flash and stalls.
- V307 is thought to copy flash at start-up into a zero-wait region and execute from there.
- On the stalling series, USB interrupts are not taken during the operation either. Whether USB drops because of it was
  not measured.

## Erased value, and rewriting without erasing

| Series | Value after erase | Rewriting towards 0 (no erase) |
|---|---|---|
| V003, V103, X035, L103 | 0xFFFFFFFF | Works |
| V307, H417 | 0xE339E339 | Not with fast pages (58-64 of 64 words corrupt). V307's 2-byte unit happened to be correct this time |

Because the erased value of V307 and H417 is not 0xFF, they are thought to store data transformed (encrypted or with
error correction). Appending in place does not work on these two.

On the 0xFF series too, a page can be rewritten without an erase only so many times: V006 can corrupt it at 16, X035 at
about 20. M030 reads 0xFF but cannot be rewritten. The core's functions and Preferences always erase first, so this
does not touch them.

## Stopping an operation midway

### Stopping with a reset (a system reset from code in RAM at time d µs set by TIM2)

| Series | Timeline of the contents during erase | Timeline of the contents during write |
|---|---|---|
| X035 (256 B) | 0-40 µs unchanged. 50-340 µs all 0. 350-540 µs being erased (some words change on every read). From 550 µs erased (BSY until 2.92 ms) | 0-35 µs unchanged. 40-85 µs being written. From 88 µs written (BSY until 1.62 ms) |
| V103 (128 B) | 50-350 µs all 0. About 400 µs midway. From 450 µs erased | 32-48 µs midway. From 64 µs written |
| V003 (64 B) | 75-350 µs all 0. 375-425 µs midway. From 450 µs erased | 24-48 µs midway. From 56 µs written |
| V307, H417 | Even when reset right after the start (from 50 µs on V307, 100 µs on H417), it had completed | Likewise completed |

- On the stalling series, an erase first writes everything to 0 and then erases. Stopped midway, it leaves all 0,
  half-erased, or words that change on every read.
- BSY stays set long after the contents settle. For an erase on X035, the window in which stopping hurts is about 17 % of
  the whole; for a write, about 3 %.
- On V307 and H417, a system reset did not stop the flash operation.

### Power loss (cutting the USB power of the probe and the DUT with uhubctl)

| Series | Cuts | Half-written results | Contents |
|---|---|---|---|
| V307 | 30 | 3 | Words off by one bit. Pages with only some words written |
| V003 | 30 | 4 | Half-erased (3 changed on every read) |
| V103 | 30 | 1 | All 0 (the first half of an erase) |

- In the other cuts, the whole page was uniformly erased, pattern A or pattern B.
- When the power was cut, VDD fell faster than 2.1 ms (the recording interval) (on V307 the recording stops at 3.20 V).
  There is hardly any margin to keep running after the cut.
- Because some words change on every read, even a CRC check can give different results on each read.

## Relation to the upload tools

| Route | Data at the end of flash |
|---|---|
| ch32rv flash, default `--erase keep-store` (saves the ELF's `.ch32rv_store` and writes it back) | Kept |
| ch32rv flash `--erase chip` (Erase All Flash Before Sketch Upload set to Enabled) | Erased |
| Removing read protection with ch32rv flash `--unprotect` (Remove Read Protection Before Sketch Upload set to Enabled) | Erased |
| ch32rv flash `--erase sector` (erases only the pages the image covers) | Kept |
| H417 DFU (`boot dfu flash`, writes only the image's blocks) | Kept |

Arduino's upload button, with Tools → Erase All Flash Before Sketch Upload at its default (Disabled), passes no `--erase`
and writes with ch32rv's default keep-store. The HID and ISP routes were not measured.
