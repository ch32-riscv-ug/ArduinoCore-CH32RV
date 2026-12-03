# CH32RV

Three things live here: the **`CH32RV` object** for the chip as a whole, the
**examples for the core's own APIs**, and the **register-level escape hatch**.

## The `CH32RV` object (CH32RVSystem.h)

The role of `ESP.*` in the ESP32 core: what concerns the whole chip and has no
standard Arduino API.

```cpp
#include <CH32RV.h>

CH32RV.restart();                        // software reset (does not return)
CH32RV.getResetReason();                    // CH32RVResetReason::Software / _WATCHDOG / _PANIC (Stack Check reset on a stack overflow) / _DEEPSLEEP (woke from deepSleep()'s standby) ...
CH32RV.getResetReasonName();                // "software" and so on, for printing
CH32RV.releaseDebugPins();               // the debug pads (X035 PC18 / PC19, V003 PD1, ...) as ordinary pads until reset
CH32RV.debugPinsReleased();              // whether releaseDebugPins() has run since reset
CH32RV.wdtEnable(2000);                  // reset unless fed every 2 s
CH32RV.wdtFeed();                        // call it in loop()
CH32RV.wwdgEnable(20000, 10000);         // window watchdog: feed 10-20 ms after the last feed
CH32RV.wwdgFeed();
CH32RV.setBackupRegister(0, 42);         // 16-bit words that survive a reset (RTC families)
CH32RV.getBackupRegister(0);
CH32RV.setAlarm(time(nullptr) + 60, onAlarm);  // the RTC alarm, in time()'s seconds or a struct tm
CH32RV.getClockSource();                    // CH32RVClockSource::Hse / _HSI (Clock Source menu)
CH32RV.getRtcClock();                       // CH32RVRtcClock::Lse / _LSI / _NONE (RTC Clock menu)
CH32RV.calibrateHsi(&ppm);               // HSI against the LSE, HSITRIM set (also getHsiTrim() / setHsiTrim())
CH32RV.setClockOutput(CH32RV_MCO_HSI);    // HSI on the MCO pad (CH32RV_MCO_PIN); 0 stops it
CH32RV.setRtcCalibration(20);            // the LSE RTC 20 ppm slower (faster when negative); setRtcOutput(): 512 Hz on TAMPER
CH32RV.getVddMillivolts();               // supply voltage (mV), from the ADC's internal reference
CH32RV.getHeapSize();                    // the heap, and what malloc() can still hand out
CH32RV.getFreeHeap();
CH32RV.getStackSize();                   // the stack reserved (Stack Size menu) and what was left at its deepest
CH32RV.getMinFreeStack();                // (the latter with the Stack Check menu on; 0 when off)
CH32RV.getChipModel();                   // "CH32V003": the series built for
CH32RV.getCpuFreqMHz();                  // the CPU clock in MHz (F_CPU; as arduino-esp32's ESP.getCpuFreqMHz())
CH32RV.getSketchSize();                  // flash used, and what is left of the part's
CH32RV.getFreeSketchSpace();
CH32RV.getFlashChipSize();               // the silicon's flash, from its signature
CH32RV.getUniqueId();                    // 64 bits of the chip's unique ID
CH32RV.crc32(buf, len);                  // CRC-32/MPEG-2, on the CRC block where there is one
analogReadTemp();                        // die temperature (°C), NAN without a sensor (core)
analogReadVref();                        // the internal reference, on analogRead()'s scale (core)
```

- **There is no `wdtDisable()`.** Once running, the IWDG cannot be stopped,
  so a `disable()` that did not would be worse than none.
- **The watchdog can run from power-on.** Tools → Watchdog Auto Start → `On`
  has the core rewrite the option byte (USER's IWDG_SW, kept in flash across
  power-off) at boot, and the IWDG then runs from power-on at its default
  period (about 128 ms on V003). Set the period with `wdtEnable()` early in
  `setup()` and call `wdtFeed()` in `loop()`. `Keep chip setting` does nothing
  and leaves the chip as set. To go back, upload a sketch built with `Off`
  (the factory value): it sets the option byte back at boot. The menu is on
  V00x, M007, X033/X035, X305/X315, V20x, V205, V30x, L103/M103 and V407/V467.
- **The timeout is approximate.** The LSI it counts can be off by close to
  ±50 % by the datasheet; the conversion errs towards a timeout shorter than
  asked for.
- `wdtEnable()` **returns false** on CH32M030, which has no IWDG. CH32X033/X035
  have no LSI; their IWDG runs on HSI/1024 (46.875 kHz).
- **The window watchdog (WWDG)** is on every family. `wwdgEnable(timeoutUs, windowUs, earlyWarning)`:
  the chip resets unless `wwdgFeed()` comes within `timeoutUs` of the last feed, and (with a window) also
  when a feed comes before `windowUs` has passed. It counts PCLK1 / 4096 / 1-8 with 63 counts, so the
  longest timeout is short - `wwdgMaxTimeoutUs()`, about 43 ms at 48 MHz, 258 ms at 8 MHz - and
  `wwdgEnable()` returns false (starting nothing) beyond it. Both edges are exact to one count: the reset
  never comes after the timeout, and a feed is always allowed from `windowUs` on. `earlyWarning` runs in
  an interrupt one count before the reset: feed there, or record why. Like the IWDG it cannot be stopped.
  `getResetReason()` says `CH32RVResetReason::WindowWatchdog` for its reset, `CH32RVResetReason::Watchdog` for the
  IWDG's. Sleeps do not feed it: its clock stops in stop / standby, but the plain-WFI parts of a sleep
  (under a second on the RTC families, under 150 ms on M030) count.
- **Backup registers** are 16-bit words that survive a reset and standby: `getBackupRegisterCount()`,
  `getBackupRegister(i)`, `setBackupRegister(i, v)`, STM32duino's names, indexed from 0. They are BKP DR5
  and up (DR1-DR4 hold the RTC's settings): 6 words on V103, V205 and L103/M103, 6 or 38 on V20x, V30x
  and V4x7 (the part is asked whether DR42 exists), kept through a power cut by a VBAT battery. H41x and
  X305/X315 have no BKP data registers: there they are 16 words of RAM that no startup clears, with a
  check word - kept through every reset, zero again after power-up (`backupRegistersKeepPower()` says
  false). V003, V00x, M030 and X033/X035 have none (the count is 0).
- **The RTC alarm** (the RTC families). The calendar is POSIX's, as on arduino-esp32: `time()`,
  `localtime_r()`, `mktime()`, `settimeofday()`. `setAlarm(when, callback)` takes `time()`'s seconds or a
  `struct tm` in local time; the callback runs once, in the alarm's interrupt, within a second after
  `when` (the RTC counts whole seconds). One alarm: a new call replaces it, `clearAlarm()` drops it,
  `getAlarm()` says what is still to come (0 once it has run). `settimeofday()` keeps it at its wall time.
  `setAlarm()` returns false where there is no RTC. Why this shape: arduino-esp32 has no RTC alarm API
  (its calendar is POSIX time), and RTCZero's per-field setters and match masks fit a calendar RTC, not
  this one - a 32-bit seconds counter with one compare register. An absolute time in the units `time()`
  already uses is that register as it is; a repeating alarm is one `setAlarm()` in the callback.
- **`getClockSource()`** says HSE only when the Clock Source menu chose the crystal
  and it started. A crystal that does not start leaves the same CPU Clock on HSI
  (`F_CPU` unchanged, at HSI's accuracy).
- **`calibrateHsi()`** measures HSI against the RTC's LSE crystal and sets
  HSITRIM (0-31) to the nearest step (about 2 s). A step is 0.2-0.4 %, so
  what is left is within half a step (V203: step 12, +551 ppm; V103: step 16,
  +1654 ppm, 2026-11-18). False when the system clock is not HSI (Clock Source
  HSE) or the RTC does not count LSE (RTC Clock menu). X305 / X315 have no
  HSITRIM. LSI has no calibration call: the RTC measures it at its start and
  sets its prescaler.
- **`setRtcCalibration(ppm)`** makes the LSE RTC `ppm` slower (faster when
  negative): the prescaler in 30.5 ppm steps, BKP's CAL the rest in 0.95 ppm
  units (up to 121 ppm). CAL acts once every 2^20 pulses (32 s), so a short
  measurement may not show it. H41x, X305/X315 and V103 (whose CAL slows
  nothing, measured 2026-11-18) use the prescaler alone. Kept across resets.
  False when the RTC is on LSI (measured at its start instead).
  `setRtcOutput(CH32RVRtcOutput::Clock)` puts the RTC clock / 64 (512 Hz from
  the LSE) on the TAMPER pad (PC13); ALARM and SECOND the alarm or second
  pulse. Measure the error there and give it to `setRtcCalibration()`. H41x
  has none. Checked against an HSE crystal on V203 (CAL and prescaler), V103
  and H417 (prescaler).
- **`getRtcClock()`** says LSE only when the RTC Clock menu chose the 32.768 kHz
  crystal (LSE) and it started. One that does not start within 2 s leaves the
  RTC on the measured LSI as before. LSE drifts seconds a day at most, LSI can
  drift minutes. Most WCH EVT boards (V103, V20x, V205, V30x, L103, H417) and
  the nanoCH32H417 carry one on PC14 / PC15 (seen starting on the V103 EVT,
  the V203 bench board and a nanoCH32H417, 2026-11-18). Changing the menu
  clears the RTC's time and the BKP words (choosing the RTC's clock again
  takes a backup domain reset). X305/X315 have no LSE (their RTC counts LSI or HSE / 512, per the reference manual).
- **Voltage and temperature are computed from typical values.** The internal
  reference (Vrefint) is the datasheet's typical value, within a few percent.
  The temperature is uncalibrated and can be tens of °C off on some series
  (V103's datasheet gives V25 as 1.1-1.6 V). The sensor is on V103, V20x, V205,
  V30x, V407/V467 and L103/M103. M030 has no reference data and returns 0.
- **`getUniqueId()`** is UNIID1 | UNIID2 << 32: only these 64 of the 96 UID bits
  differ from chip to chip. It is not called `getEfuseMac()` because it is not a
  MAC address.
- **H41x** has `setVio18Millivolts()` / `getVio18Millivolts()` for the supply
  of the high-speed pins (1200, 1800, 2500 or 3300 mV); the VIO18 Supply menu
  sets it before `setup()` instead.

### Sleep (`lightSleep()` / `deepSleep()`)

ESP32's `esp_sleep_*` meanings, under `CH32RV` names.

```cpp
CH32RV.enableTimerWakeup(5 * 1000000ULL);  // wake in 5 s
CH32RV.enablePinWakeup(PA1, LOW);          // or when PA1 reads LOW (set the pin's mode yourself)
CH32RV.lightSleep();                       // returns on waking; RAM and pin states kept
CH32RV.deepSleep();                        // starts again from setup() (a software restart)
CH32RV.enableAlarmWakeup();                // or at setAlarm()'s time (RTC families)
CH32RV.enableExtiLineWakeup(CH32RV_EXTI_PVD); // or on an EXTI line that is not a pin (below)
CH32RV.getWakeupCause();                      // CH32RVWakeupCause::Timer / _PIN / _ALARM / _EXTI_LINE / _UNDEFINED
CH32RV.disableWakeup();                       // removes every wake source set
CH32RV.getTimeDomain();                       // moves on whenever unmeasured time was skipped
```

- **Supported families.**
  - V003, V00x, M030 and X033/X035, woken by the AWU. M030's AWU counts LSI / 51000, about 150 ms a count (no prescaler): a remainder under that is slept in a plain WFI, and the first sleep of a boot is up to 300 ms longer while it measures the LSI.
  - V20x, V205, V30x, V4x7, L103/M103, X305/X315 and H41x, woken by the RTC alarm; they sleep in stop. H41x's stop takes both cores: the V3F waits in it while the V5F runs the sketch; while the V3F runs (`loop1()`, a `startV3F()` function) there is no stop and the V5F waits as in a plain WFI - the clocks run and the current stays up, the wakeup time and `millis()` are right (measured 2026-11-22); return from the V3F's function first to sleep (and with the V3F build, the V5F is never started); its regulator stays in normal mode, as does X305/X315's. Its pin wakeup is not yet checked on a board.
  - V103 sleeps since 2026-11-18: its first `lightSleep(200 ms)` never returned because a plain WFI is not ended by SysTick on QingKe V3A, so the part under a second is waited out awake there (a trial sketch: 200 ms four times, 1.5 s once; the test cases wait for the probe's upload speed fix). H41x, V20x, V205, V30x and V407 were run; X305/X315 and M030 are built and not yet run.
  - `CH32RVSleepResult::Unsupported` remains for a family added later without its sleep.
- **On the RTC families `time()` is the RTC.**
  - It runs at 1 Hz from LSI, measured once (or from the LSE crystal with the RTC Clock menu), and the time survives resets and standby. After a power cut it starts again from 1970.
  - `settimeofday()` sets it, including through SNTP's `configTime()`.
  - BKP DR1-DR4 are the core's. H41x and X305/X315 have no BKP data registers: the core keeps them in RAM, which a reset keeps, so after a power cut with a VBAT battery their RTC starts again too. X305/X315 has no backup domain at all (its RTC's clock bits are in the RTC itself).
- **Nothing sleeps by itself.** Only these calls do. `Serial` finishes sending first.
- **`millis()` counts the sleep.** The AWU measures the time asleep, and the core adds it.
  - On the AWU families a pin wake part-way through cannot be measured. It adds nothing and moves `getTimeDomain()` on instead. The RTC families measure it with the RTC.
  - Accuracy (2026-10-28, one chip of each): V003 matched the wall clock within 0.1 %, X035 slept 3 % long, and V006 slept 10 % short. On those two the AWU runs at a different rate asleep than when it is measured awake.
- **The watchdog looks paused while asleep.** The IWDG cannot be stopped, so the core works around it:
  - just before sleeping it stretches the IWDG to its longest;
  - it wakes every half of that to feed it, and nothing else runs;
  - on waking it puts back the `wdtEnable()` setting.
- **`deepSleep()`** enters real standby (RAM lost, wakes through a reset) on the RTC families but H41x and X305/X315 (which have no standby) when only the timer or the alarm wakes it and the watchdog is off; `getWakeupCause()` then says `CH32RVWakeupCause::Alarm` when the alarm came first (the backup domain carries that), and the alarm's callback does not run (RAM was lost). Otherwise it sleeps like `lightSleep()` and then restarts. `getWakeupCause()` reads the cause across the restart.
- **Size.** 0 B unless used. On V003, timer sleep adds about 1.4 KB, and pin wakeups about 0.65 KB more.

The design and the measurements are in sections 4.3 and 5.1 of
[the design of the A features](../../docs/peripheral-a-design.ja.md) (Japanese).

### The CPU alone (`idle()`)

```cpp
CH32RV.idle(100);   // the CPU waits 100 ms; Serial reception, timers, PWM, DMA and USB run on
CH32RV.idle();      // until the next interrupt
```

- The CPU waits in WFI (the core's sleep; SLEEPDEEP cleared). The peripherals' clocks keep running, so reception, timers, DMA and USB carry on, and interrupts are served as they come and the CPU idles again: the meaning of STM32LowPower's / Arduino-LowPower's `LowPower.idle(ms)`.
- SysTick wakes the CPU every millisecond too, so the time is as exact as `delay()`'s.
- On V103 SysTick does not end a WFI, so it waits awake.
- selfsys::test_idle (a 1 kHz timer interrupt counted through a 200 ms idle) passes on V203, V103 and H417 (2026-11-23).

### The debug pads (`releaseDebugPins()`)

The debug interface's pads (X035's PC18 / PC19, V003's PD1, V20x / V30x's PA13 / PA14, ...) belong to
the debugger after every reset. To use them for I2C, SPI, a UART or GPIO, call
`CH32RV.releaseDebugPins()` first (it sets AFIO_PCFR1.SW_CFG to 100b). Without it, a route chosen by
those pins (`Wire.begin(sda, scl)`, `setPins()`, `setRoute()`) returns false.

Afterwards no WCH-Link or OEP probe can attach until the next reset: upload over USB (on X035, the
`ch32rv-app://` port or the serial port), or catch the chip right after a reset (`CH32RV_BOOT_HOLD_MS`).
On a chip with no USB upload, such as V00x, the debug wire is the only way in: power-cycle it and
upload during the boot hold. The core never does this on its own.

On a chip you upload over USB, keep a USB device running in a sketch that releases the pads
(`SerialUSB.begin()`: it carries the DFU runtime and gives the `ch32rv-app://` port and a serial port).
Release them with no USB device and nothing is left to upload the next sketch through but the board's
BOOT / DOWNLOAD key (it happened on the WeAct X035).

On X035 (WeAct, captured by a P4X probe, 2026-11-27), before the release the debug function held PC18
(SWDIO) low, so as I2C's SDA every address timed out (`endTransmission()` 5). After it, PC18 / PC19 as
GPIO (1 kHz, 500 Hz) and as I2C (100 kHz and 10 kHz, an absent address giving 2) came out right by
WireSkein's verdicts. I2C needs the bus's pull-ups (the probe lines' own in this check).

### Output speed (`setPinSpeed()`)

```cpp
pinMode(PA1, OUTPUT);
CH32RV.setPinSpeed(PA1, CH32RVPinSpeed::Low);   // slower edges (less noise)
```

- `LOW` (2 MHz), `MEDIUM` (10 MHz, what `pinMode(OUTPUT)` sets), `HIGH` (50 MHz; 30 MHz on V003). X305 / X315 have four steps in a SPEED register of their own (up to `VERY_HIGH`, pads 0-15).
- `pinMode()` and a peripheral's `begin()` set the pad's mode again: call it after them. False for an input.
- X033 / X035, M030 and V00x (V002 / V004 / V005 / V006 / V007) cannot choose an output's speed: always false there.
- selfsys::test_pin_speed (each step read back on PA1) passes on V003, V203, X315 and H417 (2026-11-23); V006 is n/a (2026-11-25).

### EXTI lines that are not pins, and the PVD

The PVD, the RTC alarm, the USB / ETH / LPTIM / comparator wake-ups: the EXTI lines
`attachInterrupt()` does not reach. arduino-esp32 has nothing like them, so the shape is this
core's (`setAlarm()`'s).

```cpp
CH32RV.attachExtiLine(CH32RV_EXTI_USBFS_WAKEUP, onWake);   // RISING (or FALLING / CHANGE)
CH32RV.triggerExtiLine(CH32RV_EXTI_USBFS_WAKEUP);          // the same interrupt from software (SWIEVR)
CH32RV.enableExtiLineWakeup(CH32RV_EXTI_USBFS_WAKEUP);     // and it ends a sleep (CH32RVWakeupCause::ExtiLine)
CH32RV.detachExtiLine(CH32RV_EXTI_USBFS_WAKEUP);
CH32RV.setLowVoltageDetect(3000, onLow);                   // VDD fell below the threshold at or above 3000 mV
CH32RV.clearLowVoltageDetect();                            // stops the PVD
CH32RV.isLowVoltage();                                     // below it now
```

- **The names.** `CH32RV_EXTI_<NAME>` is the line's number, defined only where the series has the line
  and a vector for it, so `#ifdef CH32RV_EXTI_PVD` tells and a line the series lacks does not compile:
  `PVD`, `RTC_ALARM`, `USBD_WAKEUP` (V20x), `USBFS_WAKEUP`, `USBHS_WAKEUP`, `USBHS2_WAKEUP` (V4x7),
  `USBPD_WAKEUP`, `USBPD1_WAKEUP` (M030), `USBSS_WAKEUP`, `ETH_WAKEUP`, `OSC32K_WAKEUP` (V20x D8 / D8W),
  `LPTIM_WAKEUP`, `LPTIM2_WAKEUP` (H41x), `COMP_WAKEUP`, `LVDS_WAKEUP` (V205), `I3C_WAKEUP`, `SWPMI_WAKEUP`,
  `USART_WAKEUP`. The table per series is `internal/ch32rv_exti_line.h`, from the reference manuals and the
  EVT (ch32-device-data has no EXTI line table yet). The AWU's line is the sleeps' own and is not offered.
- **The callback** runs in the line's interrupt on each edge; EXTI has no levels (`LOW` / `HIGH` are
  refused). The flag is cleared before it runs, so an edge meanwhile is not lost.
- **The RTC alarm's line** is shared with `setAlarm()` and the sleeps: the callback sees `setAlarm()`'s
  alarm (and any other), not the alarms a sleep sets for itself. The rising edge they need stays, and
  `detachExtiLine()` leaves the line on while they use it.
- **`enableExtiLineWakeup()`** keeps the line's callback (or attaches it without one) with the edge given.
  `deepSleep()` with a line is a light sleep and a restart, as with a pin.
- **The PVD** (`setLowVoltageDetect(mv, cb)`): the lowest threshold at or above `mv`, the highest when `mv`
  is above them all; it returns the threshold in mV. The callback runs on each fall below it - once at
  once when VDD already is. The levels are the datasheet's typical falling-edge values
  (`getLowVoltageLevel(i)`, generated from ch32-device-data): V003 2.7-4.2 V, V103 2.5-4.18 V, V20x / V30x
  2.31-3.21 V, V205 1.68-2.97 V, V00x 1.85-2.59 V, V4x7 2.81-3.1 V, L103 1.7-2.46 V, X035 2.1-4.0 V,
  X305 / X315 2.77-3.07 V. A warning, not ESP32's brownout reset: the chip keeps running. 0 (no PVD) on
  H41x (no PVD interrupt), M030 (no PVD) and V004 / V007 / M007 (no levels in the data).
- **Size.** 0 B unless used. Built only (2026-11-17); the self-test is `tests/instrumented/selfexti`.

### Utilities: CRC, random words, millivolts, RGB LEDs, interrupt priorities

```cpp
CH32RV.crc32(buf, len);                  // CRC-32/MPEG-2; ch32rv_crc32() in ch32rv_crc.h
ch32rv_random();                         // arduino-esp32's esp_random(): a 32-bit random word
ch32rv_fill_random(buf, len);            // and esp_fill_random()
analogReadMilliVolts(A1);                // arduino-esp32's: the pad's voltage in mV
rgbLedWrite(PA1, r, g, b);               // arduino-esp32's: one WS2812 / SK6812 LED on any pad
ch32rv_rgb_led_write(PA1, grb, n * 3);   // a chain of them in one frame
ch32rv_irq_set_priority(irqn, CH32RV_IRQ_PRIORITY(1));   // ch32rv_priority.h
```

- **CRC.** `CH32RV.crc32(data, len[, crc])` is the CRC block's CRC-32: polynomial 0x04C11DB7, from 0xFFFFFFFF,
  most significant bit first, no final XOR - the catalogue's CRC-32/MPEG-2 (`0x0376E6E7` for "123456789"; EVT
  CRC_Calculation's 32 words give `0x199AC3CA`). It is not zlib's / Ethernet's CRC-32 (`0xCBF43926`). Pass the
  last result as `crc` to go on with more data; any length and alignment. The block computes whole words on V103,
  V20x, V205, V30x, V4x7, L103 / M103, X305 / X315 and H41x (`CH32RV_HAS_CRC_HARDWARE`), 64 words at a time with
  interrupts masked so a handler may use it too; the tail and the other series go through a 16-entry table, with
  the same results. On H41x one core at a time. About 140 bytes on V003 when used.
- **Random words.** `ch32rv_random()` / `ch32rv_fill_random(buf, len)` are arduino-esp32's `esp_random()` /
  `esp_fill_random()` under this core's names (no `esp_` symbols here). On V30x, V4x7 and H41x (`CH32RV_RNG_BASE`)
  they come from the hardware generator, four of its raw words folded into each one (its raw words repeated
  and leaned to byte patterns on V307 and H417; `ch32rv_rng_read()` stays raw for Mbed TLS, which conditions it
  itself). Elsewhere - and if the generator ever reports an error that does not clear -
  they are a software mix of the chip's unique ID and the SysTick count at each call: different from chip to chip
  and run to run, but predictable, **not cryptographic** (`ch32rv_rng_read()` is the call that says false instead).
  `random()` / `randomSeed()` are left as Arduino defines them: without `randomSeed()` the sequence is the same every
  run, and `randomSeed(n)` repeats it - the Arduino reference documents both, and the series would otherwise differ
  in behaviour by whether they have a generator. arduino-esp32 instead feeds `random()` from the hardware until
  `randomSeed()` is called; here `randomSeed(ch32rv_random())` gets a different sequence each run on every series.
- **`analogReadMilliVolts(pin)`** (arduino-esp32's name). **The supply is measured on every call**: right before
  the pad is converted, the ADC converts its internal reference (Vrefint), and mV = Vrefint's typical mV x the
  pad's reading / Vrefint's reading - the same as working VDD out from Vrefint and scaling the reading by it, so
  VDD is never assumed. The only exception is M030, which has no Vrefint in the data: there VDD is taken as
  3300 mV. The reading carries the family's offset correction, as `analogReadCalibrated()`.
  - **Time per call: four conversions** (Vrefint twice and the pad twice: the first after a channel switch is
    thrown away) where `analogRead()` does one, each at the longest sample time - about 250 ADC clocks, so about
    85 us per call at a 12 MHz ADC clock (V20x / V30x at 96 MHz), 4 x `analogRead()` in general. CH32V103 adds
    20 us: its reference is switched on for each call and off after it (with it on, the pads read wrong there).
    About 300 bytes more than `analogRead()` on V003.
  - **Accuracy is not measured yet**: the error is Vrefint's spread around its typical (the datasheets' min /
    max, a few percent) plus the converter's offset and gain; the automatic test only checks a driven pad within
    80-110 % of the supply at 1 and under 10 % at 0. The characteristic is for the manual test with an outside
    voltage source.
- **`rgbLedWrite(pin, r, g, b)`** sends one WS2812 / SK6812-type LED's 24 bits (GRB) on any pad and returns;
  `rgbLedWriteOrdered(pin, LED_COLOR_ORDER_RGB, ...)` takes another order, `neopixelWrite()` is the deprecated old
  name - arduino-esp32's three. **A chain is `ch32rv_rgb_led_write(pin, bytes, len)`**: every LED's bytes, in the
  order they go out (GRB for WS2812B, four bytes for RGBW parts), in one frame with interrupts off for all of it
  (about 30 us an LED). It is this core's own (arduino-esp32 has no chain call; the shape is Adafruit_NeoPixel's
  `show()`), because separate `rgbLedWrite()` calls leave the line low between LEDs for the call itself: 2-5 us
  on most boards, 13 us on V006 at 24 MHz (bench, 2026-11-17), where the LEDs latched there and the chain broke.
  The targets are T0H 375 ns, T1H 800 ns and a 1.25 us bit; from 72 MHz up every edge is timed on SysTick,
  below that by counted instructions from RAM (at 8 MHz the bit is 1.625 us: the loop itself is longer; below
  36 MHz the last bit of each byte, which loads the next one, is up to 4 cycles longer). Neither call waits for
  the latch: the line must then stay low for the LED's reset time (50 us on WS2812, 280 us on WS2812B-V5 and
  many newer parts). Measured 2026-11-17 (WireSkein's rgb_led, 60 MS/s, one LED): T0H 333-433 ns, T1H
  767-900 ns, the bit 1.22-1.43 us on V003, V006, V103, V203, V205, X035 and H417.
  **On V4x7 and X3x5 the WS2812 block (ARGB) sends instead** on its pads - PA15 on V4x7; PA15, PD3 and PD4 on
  X3x5 - fed by DMA, with interrupts left on, as ESP32's `rgbLedWrite()` uses its RMT: the same calls, the same
  targets in HCLK counts, any chain up to 65535 bytes (a longer one goes the CPU's way). They still return when the
  last bit is out (the buffer is free again, frames go out in call order); there is no asynchronous call.
  `ch32rv_rgb_led_is_hardware(pin)` says which way a pad goes. Built only, 2026-11-17.
- **Interrupt priorities** (`#include <ch32rv_priority.h>`): `ch32rv_irq_set_priority(irqn, priority)` /
  `ch32rv_irq_get_priority(irqn)` on the PFIC's byte, smaller more urgent, as WCH's `NVIC_SetPriority()`.
  `CH32RV_IRQ_PRIORITY(level)` is the byte of a preemption level, 0 to `CH32RV_IRQ_PREEMPT_LEVELS - 1`: 2 levels on
  V003, V00x, V103, V20x, V205, V4x7, X035, L103 / M103, X305 / X315 and H41x's V3F; 4 on V30x and M030; 8 on H41x's
  V5F (the startup's INTSYSCR, the EVTs' core_riscv.h). A more urgent level interrupts a less urgent handler, as
  deep as the hardware register stack allows (V30x: 4 levels, 3 deep). Interrupt numbers: `CH32RV_IRQN_<name>`
  (the EVTs' names), a timer capability's `update_irq`, `ch32rv_pin_irqn(pin)` (the pin's EXTI vector, shared by
  its group), `CH32RV_IRQN_CORE_SYSTICK`. **The contract with the core's interrupts:** the core writes one priority:
  SysTick (millis(), and the mailbox consoles' tick hook) goes to the least urgent level at start, as ESP32's
  FreeRTOS tick. Every other interrupt - the USARTs, the timers of tone() / Servo, EXTI, USB, the RTC alarm, the
  WWDG's early warning - stays at 0, the most urgent level, so out of the box only the tick is interrupted (a
  USART at 1 Mbaud on V006 overran behind the tick's 26.6 us hook: 8 receptions of 40 lost bytes, none with the
  tick below, 2026-12-01). millis() and micros() read the counter, so they move while a handler holds the tick
  back. A handler set less urgent is interrupted by the core's (Serial keeps receiving through it): the use the
  core is built for. The core's own may be made less urgent too; its thread-side code guards what
  it shares with its handlers by masking every interrupt, which holds at any level, but no driver is re-entrant -
  a handler that can interrupt a driver's handler must not call that driver. `noInterrupts()` masks every level.
  On H41x each core has its own. V103 (no HPE) nests by the PFIC as the EVT says; not yet checked on the board.
- **A faster way in (VTF)** (the same `ch32rv_priority.h`): `ch32rv_irq_set_fast(irqn, true)` puts the interrupt
  in a VTF slot, so the PFIC enters its handler without fetching it from the vector table (the handler stays the
  same; only the way in changes). There are `CH32RV_IRQ_FAST_SLOTS` (2 on V00x and M007, 0 on V103, 4 elsewhere);
  false when they are taken. `false` gives the slot back, `ch32rv_irq_is_fast()` tells. A timer's interrupt came in
  sooner: 43 -> 42 counts on H417, 80 -> 72 on V006, 72 -> 70 on V203, 172 -> 165 on X035 (2026-11-19,
  selfapi::test_vtf).

### H41x's two cores (V5F and V3F)

With CPU Core = V5F (the default) the sketch runs on the V5F and the V3F is a second core (`setup1()` / `loop1()`,
`CH32RV.startV3F()`, example [DualCoreV3F](examples/07.Chips/CH32H417/DualCoreV3F/README.md)). Exclusion and notification between the
two, called the same way from either core (the C functions are in `ch32rv_multicore.h`). `CH32RV.isV3FRunning()` is true while the
V3F has a function running (not returned yet), `CH32RV.isOnV3F()` when the call itself runs on the V3F:

```cpp
CH32RV.hsemTake(0);                 // take hardware semaphore (HSEM) channel 0, waiting for it
shared.a = 1; shared.b = 2;          // what the two cores share
CH32RV.hsemRelease(0);              // give it back
if (CH32RV.hsemTryTake(1)) { ... }  // try without waiting

CH32RV.onIpcReceive(onMessage);     // onMessage(uint32_t) runs in an interrupt for each message to this core
CH32RV.ipcSend(42);                 // to the other core (waits while its last message has not been taken)
uint32_t m; CH32RV.ipcReceive(m);   // take one without a callback
```

- **HSEM** (`hsemCount()` = 30; channels 30 and 31 are the core's: the heap's lock and the registers'): only the core that took a channel can release it -
  `hsemRelease()` of the other core's returns false and leaves it taken. A channel belongs to a core: an interrupt
  handler cannot take what its own core's loop holds (`hsemTryTake()` is false; never wait for it there).
  `hsemTake(ch, ms)` gives up after `ms` (no limit by default) and returns false at once for a channel this core
  holds.
- **IPC**: one 32-bit message at a time in each direction (the IPC's channel 0 to the V5F, 1 to the V3F; 2 and 3
  are left to the sketch). `ipcSend(msg, ms)` waits up to `ms` for the last one to be taken (no limit by default; 0
  in an interrupt handler) and returns whether it went in. The callback runs in the IPC interrupt of the core that
  set it (IPC_CH0 on the V5F, IPC_CH1 on the V3F). A message waits for a core that is not running yet. With CPU
  Core = V3F the V5F stays asleep: the three IPC calls return false (the HSEM works as ever).
- **What the V3F can use:** a function handed to the V3F runs with interrupts on, and an interrupt enabled from the
  V3F is taken there (the low 32 are each core's own, a shared one moves to the core that enables it, RM 4.7.5.45):
  `Serial1` and the like after `begin()` on the V3F, `pinMode()` / `digitalWrite()`, `attachInterrupt()`, a timer's callback,
  `millis()` / `delay()`. Priorities are the V3F's two levels (bit 7).
- **The rules:** a peripheral (a USART, timer, SPI, I2C, ADC, ...) is used from one core. The V5F's `Serial` (and
  `printf`, and the core's console) is the V5F's; the V3F takes another (`Serial1`, ...). A pin and an EXTI vector
  group (EXTI9_5, EXTI15_10) belong to one core too. The registers several drivers share - RCC's clock enables, a
  port's configuration, AFIO, EXTI - are written by the core under a lock (HSEM channel 31) once the V3F has been started (a sketch that never starts it has none of this), so the pins of one port
  may be split between the cores.
- **The heap (`malloc`, `new`, `String`) works from both cores** (2026-11-20). A CPU Core = V5F build wraps picolibc's
  malloc entry points in a lock (this core's interrupts masked, HSEM channel 30). A sketch that never starts the V3F
  has the lock folded away, at no size (one that starts it: +396 B). On h417qeu6-pico both cores allocating and
  freeing for 5 s corrupted nothing (without the lock blocks were corrupted and the V3F stopped). With the
  interrupts masked, a `malloc` in this core's own interrupt handler is covered too.
- **Not on the V3F:** the system services (USB, the IP stack, USB PD), sleep, `restart()`, the watchdogs, the RTC
  and the flash (`CH32RV.*`), anything timed by counting instructions (`rgbLedWrite()`: `F_CPU` is the V5F's 400
  MHz).
- Example: [DualCoreMessages](examples/07.Chips/CH32H417/DualCoreMessages/README.md). Tests: selfapi's `test_cores_hsem`,
  `test_cores_ipc` and `test_cores_v3f_serial` (one image holds both cores' code, so one write).

The object, the examples and the escape hatch share a library because an
Arduino platform can only ship examples through one, and a library needs at
least one header to be well formed. Rather than the empty placeholder other
cores use for this, the header does a job.

## The examples

See [basic example setup](examples/README.md) and each example README for wiring, operation, API roles and adaptation notes.

`digitalWrite()`, `analogRead()`, `tone()` and the rest belong to the core, not
to any library, so their examples are here. Every one of them:

- names its pins as pads (`PC0`, `PA1`) or through the names the variant
  provides (`A0`, `SDA`, `SCK`…), never as bare numbers. A pad an example
  picks is the example's own choice, meant to be changed - a Generic board is
  a silicon series, not a PCB, so it defines no `LED_BUILTIN` and the core
  will not invent one (`docs/board-layer-rules.ja.md`);
- says in its header comment what it shows and what wiring it needs;
- is compiled in CI for the widest board and the narrowest one.

| Example | Shows |
|---|---|
| [Blink](examples/01.Basics/Blink/README.md) | `pinMode`, `digitalWrite`, `delay` |
| [SerialEcho](examples/04.Serial/SerialEcho/README.md) | `Serial` in and out |
| [AnalogRead](examples/03.Analog/AnalogRead/README.md) | `analogRead`, `analogReadMilliVolts` |
| [AnalogContinuous](examples/03.Analog/AnalogContinuous/README.md) | `analogContinuous`, `analogContinuousRead` (arduino-esp32's continuous ADC API) |
| [Fade](examples/01.Basics/Fade/README.md) | `analogWrite` |
| [ToneMelody](examples/01.Basics/ToneMelody/README.md) | `tone`, `noTone` |
| [PinInterrupt](examples/02.GPIO/PinInterrupt/README.md) | `attachInterrupt`, sharing state with an ISR |
| [LowVoltageDetect](examples/06.System/LowVoltageDetect/README.md) | `CH32RV.setLowVoltageDetect`, `triggerExtiLine` (the PVD's EXTI line) |
| [ShiftOut](examples/01.Basics/ShiftOut/README.md) | `shiftOut` into a 74HC595 |
| [PulseIn](examples/02.GPIO/PulseIn/README.md) | `pulseIn`, `delayMicroseconds` |
| [TimerAlarm](examples/05.Timer/TimerAlarm/README.md) | `timerBegin`, `timerAttachInterrupt`, `timerAlarm` (arduino-esp32's timer API) |
| [Timing](examples/01.Basics/Timing/README.md) | `millis`, `micros`, and how they wrap |
| [RandomNumbers](examples/01.Basics/RandomNumbers/README.md) | `random`, `randomSeed`, `ch32rv_random`, `ch32rv_fill_random` |
| [Crc32](examples/06.System/Crc32/README.md) | `CH32RV.crc32`, in one call and in pieces |
| [RgbLed](examples/02.GPIO/RgbLed/README.md) | `rgbLedWrite` for one LED, `ch32rv_rgb_led_write` for a chain |
| [InterruptPriority](examples/05.Timer/InterruptPriority/README.md) | `ch32rv_irq_set_priority`, nesting under the core's SysTick |
| [AnalogResolution](examples/03.Analog/AnalogResolution/README.md) | `analogReadResolution`, `analogWriteResolution` |
| [CriticalSection](examples/05.Timer/CriticalSection/README.md) | `interrupts`, `noInterrupts`, `volatile` |
| [PrintFormatting](examples/01.Basics/PrintFormatting/README.md) | `Print`, `String`, `dtostrf` |
| [TimerResource](examples/05.Timer/TimerResource/README.md) | Advanced timer acquisition, setup and ownership |
| [PinCapabilities](examples/02.GPIO/PinCapabilities/README.md) | which pads this chip actually has |
| [DualCoreV3F](examples/07.Chips/CH32H417/DualCoreV3F/README.md) | CH32H417: `setup1()` / `loop1()` and `CH32RV.startV3F()` on the second core |
| [DualCoreMessages](examples/07.Chips/CH32H417/DualCoreMessages/README.md) | CH32H417: `CH32RV.ipcSend()` and `CH32RV.hsemTake()` between the cores, `Serial1` on the V3F |

**PinCapabilities is the one to run first on a board you do not know.** CH32 pin
numbers are `((port + 2) << 5) | bit`, so they are sparse: PA0 is 64, PB0 is 96,
and most numbers in between belong to no pad (0..63 are kept for a product
board's printed numbers). That sketch asks the variant instead
of guessing.

### Product board templates

One per product board: every peripheral the board brings out, set up with all
its pins named, to start from and cut down. What cannot run together with the
rest is commented out, saying what it would cost. Each is built for its own
board (fqbn) only (`board:`, `docs/examples-build-rules.ja.md`).

| Example | Board | Sets up |
|---|---|---|
| [WeActCH32X035](examples/08.Boards/WeActCH32X035/README.md) | WeAct CH32X035 Core Board (CH32X035F8U6) | The LED (PB12) blinking and lines on the USB-C `SerialUSB`, nothing more; later uploads go to the `ch32rv-app://` port with no DOWNLOAD key |
| [WeActCH32X035Peripherals](examples/08.Boards/WeActCH32X035Peripherals/README.md) | WeAct CH32X035 Core Board (CH32X035F8U6) | USB (`SerialUSB` + the DFU runtime for uploads), USB PD (5 V), two UARTs, SPI, two analog inputs, PWM, the LED (PB12). I2C exists only on the USB or SWD pins, so it is commented out |
| [WeActCH32X035OledSH1106](examples/08.Boards/WeActCH32X035OledSH1106/README.md) | WeAct CH32X035 Core Board (CH32X035F8U6) | An SH1106 OLED on PC18 / PC19 with U8g2 (`releaseDebugPins()` hands the pads over, `SerialUSB` keeps uploads on USB) |
| [WeActCH32X035OledSH1106TinyGFX](examples/08.Boards/WeActCH32X035OledSH1106TinyGFX/README.md) | WeAct CH32X035 Core Board (CH32X035F8U6) | The same OLED with TinyGFX (a whole-screen buffer, Google Fonts' Silkscreen) |
| [PPVisionCH32X035](examples/08.Boards/PPVisionCH32X035/README.md) | ppvision CH32X035 (CH32X035G8U6) | The 160x80 ST7735 LCD (SPI1, CS PB4 / DC PB1 / RST PB0) with Adafruit's library, the buttons (PB8 / PB6) and LEDs (PA0, PA1, PC0, PC3), `SerialUSB` |
| [PPVisionCH32X035TinyGFX](examples/08.Boards/PPVisionCH32X035TinyGFX/README.md) | ppvision CH32X035 (CH32X035G8U6) | The same LCD with TinyGFX (Google Fonts' Silkscreen, scaled), the same buttons and LEDs |
| [UIAPduinoProMicro](examples/08.Boards/UIAPduinoProMicro/README.md) | UIAPduino Pro Micro CH32V003 V1.4 | The LED (PC0, printed 2) blinking, nothing more: the board's USB is the bootloader's, and a sketch reaches it through SerialSoftUSB (Serial is the UART on PD5 / PD6, or a WCH-LinkE on SWIO). The README maps the pins |
| [UIAPduinoBootloader](examples/08.Boards/UIAPduinoBootloader/README.md) | UIAPduino Pro Micro CH32V003 V1.4 | Swaps the USB bootloader from the board alone, without a debug probe (the factory V1.41, UIAP's modified build, this core's; or back to the kept one) |

Both were run on the boards (2026-10-14).

## The escape hatch

```cpp
#include <internal/ch32rv_registers.h>

CH32RV_TIM_ATRLR(CH32RV_TIM2_BASE) = 999;   // straight at the timer
```

The register map (`internal/ch32rv_registers.h`), the GPIO helpers (`internal/ch32rv_gpio.h`), the
pin encoding (`internal/ch32rv_pins.h`) and the alternate-function route tables
(`internal/ch32rv_route.h`) are included by name; `CH32RV.h` does not bring them in. `internal/`
says what they are. Two
warnings belong on the tin:

1. **This layer is not kept from release to release.** The names are this core's own,
   not a vendor SDK's, and they can change between releases. What a release keeps is in
   [the public API](../../docs/public-api.ja.md).
2. **The core is using these registers too.** Writing `AFIO_PCFR1` by hand
   while `Serial` or `Wire` is open fights `begin()` and `setRoute()`, and the
   symptom is a peripheral that moves pins the next time it is opened.
