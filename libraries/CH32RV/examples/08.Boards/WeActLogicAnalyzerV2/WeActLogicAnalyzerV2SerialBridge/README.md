# WeActLogicAnalyzerV2SerialBridge

[日本語](README.ja.md)

A USB-serial adapter on the WeAct Logic Analyzer V2: D13 is TX, D14 RX, at the IO level KEY picks (3.3, 2.5, 1.8 or
1.2 V), so it talks to a 1.8 V or 1.2 V target with no level shifter. The baud rate, data bits, parity and stop bits
follow what the terminal sets.

## Hardware and connections

A WeAct Logic Analyzer V2 and a USB-C cable. Select the board WeAct Logic Analyzer V2 and leave Tools > App Start at
its default, Slot 2.

| WeAct Logic Analyzer V2 | Target |
|---|---|
| D13 (PA13, TX) | RX |
| D14 (PA14, RX) | TX |
| GND | GND |

Before wiring, match the target's voltage with KEY (3.3 V at start).

## Uploading

Pick the board's port and press Upload. After a sketch that does not drive the USB, plug the USB in while holding KEY to
enter WeAct's IAP.

## Steps and expected results

Open the board's port in a terminal with the target's settings. What you type leaves on D13; what arrives on D14 shows
in the terminal.

- Each press of KEY steps the IO level 3.3 -> 2.5 -> 1.8 -> 1.2 -> 3.3 V, on the terminals at once.
- The RGB LED glows dim in the level's colour (yellow, orange, magenta, red) while idle, green when bytes go out
  on D13 and blue when they come in on D14.
- Changing the terminal's settings reopens the USART with them: 5-8 data bits, none / odd / even / mark parity, 1 or 2
  stop bits (1.5 is taken as 2, space parity as none).
- 1200 bps is the upload's signal (it enters WeAct's IAP), not a rate for the target.

## Related

- [The sketch](WeActLogicAnalyzerV2SerialBridge.ino)
- [WeActLogicAnalyzerV2Basic](../WeActLogicAnalyzerV2Basic/README.md) (the board's pins)
- [CH32RVUsbDevice](../../../../../CH32RVUsbDevice/README.md)
- [Basic examples: setup and list](../../../README.md)
