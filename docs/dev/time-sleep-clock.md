# How time, sleep and clocks work

[日本語](time-sleep-clock.ja.md)

The rules shared across features by sleep and wake-up, the clock (RTC and BKP), timer input, HSE and TouchKey.
Per-series quirks (sleep flags, RTC register differences and so on) are in [Chip caveats](../reference/chip-caveats.md),
flash writes in [Saving to flash](../guide/flash-store.md), and lending of TIMs in
[The timer resource contract](timer-design.md); those are the sources of truth.

## 1. Rules that apply to everything

The rules of [ADR-0016](../adr/0016-execution-model.md) and [How to structure a sketch](../guide/sketch-guide.md) apply
to these features as well.

- **Queries only observe.** `read()`, `getCount()` and `available()` do not advance anything behind the scenes.
- **No waiting.** Requests are tried, the object holds the result, and the user comes to fetch it.
- **User functions run inside `deliverEvents()`.** The exceptions are only functions the user hands over as interrupt
  functions, as with `attachInterrupt()` (`timerAttachInterrupt()`, the `CH32RV.setAlarm()` callback).
- **Background work is registered in `begin()`** (`ch32rv_service`). Users do not have to write `maintain()`.
- **0 B when unused.** No permanent registration tables or reserved RAM. Sleep and pin wake-up are in separate files,
  and calculations are 32-bit (on V003 a 64-bit division alone added 2.4 KB).
- **Names match ESP32 only when the meaning matches.** No headers with ESP names (`esp_sleep.h` and the like).
- **Builds succeed even on series without the capability.** `begin()` and friends return false at run time.

## 2. The ladder of time

Timing is thought of in the following steps, and a lower step is not used when a higher one is enough. Lower steps are
more precise but use resources (TIMs, interrupts) and narrow what can be written.

| Step | Mechanism | Precision | Context |
|---|---|---|---|
| 1 | Check SyncKit's `Deadline` / `Period` in `loop()` | Depends on how soon `loop()` comes back (ms). When late, folds into one, and `missed()` tells how many | Normal |
| 2 | Wake TaskKit's `Work` with `wakeOn(Deadline)` / `wakeEvery(Period)` | As step 1 | Normal (inside `runOnce()`) |
| 3 | `timerBegin()` (the arduino-esp32 3.x shape, `CH32RVHwTimer.h`) and Ticker | µs (shifted by interrupt latency) | Interrupt |
| 4 | Hardware does it directly: PWM, `tone()`, Servo, `CH32RVTimerInput`, ADC triggers | Clock cycles | None |
| While asleep | AWU, RTC alarm, LPTIM | Depends on the slow clock | Only a wake-up source |

## 3. Clock (HSE)

- HSE is chosen with the Clock Source menu (`clocksrc`: `internal` / `crystal`). Each CPU Clock entry carries the PLL
  values of the HSE row (`_HSE` in device-data's clock_configs.csv). This menu is the source of truth for the HSE
  frequency, and USB HS's `hseHz` and Ethernet's HSE default use the same value.
- `SystemInit()` waits about 10 ms for the crystal to start. If it does not, the chip runs on the same entry's HSI
  values. `CH32RV.getClockSource()` tells which is running.
- The core's SysTick restores the clock with `SystemInit()` as soon as it differs from the chosen configuration (against
  debuggers, `ch32rv_clock_is_ours()`). A clock that fell back to HSI on waking from sleep is restored the same way.
- There is no API to switch the clock while running.

The HSE start-up measured on the bench boards (HSEON to HSERDY) is 0.9-2.5 ms, and waking from stop adds this time. The
crystal frequency differs by board (8 MHz on V307, V203, L103, V103, V205; 24 MHz on V003, V006; 25 MHz on H417). X035 has
no HSE.

## 4. Time sources

- `millis()` counts SysTick's 1 ms interrupts, and `micros()` adds the SysTick counter. SyncKit's `Deadline` / `Period`
  use `millis()`.
- **On series with an RTC, `time()` / `gettimeofday()` read the RTC**, and `settimeofday()` writes it. The time survives
  resets and standby (while power or VBAT is present). On series without an RTC, `millis()` is widened to 64 bits and the
  `settimeofday()` offset is added. SNTP (NetworkTime) sets it with `settimeofday()`.
- The RTC counter is UNIX seconds. With LSI, the first start measures LSI for 50 ms to make 1 Hz, and leaves the divider
  value and a mark in BKP. Sub-second time comes from the divider counter, and the sub-second part of `settimeofday()` is
  matched with an offset remembered in BKP (the divider counter cannot be written). The clock source is the RTC Clock
  menu (LSI / LSE). LSI is off by a few %, so LSE is recommended for keeping time.

**`millis()` across sleep.** `millis()` advances by as much elapsed time as could be measured: with the RTC on series
that have one, and on AWU series by measuring AWU's rate against HSI before sleeping. On a wake-up with unknown elapsed
time (woken by a pin with no clock running) it does not advance, and the time domain (`CH32RV.getTimeDomain()`) moves on
by one. Users and libraries learn from the domain change that deadlines cannot be judged. Unknown elapsed time is not
filled in with estimates.

## 5. Sleep

| Tier | API | RAM | After waking | Closest on ESP32 |
|---|---|---|---|---|
| idle | (WFI; every clock runs) | Kept | Continues at the next interrupt | Automatic CPU wait |
| Light sleep | `CH32RV.lightSleep()` | Kept | Returns from the call | light sleep |
| Deep sleep | `CH32RV.deepSleep()` | Lost (`keepRamInDeepSleep()` keeps part of it) | From `setup()` | deep sleep |

- **The tier is set by whether RAM is kept, not by the mode's name.** `lightSleep()` is the deepest mode that keeps RAM
  (standby on V003 and X035, stop on V307).
- **`deepSleep()` means "start from `setup()` on waking" on every series.** On series without a mode that returns
  through reset (V003, X035, X3x5, H41x), it sleeps in the deepest sleep and restarts in software on waking. The wake-up
  reason is carried across the restart in a `.noinit` record.
- **Standby keeps RAM only for the one sleep that asked.** `keepRamInDeepSleep()` writes PWR_CTLR's bits 16 / 17, reads
  them back and returns `false` when they did not take (V103 has none, and some V30x chips do not take them; it is not
  decided by part number). What is kept is up to 32 KB from 0x20000000, and `.noinit` is at its start. The bits stay set
  after the wake from standby, so `deepSleep()` clears them before standby unless asked. Ordinary variables are
  initialised at startup, so `CH32RV_NOINIT` marks what to keep. The RAM's low-voltage form (RAMLV) is not used: it
  works only with LPDS, and a V203 did not wake from standby with LPDS set.
- **No automatic sleep.** An idle `loop()` is not taken to mean sleeping is fine. The user finishes their work before
  calling, and sets the sleep length from what remains of a `Deadline`
  (`enableTimerWakeup(deadline.remaining() * 1000)`).
- **Wake-up sources.** `enableTimerWakeup()`, `enablePinWakeup()`, `enableExtiLineWakeup()`, `enableAlarmWakeup()`. The
  reason is `getWakeupCause()`. WFI repeats until the chosen wake-up source arrives (another interrupt arriving just
  before sleeping makes the first WFI return at once).
- **The fraction under a second** is waited out in a normal WFI with SysTick running (only V103 waits awake; see
  chip-caveats).

Wake-up sources and series:

| Source | Series |
|---|---|
| Pin (EXTI) | Every series |
| AWU | V003, V00x, M030, X035 |
| RTC alarm | V103, V20x, V205, V30x, V4x7, L103 / M103, X305 / X315, H41x |

**WDT and sleep.** A running IWDG cannot be stopped (there is no stop key, turning off LSI does not stop it, and the
option bytes have no bit to stop it during sleep). So during `lightSleep()` it is made to look stopped (the same meaning
as Zephyr's `WDT_OPT_PAUSE_IN_SLEEP` and STM32's IWDG_STOP). Just before sleeping the WDT period is stretched to the
maximum, and a longer sleep wakes early, only feeds it and sleeps again (a few instructions in the core; neither
background work nor user functions run). On waking it goes back to the user's period and is fed. `deepSleep()` with the
WDT enabled sleeps the same way and then restarts; with it disabled, real standby is used. The IWDG period with the
divider and reload at their maximum was 28.8 s on V307 and 9.2 s on V003.

**How accurate the sleep length is** depends on the clock. RTC series were within 0.5 % of the PC's clock. On AWU
series the clock rate differs between awake and asleep: V003 was within 0.1 %, X035 slept 3 % long and V006 10 % short
(no other clock runs during sleep, so the rate during sleep cannot be measured).

## 6. RTC alarm and BKP

- There is no RTC class of our own; as on ESP32, the POSIX time functions are used. The alarm is
  `CH32RV.setAlarm(time_t | struct tm, callback)`, `clearAlarm()` and `getAlarm()`. RTCZero's per-field match masks are
  for RTCs with a calendar and do not suit this RTC (a 32-bit seconds counter and one compare register). The callback
  runs once inside the interrupt (within 1 s after the time).
- There is one compare register, so sleep and the sketch's alarm share it (`ch32rv_rtc_alarm.c`). Sleep uses the earlier
  of its own end and the sketch's alarm, and restores the sketch's on waking. If that has already passed when restored,
  the interrupt is made pending and the callback is called in the same interrupt. With `enableAlarmWakeup()`, if the
  alarm comes first the wake-up reason is `CH32RVWakeupCause::Alarm`.
- BKP: the core uses DR1-DR4 and gives DR5 and up to the sketch (`getBackupRegister()` / `setBackupRegister()` /
  `getBackupRegisterCount()`, STM32duino's names). V103, V205 and L103 / M103 have 10, as the RM says. For V20x, V30x and
  V4x7 the RM only says "up to 42", so a pattern is written to DR42 and read back to decide (the original value is
  restored). H41x and X3x5 use 16 words in `.noinit` (with a check word; 0 after power loss). The low 10 bits of DR4 are
  the `settimeofday()` offset, and the top bit marks entering standby with an alarm.
- On the RTC's first start, the backup domain is reset only when RTCSEL selects something other than LSI (after power-on
  it is 0, so no reset). Otherwise BKP written before `time()` would be lost.

## 7. Resource ownership

| Resource | How it is held |
|---|---|
| TIM | Leases ([The timer resource contract](timer-design.md)). Input capture, the encoder and `timerBegin()` borrow with `TryAcquire`; if they cannot, `begin()` is false (`timerBegin()` returns NULL). On release, the core's `stop_hardware()` also clears the slave mode (SMCFGR) |
| ADC | `analogRead()` and `touchRead()` use it briefly and give it back. Do not call them while AdcStream is running |
| EXTI lines | One owner per line. Pin wake-up uses the same lines. Lines other than GPIO (RTC alarm, PVD, USB wake-up) belong to the core |
| RTC and BKP | Held by the core (the source of `time()`). BKP is split as in 6 |
| Flash | The storage area is reserved by the linker ([Saving to flash](../guide/flash-store.md)) |

## 8. Timer input (CH32RVTimerInput)

- `CH32RVPulseCapture` uses PWM input mode (IC1 and IC2 from TI1, slave reset mode) to get the period and high time
  without interrupts. `read()` returns the latest period. The lowest measurable frequency is set in `begin()`, and that
  sets the resolution.
- `stalled()` is "true from an overflow until `read()` returns a period", because with a signal just slower than
  `minHz`, overflows and rising edges alternate, and the flag alone cannot tell stopped from slow.
- `CH32RVEncoder` has ESP32Encoder's names (`attachFullQuad()`, `attachHalfQuad()`, `getCount()` (64-bit),
  `clearCount()`, `setCount()`, `pauseCount()`, `resumeCount()`, `setFilter()`). Counts beyond 16 bits are kept by the
  update interrupt. There is no user callback.
- `CH32RVInputCapture` keeps every edge. The interrupt queues them, or hands each edge to a callback.
- The pin can be a channel on any route the chip has (the default pin, a remap target, per-pin AF;
  `ch32rv_timer_pad_find`). `CH32RVPulseCapture` and the encoder need CH1 or CH2 (slave reset and encoder modes connect
  to these two); `CH32RVInputCapture` takes any channel. On a pin without a timer, `begin()` / `attach*()` are false.
- If `analogWrite()`, `tone()` or Servo later take the timer, the object stops (`read()` is false, `getCount()` keeps the
  last value, `isAttached()` is false). During stop and standby the timer stops too, and counts are lost.
- The timer reads the pin level even with the pin left as a GPIO output (also on V205, X315 and H417, which choose AF per
  pin). Tests can measure their own output without wiring.
- **Issuing UG with the counter stopped does not reset the counter to 0** (the prescaler value is loaded; unlike STM32).
  `ch32rv_timer_apply_base()` writes 0 to the counter.

## 9. TouchKey

`touchRead(pin)` returns the raw number, as on ESP32 (not normalised). On every series the value increases when touched
with a finger. `touchSetCycles()` sets the charge time. There are four measuring methods by series (`wiring_analog.c`).

| Series | Method | Default |
|---|---|---|
| V006 / V007 / M007, X035, V20x / V30x, L103 / M103, H41x | TKey overlaid on ADC1. Bit 24 of CTLR1 turns the conversion into charge and discharge, and the value is proportional to the charge time | A charge time that puts an unconnected pin around half the range (X035 0x30, V006 0xC, V20x / V30x 0x4; on L103 200 ns and on H41x 500 ns converted to ADC clocks / HCLK) |
| V205 | A dedicated TKEY block. Charges with a 35 µA current source for a fixed time and converts with the ADC | 500 ns |
| V103 | TKEY_V. Counts the pin's oscillation over one period (500 µs or 1 ms). Touching lowers the count, so it returns 16383 minus the count | — |
| V002-V005 (no TouchKey) | Samples the middle of the RC slope made by the pin's internal pull with a short-sample-time ADC. Takes rising and falling alternately and returns the difference, cancelling shifts in the whole pin's voltage (a hand touching GND, USB noise) | 16 rising and 16 falling. 0.2-0.5 ms each |

- Only when measuring with TKey is the sample time set to the shortest and the external trigger (EXTTRIG) dropped. With
  `analogRead()`'s longest sample time only 0 or 4095 come out.
- On V002-V005 each conversion start is aligned to the same ADCCLK phase. Without it, the spread grows 10-20 times.
- With L103 at 8 MHz, the shortest charge (1 clock, 250 ns) puts an unconnected pin at the top (4095).
