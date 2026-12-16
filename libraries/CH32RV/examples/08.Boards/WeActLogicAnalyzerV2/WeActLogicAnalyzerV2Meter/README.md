# WeActLogicAnalyzerV2Meter

[日本語](README.ja.md)

A 16-channel frequency and duty meter on the WeAct Logic Analyzer V2's terminals D0-D15. Once a second the USB-C port
shows whether each line is low, high or toggling, and a toggling line's frequency and duty: a look at what a board's
signals do without opening logic analyzer software.

- 1 s of all 16 lines at 6.25 MS/s with no gaps; frequency and duty from the times of the edges (up to about 3 MHz)
- Then 164 us at 200 MS/s; a line faster than about 2.5 MHz shows that frequency instead
- KEY steps the IO level (3.3 -> 2.5 -> 1.8 -> 1.2 V); the inputs' threshold between low and high follows it
- The RGB LED glows dim in the level's colour and flashes at each report (white when some line toggles)

The terminals stay inputs: nothing is driven into what they are wired to.

## Hardware and connections

A WeAct Logic Analyzer V2 and a USB-C cable. Select the board WeAct Logic Analyzer V2 and leave Tools > App Start at
its default, Slot 2.

Wire the signals to D0-D15 and the other board's GND to GND. Keep their highs within the IO level picked.

## Uploading

Pick the board's port and press Upload. After a sketch that does not drive the USB, plug the USB in while holding KEY to
enter WeAct's IAP.

## Steps and expected results

Open the serial monitor on the board's port. Once a second:

```
--- IO level 3300 mV, gate 0.995 s (0 halves late) ---
D0  PD10 low
D1  PD11 low
D2  PD12 toggling     1.0000 kHz  duty  50.0 %
...
D9  PC6  toggling   390.6250 kHz  duty  25.0 %
...
D15 PA15 toggling     6.2500 MHz  (200 MS/s look)
```

- `gate` is the time actually looked at; `halves late` counts the halves skipped because the sketch fell behind. The
  run is not joined across a skipped half: only the time looked at counts.
- A line that changed only once or twice in the second shows `changed once or twice`.
- Near 3 MHz, 6.25 MS/s takes about two samples a period, so the duty is coarse there.

## Related

- [The sketch](WeActLogicAnalyzerV2Meter.ino)
- [WeActLogicAnalyzerV2Basic](../WeActLogicAnalyzerV2Basic/README.md) (the board's pins)
- [CH32RVLogicCapture](../../../../../CH32RVLogicCapture/README.md)
- [Basic examples: setup and list](../../../README.md)
