# Sleep and time

[日本語](low-power-and-time.ja.md)

How to wait on less power, how to keep the time, and how to recover by itself when the sketch hangs (the watchdog).
The functions start with `CH32RV.` and come with `#include <CH32RV.h>`.

## Which way to wait

| Wait with | What stops | Comes back | Good for |
|---|---|---|---|
| `delay(ms)` | Nothing | Where it was | Short waits |
| `CH32RV.idle(ms)` | The CPU only | Where it was | Saving power while the UART, USB, PWM and DMA keep running |
| `CH32RV.waitForPin(pin, FALLING, ms)` | The CPU only | Where it was | Waiting for a pin to change |
| `CH32RV.lightSleep()` | Most clocks; UART reception, PWM and USB stop too | **Where it was**, with variables and pin states kept | Measuring every few seconds or hours |
| `CH32RV.deepSleep()` | The same and the RAM as well (on series with a standby mode) | **At `setup()`**; variables are gone (some can be kept, below) | The lowest power |

The core never sleeps on its own. It sleeps when you call one of these.

```cpp
#include <CH32RV.h>

void setup() {
  Serial.begin(115200);
  pinMode(PA1, INPUT_PULLUP);
}

void loop() {
  Serial.println(analogRead(A0));

  CH32RV.enableTimerWakeup(10 * 1000000ULL);   // in 10 seconds (the unit is µs)
  CH32RV.enablePinWakeup(PA1, LOW);            // or when PA1 goes low
  CH32RV.lightSleep();                         // Serial finishes sending before it sleeps
  if (CH32RV.getWakeupCause() == CH32RVWakeupCause::Pin) {
    Serial.println("woken by the button");
  }
}
```

These are what `esp_sleep_enable_timer_wakeup()` and `esp_light_sleep_start()` are on ESP32.

### Keeping values through `deepSleep()`

After `deepSleep()` the sketch starts at `setup()` and ordinary variables are back at their initial values. Put what the next run needs in variables marked `CH32RV_NOINIT`, and call `CH32RV.keepRamInDeepSleep()` before sleeping.

```cpp
static uint32_t marker CH32RV_NOINIT;   // the startup leaves it alone; no initial value
static uint32_t wakes CH32RV_NOINIT;

void setup() {
  if (marker != 0x5EC0BD01) {           // after a power-on it holds anything
    marker = 0x5EC0BD01;
    wakes = 0;
  }
  wakes++;

  CH32RV.keepRamInDeepSleep();          // for the next sleep only; false on a chip that cannot
  CH32RV.enableTimerWakeup(10 * 1000000ULL);
  CH32RV.deepSleep();
}
```

- **Always check a marker to know that the values are yours.** After a power-on the variables can hold anything.
- Call `keepRamInDeepSleep()` before every sleep: it is off again after waking. `keepRamInDeepSleep(false)` takes it back.
- The sleep takes more current. The datasheets' typical values: 0.37 → 2.8 µA on L103, 0.5 → 1.1 µA on V203 (the 64 KB parts), 1.5 → 2.9 µA on V407, 3.5 → 24 µA on V205.
- V103 and some V30x chips cannot keep it and return `false`. A few values fit in `CH32RV.setBackupRegister()` on either.
- Series without a standby mode (V003, V00x, M030, X033 / X035, X305 / X315, H41x) never lose the RAM: the values stay without the call, which only returns `true` there.
- `CH32RV_NOINIT` variables also survive `CH32RV.restart()`, a watchdog reset and an NRST reset. Not the start right after an update or a rollback with Tools > Remote Update: the loader uses the RAM for the work.

A working example is [DeepSleepRecord](../../libraries/CH32RV/examples/06.System/DeepSleepRecord/README.md).

### What to watch when sleeping

- **A probe has a hard time connecting to a sleeping chip.** Once you have uploaded a sketch that is hardly ever awake, the next upload gets difficult. While developing, put `delay(3000);` at the start of `setup()` so there is time to upload right after a reset.
- The wakeup sources you set stay set for the next sleep. `CH32RV.disableWakeup()` removes them all.
- The board often draws more than the chip. Look first at the regulator, LEDs, pull-ups, connected modules and floating inputs. Set unused pins to `INPUT_PULLUP` or `INPUT_PULLDOWN`.
- H41x and X305 / X315 have no standby mode: there `deepSleep()` is the same sleep as `lightSleep()` followed by a restart.
- `idle()` and `waitForPin()` do not always stop the CPU, and then save no power (they wait all the same): never on V103, and on V003, V203 / V208, X033 / X035, X305 / X315 and V303 to V317 not while a DMA, USB or the network is in use.
- The wakeup time is off by the error of the internal low-speed clock. To wake up on time, use the RTC with a 32.768 kHz crystal (below).

Examples: [SleepLogger](../../libraries/CH32RV/examples/06.System/SleepLogger/README.md), [DeepSleepRecord](../../libraries/CH32RV/examples/06.System/DeepSleepRecord/README.md), [RtcAlarm](../../libraries/CH32RV/examples/06.System/RtcAlarm/README.md), [LowPowerTick](../../libraries/CH32RVLowPowerTimer/examples/LowPowerTick/README.md) (L103 / M103, H41x).

## Time

Read the time as on a PC or an ESP32, with `time()`, `localtime_r()` and `strftime()`.

```cpp
#include <time.h>

time_t now = time(nullptr);
struct tm t;
localtime_r(&now, &t);
char text[32];
strftime(text, sizeof text, "%Y-%m-%d %H:%M:%S", &t);
Serial.println(text);
```

### Setting the clock

| From | How |
|---|---|
| The network | `configTzTime("JST-9", "pool.ntp.org");` ([Using the network](networking.md)) |
| Yourself (sent by a PC, GPS, an external RTC) | `setenv("TZ", "JST-9", 1); tzset();`, then hand the value `mktime()` makes to `settimeofday()` |

### After a reset or a power cut

| Series | After a reset | After a power cut |
|---|---|---|
| With an RTC (V103, V20x, V205, V30x, V4x7, L103 / M103, X305 / X315, H41x) | Goes on | Starts at 1970. Goes on with a battery at VBAT (not on X305 / X315) |
| Without an RTC (V003, V00x, M007, M030, X033 / X035) | Starts at 1970 | Starts at 1970 |

- By default the RTC runs on the internal low-speed clock and can be minutes off in a day. If the board has a 32.768 kHz crystal, choose it in Tools > **RTC Clock** and it stays within seconds a day ([RTC Clock](board-menus.md)).
- For the right time on a chip without an RTC, connect an external one such as the DS3231 over I2C.

### Doing something at a set time

```cpp
volatile bool rang;
void onAlarm() { rang = true; }            // in an interrupt: set a flag, no more

CH32RV.setAlarm(time(nullptr) + 60, onAlarm);   // once, in 60 seconds
```

Add `CH32RV.enableAlarmWakeup()` and the alarm also ends a sleep. This is for the series with an RTC.

To do something at regular intervals you do not need the time of day: compare `millis()` in `loop()` ([How to structure a sketch](sketch-guide.md)) or use [Ticker](../../libraries/Ticker/README.md).

## Keeping a value across a reset

```cpp
uint16_t boots = CH32RV.getBackupRegister(0) + 1;
CH32RV.setBackupRegister(0, boots);
```

You can keep 6 values of 16 bits on V103 / V205 / L103 / M103, 6 or 38 on V20x / V30x / V4x7 and 16 on H41x / X305 / X315. `CH32RV.getBackupRegisterCount()` gives the number; it is 0 on the series without an RTC. For values that must survive a power cut, see [Keeping data](storage.md).

`CH32RV.getResetReasonName()` says why the chip restarted (`"software"`, `"watchdog"` and so on).

## The watchdog

It restarts the chip when the sketch hangs.

```cpp
void setup() {
  CH32RV.wdtEnable(2000);     // reset when wdtFeed() has not come for 2 seconds
}

void loop() {
  CH32RV.wdtFeed();
  // ...
}
```

- Once started it cannot be stopped. Give it well more time than one turn of `loop()` takes.
- It counts on the internal low-speed clock, so the real time varies a lot from chip to chip. It is chosen so that it can be shorter than you asked for, but not longer.
- During `lightSleep()` the core feeds it for you.
- To be watched even before `setup()`, there is Tools > [Watchdog Auto Start](board-menus.md).
- M030 does not have this watchdog (`wdtEnable()` returns false).

Example: [WatchdogRecovery](../../libraries/CH32RV/examples/06.System/WatchdogRecovery/README.md).
