# DvpFrameInfo

[日本語](README.ja.md)

Frames from a camera sensor on the DVP: 160 x 60 pixels of RGB565 on 8 data lines (320 PCLK cycles a row). Once a second the sketch takes a frame and prints whether it came whole, its row count, a checksum and the first row's first 16 bytes.

## What you need

- A CH32V307 / V317, V407 / V467 or CH32H41x board with the DVP pads brought out
- A camera sensor with a parallel output (OV7670 and the like), already clocked and set to 160 x 60 RGB565 by your own code (its XCLK and its registers over SCCB / I2C are not part of this sketch)

## Wiring

| Sensor | Board |
|---|---|
| PCLK, HREF (HSYNC), VSYNC | the DVP's PCLK, HSYNC, VSYNC pads |
| D0-D7 | the DVP's D0-D7 pads |
| GND | GND |

The pads are the first of each signal in the variant's `CH32RV_DVP_PADS` that no signal before it took; to use others, call `dvp.setPins()` before `begin()`. On V307 / V317 / V407 / V467 D0 / D1 are PA9 / PA10, where `Serial` is: move `Serial` with the USART1 pin menu, or name other pads.

## What happens

It prints `320 x 60, 320 bytes a row`, then a line a second: `ok rows 60 sum ...` and 16 bytes. The sum changes with the picture.

## When it does not work

- `begin() failed`: no DVP on this board, or the pads are not the DVP's.
- `-- rows 0`: no VSYNC came in a second (the sensor is not running or not wired).
- `--` with another row count: the sensor's frame is not 60 rows of 320 PCLK cycles, or HSYNC / VSYNC have the other polarity (`dvp.setPolarity()` before `begin()`).

## Before you run it

The output is on the hardware `Serial` at 115200 baud, 8N1. The generated `sketch.yaml` has the build profiles. See also the [build rules](../../../../docs/dev/examples-build-rules.md) and the [upload routes](../../../../docs/guide/upload-routes.md).
