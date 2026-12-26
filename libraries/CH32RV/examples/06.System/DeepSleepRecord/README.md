# DeepSleepRecord

[日本語](README.ja.md)

Wakes every 2 seconds, measures the supply voltage once and goes back to `CH32RV.deepSleep()`. The readings stay in RAM through the sleep, and every tenth time they are printed together. It needs nothing but a UART connection.

## Operation

After a reset it waits 3 seconds and starts measuring. About every 20 seconds these two lines appear:

```
3298, 3301, 3301, 3298, 3301, 3301, 3301, 3298, 3301, 3301 mV
Starting afresh; awake for 3 s (upload now if you want to)
```

The first set may go on from readings an earlier run left. V103 and some V30x chips cannot keep their RAM: they print `This chip cannot keep its RAM in deepSleep()` and stop. CH32M030 cannot measure its supply and prints zeros.

## API and what to watch when you change it

- The startup leaves variables marked `CH32RV_NOINIT` alone. Waking from `deepSleep()` starts at `setup()`, and every other variable is back at its initial value.
- **Always check the marker.** After a power-on the variables can hold anything. When you change the structure, change the marker's value too, so that you never read what an older sketch left.
- `CH32RV.keepRamInDeepSleep()` is for the next `deepSleep()` only: call it again before every sleep.
- At most the first 32 KB of the RAM are kept, and the sleep takes a little more current.
- A power cut loses the values. For those that must outlive it, use [saving to flash](../../../../../docs/guide/flash-store.md).
- To measure at short intervals, [SleepLogger](../SleepLogger/README.md) (`lightSleep()`), which keeps every variable, is simpler.

## Before running

Choose the board and the exact Part Number. The log is on the hardware `Serial` at 115200 baud, 8N1. Connect the adapter's RX to the board's TX, its TX to the board's RX, and join the grounds. Match the I/O voltage. How to choose between the kinds of sleep is in [Sleep and time](../../../../../docs/guide/low-power-and-time.md).

To upload again, start within the 3 seconds it is awake; if you miss them, upload while resetting the board.

The generated `sketch.yaml` holds the build profiles. A successful build does not check the wiring or the behaviour on a board. See also the [build rules](../../../../../docs/dev/examples-build-rules.md) and [upload routes](../../../../../docs/guide/upload-routes.md).
