# SoftUsbOledMonitor

[日本語](README.ja.md)

Turns a UIAPduino (CH32V003; boards with a V006 or another V00x the same way) into a small USB display: lines the PC sends to SerialSoftUSB show on an SH1106 (128x64 OLED), and a
line that starts with a number adds that number to a bar graph. Drawn with [TinyGFX](https://github.com/tanakamasayuki/TinyGFX):
the text through `TinyGFXText` (a 5x8 font, no frame buffer), the graph's three bottom rows through a 128-byte band.

## What you need

- A UIAPduino (today's board: Pro Micro CH32V003 V1.4; pick that board, CPU Clock 48 MHz). A V00x board without its own
  USB lines works too with the sketch's `setPins(PD3, PD4)` set to its D+ / D- (D- pulled up to 3.3 V by 1.5 kOhm)
- An SH1106 128x64 OLED module (I2C, address 0x3C; for one at 0x3D change `OLED_ADDRESS` in the sketch)
- The TinyGFX 0.3.0 library (Library Manager: "TinyGFX")

## Wiring

The OLED's SDA and SCL go to the board's I2C pins (`Wire`'s default). On the UIAPduino Pro Micro CH32V003 V1.4:

| OLED | UIAPduino Pro Micro CH32V003 V1.4 |
|---|---|
| VCC | 3.3V |
| GND | GND |
| SDA | 3 (PC1) |
| SCL | 4 (PC2) |

Most modules carry pull-ups on SDA and SCL (4.7-10 kOhm); without them, add them to 3.3 V.

## Operation

1. Upload. The first time through the board's HID bootloader (in the IDE pick the port `ch32rv-bootloader://WAIT_FOR_BOOT`
   and press Upload, then plug the USB in with RESET held and let go at once). Uploading with no RESET needs the bootloader
   updated to one that stays on CMD `B` (the example
   [UIAPduinoBootloader](../../../CH32RV/examples/08.Boards/UIAPduinoBootloader/README.md) with `image_softreboot`;
   [bootloaders/uiapduino](../../../../bootloaders/uiapduino/README.md)); then later uploads go through the port below with no RESET.
2. The board shows up as a HID serial (`1209:0001`), and the IDE lists the port `ch32rv-hid://<USB position>`, "HID serial".
3. Open the Serial Monitor on that port and send lines. From a terminal: `ch32rv monitor --source hid`.
   - `hello` shows in the middle as `HELLO` (the last 3 lines, 25 characters each; the rest of a longer line is cut; upper case, since lower case is hard to read in 8-pixel-high letters).
   - A line starting with a number, such as `42` or `75 cpu`, is clamped to 0-100, added to the bar graph and shown as
     `VALUE 42`.
   - Every line is answered `ok`.

## What you should see

- Top: `USB` while the PC polls (`---` otherwise), the lines (`LINES`) and bytes received.
- Middle: the last 3 lines; then the last number. Bottom: a 63-point bar graph, newest on the right.

## If it does not work

- Nothing on the screen: check the wiring, 3.3 V and the address (0x3C / 0x3D). USB keeps answering without a screen, so if
  `ok` comes back, it is the I2C side.
- No port, or it does not open (Linux): install ch32rv's udev rules again (`ch32rv doctor --emit-udev | sudo tee
  /etc/udev/rules.d/60-ch32rv.rules`, then `sudo udevadm control --reload-rules && sudo udevadm trigger`, and replug).
- An upload asks for RESET: the board has the factory bootloader, which does not stay on CMD `B`. Plug the USB in with RESET held and it writes; to upload automatically, update the bootloader to `image_softreboot` (step 1).

## Notes

- SerialSoftUSB's RAM-saving settings are in the sketch's `build_opt.h` (one slot each way, 32-byte queues; about 7 KB/s,
  plenty for a display). They are for the V003's 2 KB of RAM, which the defaults do not fit; on a V006 or another part
  with more RAM, delete `build_opt.h` for the defaults (about 15 KB/s). The library README's "RAM and speed" says what
  each one does.
- The text (`TinyGFXText`) and the graph (the band) use different rows of the panel. Only the graph's three rows go
  through the band, so it takes 128 bytes of RAM.
