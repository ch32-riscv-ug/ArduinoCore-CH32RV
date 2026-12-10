# WeActCH32X035OledTouch

[日本語](README.ja.md)

List what the USB PD charger on the WeAct CH32X035 Core Board's USB-C offers (its profiles) on an SH1106 OLED. Three
touch pads move a cursor and ask the charger for the voltage chosen. For PPS (a profile whose voltage can be set
finely) the pads set the voltage in 0.1 V steps first. The OLED is wired as in
[WeActCH32X035OledSH1106TinyGFX](../../../CH32RV/examples/08.Boards/WeActCH32X035/WeActCH32X035OledSH1106TinyGFX/README.md);
the screen is text only, drawn with TinyGFX's `TinyGFXText` and `TinyGFXText16` without a framebuffer (TinyGFX's examples
OledText and OledText16).

## What you need and wiring

- WeAct CH32X035 Core Board (CH32X035F8U6)
- A USB PD charger (one with PPS to try PPS) and a USB-C cable
- An SH1106 OLED (128x64, I2C)
- Three wires or pieces of copper foil as touch pads (where the finger goes)

| Part | WeAct CH32X035 |
|---|---|
| OLED VCC / GND | 3.3 V / GND |
| OLED SDA / SCL | DIO (PC18) / DCK (PC19) |
| Touch "up" | A1 (PA1) |
| Touch "down" | A4 (PA4) |
| Touch "OK" | A7 (PA7) |

Any analog pin can be a touch pad (the sketch's `TOUCH_UP`, `TOUCH_DOWN`, `TOUCH_OK`), but not two side by side on the
header: a finger on one moves its neighbour as well, and both read as touched. A1, A4 and A7 leave two pins between them.
The wire's end need not be bare: touching it through tape or a thin board works too.

**Mind the voltage:** the voltage asked for appears on the USB-C's VBUS as it is (PD goes up to 20 V). The board itself
brings VBUS through a diode to VCC and down to 3.3 V; its schematic (WeActStudio.CH32X035CoreBoard's
`WeAct-CH32X035_CoreBoard_V10`) gives VCC as 3.3-20 V. Anything wired to the header's VBUS or VCC must stand the voltage
asked for.

Install TinyGFX with the Library Manager (this example's version is 1.0.0; building with sketch.yaml's profile installs it).

## Uploading

Upload from a PC, as in [WeActCH32X035OledSH1106TinyGFX](../../../CH32RV/examples/08.Boards/WeActCH32X035/WeActCH32X035OledSH1106TinyGFX/README.md) (the DOWNLOAD key
the first time, the board's USB after that). The OLED takes the debug pads, so no probe can upload while this sketch
runs. Once written, move the USB-C from the PC to the PD charger.

## Operation and expected results

1. At start `DON'T TOUCH` shows for a moment: keep off the pads (it learns their untouched values).
2. With a charger plugged in, the top shows the contract in big digits (`5.00V 3.0A` and the like, `PPS` beside it for a
   PPS contract) and the charger's profiles are listed below, five at a time: number, kind (`FIX` fixed, `PPS`
   adjustable), voltage, current; the contract's row ends with a check mark.
3. "Up" and "down" move the cursor (the inverted row); "OK" picks it.
   - A `FIX` row: that voltage is asked for. The bottom line shows `REQUESTING...`, then `ACCEPTED` or `REFUSED`; after a
     refusal the previous contract stands.
   - A `PPS` row: the bottom line becomes `SET 5.00V` (inverted). "Up" and "down" change it by 0.1 V (repeating while held), "OK"
     asks for it.
4. A USB-C supply that does not speak PD shows `NO PD (TYPE-C ONLY)`; nothing plugged in, `CONNECT A PD CHARGER`.

## API and flow

| API | Use in this example |
|---|---|
| `USBPD.begin()` | Starts the PD driver in the background. Attach detection, the spec's timers and the PPS keepalive run from `delay()` and the return of `loop()`: no `maintain()`. |
| `USBPD.ready()` / `connected()` | A contract, a supply without PD, or nothing. |
| `USBPD.profileCount()` / `profile(i)` | The charger's advertisement: `kind`, `min_mv` / `max_mv`, `max_ma` are shown. |
| `USBPD.requestProfile(i, mv)` | Asks for the profile chosen (with a voltage for PPS). It waits for the answer: up to about 1.5 s. |
| `USBPD.voltage()` / `current()` / `contractProfile()` / `pps()` | The contract: what the charger promised, not a measurement. |
| `TinyGFXText` / `TinyGFXText16` | The profiles and the bottom line in the 5x8 font (25 characters x 8 rows), the contract in the 7x14 one (two rows high). Each row is printed whole, then `clearToEndOfLine()`: nothing is cleared first, so nothing flickers. `setInverted(true)` lights the cursor's row to the edge. |
| `touchRead(pin)` | The pad's touch count: a rise of more than 1/8 over the untouched value is a touch. |

The screen is drawn again on any change and once a second (the charger can change the contract too).

## Changing it

- Raise `THRESHOLD_DIVISOR` when a light touch is missed, lower it when the cursor moves untouched. A longer wire changes
  the untouched value too (it is learnt again at every start).
- One PPS step is `PPS_STEP_MV` (the charger's own step is 20 mV).
- No current is asked for (0 as `requestProfile()`'s third argument: the profile's maximum). Pass mA there to ask for
  less to suit the load.
- Keep `SerialUSB.begin()`: with the debug pads given away and no USB device running, the next upload needs the DOWNLOAD key.

## Related

- [Sketch](WeActCH32X035OledTouch.ino)
- [CH32RVUsbPd](../../README.md): the PD library and its other examples (ListProfiles, CycleVoltages, PpsVoltageControl)
- [WeActCH32X035OledSH1106TinyGFX](../../../CH32RV/examples/08.Boards/WeActCH32X035/WeActCH32X035OledSH1106TinyGFX/README.md): the OLED and how to upload
- [TouchRead](../../../CH32RV/examples/02.GPIO/TouchRead/README.md): reading touch values
