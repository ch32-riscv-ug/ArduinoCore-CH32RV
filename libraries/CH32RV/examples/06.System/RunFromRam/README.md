# RunFromRam

[日本語](README.ja.md)

Runs a function doing the same calculation from flash and from RAM, and compares the time: whether putting a function in RAM is worth it on your chip.

## Parts and wiring

A UART monitor. No other wiring.

## Operation and expected result

Every two seconds it prints each function's address and the time to calculate the CRC of 4096 bytes. The one at 0x2000… is in RAM. The CRC values are the same.

```
flash at 0x200: 6671 us, CRC A2912082
RAM   at 0x20000000: 3342 us, CRC A2912082
```

Examples with the default menus:

| Chip | Flash | RAM | |
|---|---|---|---|
| L103 (96 MHz) | 6671 µs | 3342 µs | RAM is 2 times faster |
| V003 (48 MHz) | 8898 µs | 7322 µs | RAM is 1.2 times faster |
| V205 (160 MHz) | 2460 µs | 2192 µs | RAM is 1.1 times faster |
| V307 (144 MHz) | 2080 µs | 2204 µs | Flash is a little faster |

## API and changes

- `CH32RV_RAMFUNC` in front of the function is all it takes. It is copied to RAM at start-up and takes its size in RAM. On chips with little RAM, use it only for short functions that run many times.
- It helps on chips that wait for the flash. Where there is no wait, as in the fast first part of the V20x and V30x flash, RAM is not faster.
- On H41x everything runs from RAM already. On the V5F, a marked function is sure to be in the faster RAM (the ITCM).
- What a function in RAM calls (other functions, interrupt handlers) runs from flash unless it is marked with `CH32RV_RAMFUNC` too.
- The time includes interrupts. To compare a calculation of your own, change the body of `crcOf()`.

## Related documents

- [Sketch](RunFromRam.ino)
- [Preparation and list of the basic examples](../../README.md)
- [Guide to the examples](../../../../../docs/guide/examples.md)
- [How to structure a sketch](../../../../../docs/guide/sketch-guide.md)
