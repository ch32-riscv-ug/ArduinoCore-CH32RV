# SoftPWMFade

[日本語](README.ja.md)

With [SoftPWM](../../README.md), an LED on any pin fades up over a second and down over a second - also on a pin no timer's PWM reaches.

## Wiring

A board with `LED_BUILTIN` runs as it is. Otherwise wire an LED through a resistor (330 Ω-1 kΩ) from the `PIN_A0` pin (or `PIN_WIRE_SDA` where there is none) to GND. For another pin, change `LED`.

## Operation

After upload the LED brightens over 1 s, stays 0.5 s, dims over 1 s, and so on.

## API and adaptation

- `SoftPWMBegin()` takes a timer (false when none is free). `SoftPWMSetFadeTime(pin, up, down)` sets the time from 0 to 255 and back, and `SoftPWMSet(pin, value)` moves to the value over that time.
- 60 Hz and 256 steps by default; about 15 thousand interrupts a second. Where hardware PWM (`analogWrite()`) reaches the pin, it is more exact and costs no CPU.

See [build rules](../../../../docs/dev/examples-build-rules.md) and [upload routes](../../../../docs/guide/upload-routes.md).
