# PiocDht

[日本語](README.ja.md)

A DHT11 / DHT22 (AM2302) temperature and humidity sensor read by the PIOC. `dht.S` sends the start pulse and takes the
sensor's 40 bits on IO0. The main core neither waits for them (about 5 ms with a DHT22, 25 ms with a DHT11) nor turns
its interrupts off, and its interrupts cannot spoil a reading.

## What you need and wiring

A chip with a PIOC (X035 / X033, V205, H41x) and a DHT11 or DHT22. The sensor's data pin to IO0's pad (the sketch's
`IO0_PIN`: PA0 on CH32H417, PC7 on CH32X035, PC18 on CH32X033 (SWD's too), PB10 on CH32V205), a pull-up of 4.7 to 10
kOhm from it to 3.3 V (many modules have one), the supply at 3.3 V, GND shared.

For a DHT11, set `IS_DHT11` to true.

## Operation and expected result

Serial at 115200 baud shows `23.4 C  45.6 %` every 2.5 seconds. `no sensor` means nothing answered the start pulse,
`broken off` an answer that stopped in the middle, `checksum error` bytes that do not add up.

## API and flow

- `startReading()` gives the start pulse's milliseconds (d0: 2 for a DHT22, 20 for a DHT11) and the turns that make a
  microsecond (d1, worked out from `CH32RVPioc::clockHz()`), then `command()`. `loop()` looks at `done()` and does
  other work meanwhile.
- The PIOC pulls the line low with the pad an output 0 and lets it go with the pad an input. It then waits for the
  sensor's answer, and for each bit looks at the line 45 us after it rises: a 0 is high for about 26 us, a 1 for 70.
- `result()` is 0 with the five bytes in d8 .. d12, 1 for an answer broken off.
- Without a sensor the PIOC waits on, so after 100 ms the sketch calls `begin()` again to stop it.
