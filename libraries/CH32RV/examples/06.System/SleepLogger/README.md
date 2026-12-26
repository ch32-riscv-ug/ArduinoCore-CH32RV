# SleepLogger

[日本語](README.ja.md)

The basic shape of a battery-powered sensor: every 10 seconds it measures the supply voltage and prints it on `Serial`, and sleeps in between with `CH32RV.lightSleep()`. It needs nothing but a UART connection and runs on every series.

## Operation

After a reset it waits 3 seconds, then prints a line every 10 seconds.

```
Awake for 3 s (upload now if you want to), then measuring
3 s: supply 3298 mV
13 s: supply 3301 mV
23 s: supply 3301 mV
```

With an ammeter in the board's supply you can see the current drop between the lines. CH32M030 cannot measure its supply and prints 0 mV.

## API and what to watch when you change it

- `enableTimerWakeup(µs)` sets when to wake, `lightSleep()` sleeps. The sketch goes on at the line after `lightSleep()`, with its variables and pin states kept.
- Add `enablePinWakeup(pin, LOW)` and a button wakes it too; `getWakeupCause()` says which it was.
- Read `analogRead()` or an I2C sensor instead of the voltage and you have a data logger. Switching the sensor's supply with a pin saves more.
- The interval is off by the error of the internal low-speed clock.
- **Keep the `delay(3000)` at the start.** A debug probe may not be able to connect to a sketch that sleeps most of the time; the 3 seconds after a reset are when you can upload.

## Before running

Choose the board and the exact Part Number. The log is on the hardware `Serial` at 115200 baud, 8N1. Connect the adapter's RX to the board's TX, its TX to the board's RX, and join the grounds. Match the I/O voltage. How to choose between the kinds of sleep is in [Sleep and time](../../../../../docs/guide/low-power-and-time.md).

The generated `sketch.yaml` holds the build profiles. A successful build does not check the wiring or the behaviour on a board. See also the [build rules](../../../../../docs/dev/examples-build-rules.md) and [upload routes](../../../../../docs/guide/upload-routes.md).
