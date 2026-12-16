# WeActLogicAnalyzerV2Basic

[日本語](README.ja.md)

A start for the WeAct Logic Analyzer V2 as a board of its own. It runs in slot 2 and leaves WeAct's firmware (the logic
analyzer in slot 0, the USB-serial and DAP in slot 1) in place, and does what WeAct's example (Slot2_Example) does:

- A short press of KEY steps the terminals' IO level 3.3 -> 2.5 -> 1.8 -> 1.2 V; 3 s after the last change it goes to
  the flash and comes back at the next start
- Holding KEY for 2 s and letting go starts the next slot (slot 2 -> 0 -> 1 -> 2)
- The RGB LED breathes in the level's colour (yellow, orange, magenta, red) every 2 s; white while KEY is held 2 s
- D0 toggles every 500 ms
- The USB-C port prints the state every 2 s

## Hardware and connections

A WeAct Logic Analyzer V2 and a USB-C cable. Select the board WeAct Logic Analyzer V2 and leave Tools > App Start at
its default, Slot 2.

D0 becomes an output: unplug whatever is on D0.

## Uploading

- Pick the board's port and press Upload. The running sketch (or the logic analyzer in slot 0) is sent to WeAct's IAP,
  which writes slot 2 and starts it. The other slots and the IAP are not written.
- **After a sketch that does not drive the USB:** plug the USB in while holding KEY to enter the IAP.

## Steps and expected results

Open the serial monitor on the board's port. Every 2 s (and at once when you send anything):

```
==== WeAct Logic Analyzer V2, slot 2 ====
CPU      : 400 MHz, up 7 s
IO level : 3300 mV (VIO18, PA5's DAC)
boot slot: 2 (WeAct's settings)
KEY      : short = next IO level, 2 s = next slot
D0       : toggles every 500 ms
```

A short press of KEY prints `IO level 2500 mV` and changes the LED's colour. D0's high is the IO level.

The IO level this sketch saved comes first; without one, the level WeAct's USB-serial app (slot 1) keeps; without that,
3.3 V. WeAct's settings area is only read, never written.

## The board's pins

| Function | Pin | Note |
|---|---|---|
| D0-D5 | PD10-PD15 | UHSIF DATA0-DATA5 |
| D6-D8 | PF0-PF2 | DATA6-DATA8 |
| D9-D12 | PC6-PC9 | DATA9-DATA12 |
| D13-D15 | PA13-PA15 | DATA13-DATA15 |
| KEY | PE1 | High while pressed (read with the internal pull-down) |
| RGB LED | PC2 | One WS2812 behind an inverting stage (the LED's data line is high while the pin is low). Light it with `rgbLedWrite(PIN_RGB_LED, r, g, b)` (the variant declares the inversion and the core follows it) |
| IO level | PA5 | DAC2. Sets the regulator of VIO18 (the supply of D0-D15 and more). Tools > VIO18 Supply and `CH32RV.setVio18Millivolts()` use it |
| USB | USB-C | SuperSpeed. PB8 / PB9 (shared with SWD) are the USB 2.0 pair |

## Related

- [The sketch](WeActLogicAnalyzerV2Basic.ino)
- [WeActLogicAnalyzerV2Meter](../WeActLogicAnalyzerV2Meter/README.md)
- [WeActLogicAnalyzerV2SerialBridge](../WeActLogicAnalyzerV2SerialBridge/README.md)
- [Flash and memory, App Start](../../../../../../docs/memory.ja.md) (Japanese)
- [Basic examples: setup and list](../../../README.md)
