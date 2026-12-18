# Measurements of the internal flash store

[日本語](MEASUREMENTS.ja.md)

What was checked of [Saving to internal flash](../../../docs/guide/flash-store.md), on the bench's 12 series (V003, V006, M030, V103, X035, L103, V205, V203, V307, V407, X315, H417).

- **Every function:** erase, write, erase-and-write, erasing two units at once, and writing from data not aligned to a boundary.
- **Outside zero-wait:** on V203C8T6, V203RBT6 and V307VCT6, the last two units of the area outside zero-wait were erased, written and read back, and writes past its end were refused (the bench's flash case). On V203C8T6 the 160 KB outside zero-wait was written to the end and stayed after reset. The contents stayed after several uploads and were cleared by Erase All.
- **Refusals:** out of range, not aligned to a unit, zero length, and the program itself.
- **The two examples:** saved, and read back after reset.
- **Power loss (the shape of the FlashSettingsTwoBanks example):** on V003, V203 and X035, power was cut 130 times while saving; 75 of them cut during the write, and every time either the old or the new value was read.
- **write_unit time (default clock, writing a whole unit and reading it back byte by byte; micros() progress):** V003 6.1 ms, V006 4.9 ms, X035 5.0 ms, V103 6.0 ms, L103 8.7 ms, V205 8.6 ms, M030 9.7 ms, V203 10.6 ms, V307 18.6 ms, V407 14.5 ms, X315 21.1 ms, H417 26.2 ms (reading 8 KB byte by byte weighs most). On every series millis() advanced by that time meanwhile (6 on V003). On V103 and H417 the SysTick difference disagrees with micros(), so the micros() value is given.
