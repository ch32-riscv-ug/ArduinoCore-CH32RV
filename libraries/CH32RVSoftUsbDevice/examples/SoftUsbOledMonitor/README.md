# SoftUsbOledMonitor

[日本語](README.ja.md)

Turns a UIAPduino (CH32V003; boards with a V006 or another V00x the same way) into a small USB display: lines the PC sends to SerialSoftUSB show on an SH1106 (128x64 OLED), and a
line that starts with a number adds that number to a bar graph. Drawn with [TinyGFX](https://github.com/tanakamasayuki/TinyGFX):
the text through `TinyGFXText` (a 5x8 font), the graph's three bottom rows column by column, each byte worked out as it
is sent. No frame buffer.

## What you need

- A UIAPduino (today's board: Pro Micro CH32V003 V1.4; pick that board, CPU Clock 48 MHz). Another V00x board works on the
  library's default pins (rv003usb's wiring: D+ PD3, D- PD4, D-'s 1.5 kOhm pull-up from PD5) or the ones the sketch
  passes to `SerialSoftUSB.setPins()`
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
   updated to one that stays on the application's request (the example
   [UIAPduinoProMicroBootloader](../../../CH32RV/examples/08.Boards/UIAPduinoProMicro/UIAPduinoProMicroBootloader/README.md);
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
- An upload asks for RESET: the board has the factory bootloader, which does not stay on the application's request (CMD `B`). Plug the USB in with RESET held and it writes; to upload automatically, update the bootloader to `image_uiapduino_softreboot` (step 1).

## Notes

- SerialSoftUSB runs on its defaults (the least RAM, about 1.7 KB/s), plenty for a display. The settings for more speed
  are in the library README's "RAM and speed" (on a V003, check that they still fit the RAM next to TinyGFX).
- The text (`TinyGFXText`) and the graph use different rows of the panel. The graph's bytes come from its bar heights as
  they go out, 16 at a time, so it needs no buffer beyond the 63 heights.
