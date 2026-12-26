# Memory and capacity

[日本語](memory.ja.md)

The sizes of flash and RAM are seen from three sides.

- **What the chip has:** measured on the hardware, not looked up from the Part Number.
- **What the build linked:** set by the selected Part Number (ANY is the smallest part in the series) and the Flash / RAM
  Split menu. This is the range the sketch can use.
- **What is in use:** the sketch, global variables, the heap and the stack.

All of them can be read with functions of `CH32RV` (`#include <CH32RV.h>`). The example
[SystemInfo](../../libraries/CH32RV/examples/06.System/SystemInfo/README.md) prints them all.

## Summary

| Function / constant | Value | How it is determined | Flash cost |
|---|---|---|---|
| `getFlashChipSize()` | The code flash the chip has | Measured on the hardware (first call only, read-only, under 6 ms) | About 250 B |
| `getSketchSize()` | The flash the sketch uses (code, constants, initial values of `.data`) | Link | Small |
| `getFreeSketchSpace()` | What is left of the linked flash | Link | Small |
| `getRamChipSize()` | The SRAM the chip has | Measured on the hardware (first call only, under 10 µs). 896 KiB on CH32H41x | About 210 B (8 B on H41x) |
| `getRamSize()` | The linked RAM | Link | 12 B |
| `getHeapSize()` | The heap size (from after the global variables to below the stack reservation) | Link | Small |
| `getFreeHeap()` | Total free heap | Run time | About 170–250 B |
| `getMinFreeHeap()` | The least free heap since startup (errs on the low side) | Run time | About 20 B |
| `getMaxAllocHeap()` | The largest block one `malloc()` can get now | Run time | About 110 B |
| `getStackSize()` | The stack reservation (Stack Size menu) | Link | Small |
| `getFreeStack()` | The stack left below the current position | Run time | 20 B |
| `getMinFreeStack()` | What was left at the deepest use since startup | Run time (only when the Stack Check menu is On; 0 when Off) | — |
| `CH32RV_FLASH_SIZE` | The flash bytes the IDE checks as the limit | Build definition | 0 |
| `CH32RV_RAM_SIZE` | The RAM bytes the IDE checks as the limit | Build definition | 0 |
| `CH32RV_FLASH_FAR_SIZE` | Flash outside the zero-wait area ([saving to flash](flash-store.md)). 0 on series without it | Build definition | 0 |

The cost is added only when you call the function. If you do not call it, it is 0 B.

## How the chip's amounts are measured

### Flash

`getFlashChipSize()` reads upward from after the sketch, one erase unit at a time, and stops where the chip shows the end.

Past the end of flash, the chip does one of the following.

- Reading causes an exception (most series)
- The start of flash can be read again (V103)
- The value read just before is returned (H417)

So as not to mistake a mirror or an echo for flash that just happens to hold the same values, it compares whole ranges
before deciding.

### RAM

`getRamChipSize()` reads upward from the end of the linked RAM in 1 KiB steps. It then writes one word, reads it back, and
restores it at once (with interrupts stopped meanwhile). It stops at the following.

- Reading or writing causes an exception
- What was written disappears (V103)
- The first word of RAM changes (a mirror of the start)

The written word is restored, so even if it hits unlinked RAM or a mirror of the start, the contents do not change.

CH32H41x is not measured; it returns the same 896 KiB for the whole series (see "CH32H41x" below).

### Exception handling

A sketch that calls a measuring function (`getFlashChipSize()`, `getRamChipSize()`) gets a handler for the exception
raised by reading outside the range. Other exceptions are passed to the usual handling (the reset of Stack Check if the
Stack Check menu is On).

For this reason, in that case the sketch cannot define its own `HardFault_Handler`.

## Linked amounts and the Part Number

The sketch can use only the range the build linked.

- **When less is linked than the chip has:** this happens when you choose a smaller Part Number or ANY. The sketch runs,
  and `getFlashChipSize()` / `getRamChipSize()` show the chip's size. To use all of the chip, choose the right Part Number.
- **When more is linked than the chip has:** the sketch stops where it touches something placed outside the range. The
  upload tool (ch32rv) refuses, before writing, an image linked larger than the chip's flash or RAM.

### Flash / RAM Split (V303, V307, V317, V203RB, V208, V407, V467)

On these series the split between flash and RAM is chosen with the Flash / RAM Split menu. The chip's split is set by the
option bytes.

The sketch checks the option bytes at startup. If they differ from the menu, it rewrites them and resets again. So a sketch
written after changing the menu also brings the chip's split in line with that menu. `getRamChipSize()` returns the size in
the chip's split at that time. If the chip does not have that split (such as 128 KB + 192 KB, only in newer lots) or read
protection is set, it stops without starting the sketch.

## CH32H41x

CH32H415, H416 and H417 have the same 896 KiB of SRAM in three parts.

| Area | Address | Size |
|---|---|---|
| ITCM | 0x200A0000 | 128 KiB |
| DTCM | 0x200C0000 | 256 KiB |
| Shared SRAM | 0x20100000 | 512 KiB |

Below ITCM is an exception. Above the shared SRAM is a mirror of the shared SRAM. Because of the cache, a one-word
write-and-read cannot tell the mirror apart, so it returns 896 KiB without measuring.

How it is linked depends on the CPU Core menu.

- **V5F (default):** code goes in ITCM (what does not fit goes in the shared SRAM), data and the stack in DTCM, and the heap
  in the shared SRAM. `getRamSize()` is the sum of the three (896 KiB).
- **V3F:** everything goes in the shared SRAM. `getRamSize()` is 512 KiB.

`CH32RV_FLASH_SIZE` and `CH32RV_RAM_SIZE` are both 512 KiB. H41x copies the code from flash to RAM and runs it there.
The limits the IDE shows after a build are the linker's: for the program, the flash range the image is stored in (on V3F
no more than the 512 KiB of shared SRAM); for global variables, DTCM's 256 KiB on V5F and the shared SRAM's 512 KiB on
V3F.

### App Start (WeAct Logic Analyzer V2)

The WeAct Logic Analyzer V2 board keeps WeAct's IAP at the start of the flash, and the IAP jumps to one of three slots.
The App Start menu of that board chooses the slot the image is linked for. The generic CH32H415 / H416 / H417 boards
have no such menu: their image starts at 0x08000000 and has all of the flash.

| Item | Address | Size available for the image |
|---|---|---|
| Slot 0 | 0x08006000 | 304 KB |
| Slot 1 | 0x08052000 | 304 KB |
| Slot 2 (default) | 0x0809E000 | 304 KB |

- An image over 304 KB stops at link time. The limit the IDE shows is the 304 KB too.
- `CH32RV_FLASH_STORE` is placed at the end of that range. `Update`, USB DFU and UF2 also stage the new image inside that
  range before swapping it in. The IAP in front is not touched.
- What each slot holds on the board: [Support and limits by series](../reference/support-status.md).

## Heap and stack

```
RAM bottom [ global variables ][ heap → … free … ][ stack reservation (Stack Size) ]  RAM top
```

What happens to a stack that goes past its reservation, and how to watch it with Stack Check, is in item 6 of
[How to structure a sketch](sketch-guide.md).

- **`getFreeHeap()` and `getMaxAllocHeap()`:** blocks returned with `free()` do not merge into one if a block in use lies
  between them. So the amount one call can get (`getMaxAllocHeap()`) may be smaller than the total (`getFreeHeap()`).
  A block returned at the top of the heap becomes one with the unused rest above it. Large blocks are easier to get when
  they are allocated before small ones.
- **`getMinFreeHeap()`:** what is left above the highest point the heap has reached. `malloc()` never gives back what it
  grew by, so nothing has to be counted. Blocks freed below that point are not included, so where the free heap was in
  pieces it says less than the real minimum, never more.
- **The value of `getMaxAllocHeap()`:** it is worked out without allocating, using the same rules as the C library's
  (picolibc's) `malloc()`. A `malloc()` of this value succeeds, and one byte more fails.
  - Exception: while a TLS connection is being started (NetworkClientSecure), the heap is allocated away from the stack.
    During that time the value comes out larger by the stack depth inside `malloc()` (a few tens of bytes).
- **`getFreeStack()`:** the stack left below the point where it is called. Called inside a deep function, it comes out
  small. What was left at the deepest use since startup is `getMinFreeStack()` (when the Stack Check menu is On).
