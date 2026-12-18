# TimerResource

[日本語](README.ja.md)

An advanced timer-ownership example for library authors: acquire a timer, set its base and attach an update ISR.

## Hardware and connections

Connect a UART monitor; no GPIO wiring is needed.

## Steps and expected results

Logs show `TIM lease: active` or `lost` and update counts. Failed acquisition or setup does not report active.

## API and processing flow

Acquire with `ch32rv_timer_try_acquire()`, then call `ch32rv_timer_apply_base()`, `ch32rv_timer_attach_update_interrupt()` and `ch32rv_timer_start()`. Check lease validity too.

## Adapting the example

The ISR only counts. `onQuiesce()` runs synchronously and must not re-enter timer management. Prefer [Timing](../../01.Basics/Timing/README.md) for ordinary periodic work; see the [timer design contract](../../../../../docs/dev/timer-design.ja.md) (Japanese) for low-level use.

## Related documentation

- [Sketch](TimerResource.ino)
- [Basic example setup and index](../../README.md)
- [Example guide](../../../../../docs/guide/examples.md)
- [Sketch composition guide](../../../../../docs/guide/sketch-guide.md)
