# SystemInfo

[日本語](README.ja.md)

Print the build's target series, CPU frequency, clock source and reset reason, then the memory three ways: what the chip really has, what the build links, and what is in use. This example needs only the UART connection.

## Operation and API

Reset the board with the terminal open to see the report. Send `i` to read the heap and the stack again. The sketch does not allocate memory to demonstrate exhaustion.

- `getChipModel()` identifies the series the binary was built for; it is not a board or package detector.
- `getClockSource()` says HSE only when the Clock Source menu chose the crystal (`clocksrc=crystal`; the default on V208) and it started at boot. A crystal that does not start leaves the same CPU Clock running on HSI, so a board without one prints HSI either way.
- `getFlashChipSize()` and `getRamChipSize()` are measured on the chip the first time they are called, not looked up from the Part Number. A chip with more than the build links (a Part Number with less, or the ANY entry) shows its own size here.
- `getSketchSize()` and `getFreeSketchSpace()` describe the linked program and its selected Flash region; `getRamSize()` is the RAM the build links. Free space is not a persistent-storage allocation.
- `getFreeHeap()` is all the free heap; `getMaxAllocHeap()` is the largest block one `malloc()` can get now, smaller when the free heap is split into pieces. `getMinFreeHeap()` is the least free heap since the start (it errs on the low side). `getFreeStack()` is the stack left below where the sketch is running.
- When `CH32RV_HAS_UNIQUE_ID` is defined (every series today), the sketch prints `getUniqueId()` as high/low hexadecimal halves without zero padding; it is neither a MAC address nor a secret.

Runtime values belong to this build and chip; do not treat the sample output as a specification for another board. [Memory and sizes](../../../../../docs/guide/memory.md) explains each value.

## Before running

Select your board and exact Part Number, then check the sketch's pins against its schematic. UART logging uses hardware `Serial` at 115200 baud, 8N1: connect adapter RX to board TX, adapter TX to board RX, and common GND. Use compatible I/O voltages. The board's USB connector does not automatically carry this UART.

The generated `sketch.yaml` supplies build profiles. A successful build does not verify wiring or hardware behavior. See [build rules](../../../../../docs/dev/examples-build-rules.md) and [upload routes](../../../../../docs/guide/upload-routes.md).
