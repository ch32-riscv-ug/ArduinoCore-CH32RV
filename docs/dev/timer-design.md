# The timer resource contract

[日本語](timer-design.ja.md)

## Scope

`analogWrite()`, `tone()`, `Servo`, the user-facing timer API (`timerBegin()` and friends, `CH32RVHwTimer.h`) and the
bundled libraries (CH32RVTimerInput, CH32RVTimerOutput, Ticker and others) use the TIMs through the resource manager in
`CH32RVTimer.h`. SysTick is reserved for the time base of `millis()` / `micros()` / `delay()` and is not lent out like
the TIMs.

## Units of ownership

- Channel 0 (`CH32RV_TIMER_WHOLE`) is exclusive ownership of the whole timer
- Channel 1 and up are ownership of a capture/compare channel
- Several channels can share the base counter only when prescaler, reload and control match exactly
- The update interrupt has a single owner per timer
- The capture/compare interrupt (`ch32rv_timer_attach_channel_interrupt()`) also has a single owner per timer and needs
  a lease on the whole timer. Advanced timers use the CC vector (`CH32RV_TIMER_CC_TABLE`); the others share the update
  vector, and the channel callback is called first

The generated `CH32RV_TIMER_TABLE` is the source of truth for each series' timer capabilities. Libraries do not hard-code
timer numbers or register addresses; they ask `ch32rv_timer_capability*()`.

## Pins and routes

The variant's `CH32RV_TIMER_PADS` (every route in device-data) is the source of truth for the pads a timer channel,
complementary output (CHxN) or break input (BKIN) can reach. `ch32rv_timer_pad_find(pin, roles, n, &pad)` returns the
n-th way a pad is reached (timer, channel, role, route), and `ch32rv_timer_pad_connect()` selects the route: on series
with one AFIO field per timer it is the timer's remap value (every pad of that timer moves); on V205, X305/X315 and H41x
it is the per-pad AF number. The core absorbs the series differences in these two and `ch32rv_timer_pads_together()`
(whether two pads can be connected at once), and libraries do not split on the series with `#if`. The ways a pad is
reached are ordered: the pad's default PWM (`CH32RV_PWM_PIN_TO_*`) first, then routes without remap, then by channel, then
the smaller timer.

## Acquiring

`ch32rv_timer_try_acquire()` fails when it conflicts with an existing owner, and changes nothing.
`ch32rv_timer_takeover()` looks for a compatible free resource first, and only when there is none stops the existing
owner and takes it.

An owner that is taken over gets its `quiesce` callback, and the old lease becomes invalid through a generation mismatch.
A library holds a valid lease before touching registers and calls `ch32rv_timer_release()` when it is done.

The manager does not copy the owner (`CH32RVTimerOwner`); it keeps a pointer. The owner object must stay valid for the
whole lease and lives in a static object or a member of the library's instance (not a local variable). Because it is not
copied, the state of V003's two timers takes 112 B.

## Size

The update interrupt (`ch32rv_timer_attach_update_interrupt()`, the dispatch, the TIM vectors) lives in
`ch32rv_timer_irq.c` and is linked only into sketches that attach one. A sketch with only `analogWrite()` does not get it.
A V003 sketch with one `analogWrite()` is 2756 B flash / 632 B RAM (the empty sketch is 728 B / 520 B). The
capture/compare interrupt (`ch32rv_timer_cc.c`), the pad table (`ch32rv_timer_pad.c`) and the user-facing timers
(`ch32rv_hw_timer.c`) are likewise linked only into sketches that use them.

Unused features add no size. A function-like macro in Arduino.h dispatches `analogWrite()` on pins known at compile time
(`__builtin_constant_p` and the variant's `CH32RV_PWM_PIN_TO_*`).

- A constant pin with a default PWM goes to `ch32rv_pwm_default()` (wiring_pwm.c). Neither the pad table nor route
  switching comes in. V003's Fade is 2552 B / 220 B
- Remapped pins, CHxN pins and pins known only at run time go to `analogWrite()` (wiring_pwm_any.c). The table, route
  selection and stopping a displaced pin come in. This file and ch32rv_timer_pad.c replace the weak functions of
  wiring_pwm.c (`ch32rv_pwm_make_room`, `ch32rv_pwm_slot_of`, `ch32rv_timer_route_set`)
- `pulseIn()` stays a software loop on every pin. Timer capture comes in only for sketches that choose to call
  CH32RVTimerInput's `timerPulseIn()` (about 2 KB on V003, the whole timer manager)

`&analogWrite` remains a function.

## Rules for the Arduino API

- `analogWrite()` acquires the pad's timer channel. Of the ways the pad is reached, it uses the first that leaves running
  PWMs alone, and otherwise the first. When a channel or route moves to another pad, the previous pad's PWM stops and
  goes Low. TIM4/TIM5 used by tone/Servo are not used (`CH32RV_PWM_TIMER_MASK`)
- `timerPulseIn()` (CH32RVTimerInput) politely borrows the whole timer for the capture when the pad is a timer channel and
  the timer is free, then gives it back. If it cannot borrow, it uses `pulseIn()` (software)
- `timerBegin()` politely borrows a free timer with channels, highest number first. Ticker uses one of them for all
  Tickers
- `tone()` toggles any pad, so it acquires the whole timer and the update interrupt
- `Servo` drives every servo in turn from one timer interrupt
- `tone()` / `Servo` search the given preferred timer, a compatible free timer and any other free timer in that order,
  and finally take over the preferred timer

The Arduino API stays last-caller-wins as before, and a feature that loses its resource returns the pin to a safe stopped
state. A library that cannot tolerate conflicts uses `TryAcquire` and reports the failure to its user.

## Using registers directly

`register_base` can be used for timer features the public API does not cover, but only while holding a valid lease.
Bypassing the resource manager is not guaranteed to work, because `analogWrite()`, `tone()` and `Servo` reconfigure the
same timer.
