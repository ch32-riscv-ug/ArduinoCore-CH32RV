# UIAPduinoProMicro

[日本語](README.ja.md)

Blink the UIAPduino Pro Micro's LED through `LED_BUILTIN`, which the board definition names (PC0, printed 2, on the CH32V003 V1.4; a UIAPduino with another chip names its own, such as PC3 on the V006 boards). A USB cable alone uploads it.

## Hardware and connections

A UIAPduino Pro Micro CH32V003 V1.4 and a USB cable. Select the board "UIAPduino Pro Micro CH32V003 V1.4"
and the board's USB port (the HID bootloader), then upload.

## Uploading

- **The factory bootloader is entered by hand every time:** pick the port `ch32rv-bootloader://WAIT_FOR_BOOT`, press
  Upload, and once it waits, plug the USB in with RESET held and let go as soon as it is in. The upload goes to the
  bootloader (`1209:b803`) when it appears ([UIAPduino HID uploads, Japanese](../../../../../docs/uiapduino-hid-upload.ja.md)).
  The factory bootloader stays only after a reset on the RESET pin, so the IDE cannot enter it without RESET.
- **Uploading automatically (no RESET) needs the bootloader updated:** upload the example
  [SoftUsbBootloader](../../../../CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.md) once with its default `IMAGE` (`image_uiapduino_softreboot`), by the steps above,
  to replace the bootloader with this core's (softreboot); with a debug probe, Tools > Burn Bootloader puts it in too.
  Then, while the running sketch drives [SerialSoftUSB](../../../../CH32RVSoftUsbDevice/README.md), pick the port
  `ch32rv-hid://<USB position>` "HID serial" and press Upload (ch32rv asks the sketch to go into its bootloader, then
  writes).
- **This sketch does not drive the USB.** Even with the bootloader updated, the next upload to a board running it needs
  the RESET steps above. A sketch you want to keep uploading automatically carries SerialSoftUSB (for instance
  [SoftUsbEcho](../../../../CH32RVSoftUsbDevice/examples/SoftUsbEcho/README.md)).

## Steps and expected results

The on-board LED flashes twice, briefly, then pauses, over and over.

## About this board's USB

The board's USB belongs to the bootloader that uploads sketches. CH32V003 has no USB peripheral, so while a
sketch runs the USB does nothing unless the sketch drives it. `Serial` is the UART and never reaches USB; to talk
over USB, use [SerialSoftUSB](../../../../CH32RVSoftUsbDevice/README.md) (software USB on the GPIO, experimental).
Otherwise add one of these:

- **UART:** wire a USB-UART adapter to TX = 15 (PD5), RX = 16 (PD6) and GND, and use `Serial.begin(115200)`.
- **The debug wire:** a WCH-LinkE on SWIO (11 = PD1) and GND reads `SerialSDI` or `SerialDMSeq` with no
  UART wiring ([debug output, Japanese](../../../../../docs/debug-output.ja.md)).

## Board pins

The printed numbers (0 to 17), `D0` to `D17` and the pad names (`PC0`, ...) all reach the same pads.

| Function | Printed number / pad |
|---|---|
| LED | 2 / PC0, active High |
| UART | TX 15 / PD5, RX 16 / PD6 |
| I2C | SDA 3 / PC1, SCL 4 / PC2 |
| SPI | SCK 7 / PC5, MISO 9 / PC7, MOSI 8 / PC6 |
| ADC | A0 = 1 / PA2, A1 = 0 / PA1, A2 = 6 / PC4 |
| A PWM pad | 12 / PD2 |
| Kept by the board | USB 13 / PD3 and 14 / PD4 (the bootloader), SWIO 11 / PD1, RESET 17 / PD7 |

Leave the pads the board keeps alone, so it can still be uploaded to and recovered. The maker's SPI NSS
alternatives (PC1 / PC0) are I2C's SDA and the LED; use a free GPIO such as 5 / PC3 for SPI's CS.

## Related documentation

- [Sketch](UIAPduinoProMicro.ino)
- [SoftUsbBootloader](../../../../CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.md) (swapping the bootloader from the board alone)
- [Basic example setup and index](../../README.md)
- [Example guide](../../../../../docs/examples.md)
- [Sketch composition guide (Japanese)](../../../../../docs/sketch-guide.ja.md)
