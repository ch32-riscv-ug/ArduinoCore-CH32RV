# How to structure a sketch

[日本語](sketch-guide.ja.md)

A guide to combining interrupts, non-waiting code and library callbacks on this core. It assumes you have Blink and Serial
working and next want to "blink an LED while watching a button, and also take commands over USB".

This core has no RTOS. There is a single flow of work, and `loop()` just runs again and again. On top of that, if you keep
the following three rules, you can write programs the same way on a small CH32V003 and a feature-rich CH32X035. When you
move to an RTOS on ESP32 or Raspberry Pi Pico, the same ideas carry over as they are.

1. **Interrupts only signal.** The work is done in `loop()`.
2. **Do not wait.** If something cannot be done now, remember the state and return to `loop()`.
3. **Your functions run in fixed places.** Library callbacks run after `loop()` returns (and where the sketch calls
   `deliverEvents()`).

The wiring and API usage of each example can be found from the [example sketch guide](examples.md).

The reasons for these decisions are in [ADR-0016](../adr/0016-execution-model.ja.md) (Japanese).

## What happens in one `loop()`

```text
setup()
  └ begin() of USB / Network / USB PD registers its own "background work"

loop()                ← the sketch's work; callbacks also run here if you call deliverEvents()
  ↓ returns
background work, once each  ← USB enumeration and transfers, IP stack timers, PD replies
deliverEvents()       ← library callbacks
  ↓
loop() ...

During delay(ms) the background work keeps running (callbacks do not run)
Interrupts (button, timer, UART receive) cut in wherever it is and return at once
```

- Background work (system services) is registered by the libraries' `begin()`. Without the sketch writing `task()` or
  `maintain()`, USB stays connected and PD keeps the voltage.
- Background work runs when `loop()` returns and inside `delay()`. If you spin in a `while` inside `loop()` and keep
  waiting, USB stops for that time.
- The sketch's functions (callbacks) are not called inside background work. They run after `loop()` returns and when the
  sketch calls `deliverEvents()`. They do not run inside `delay()`.

## The order to learn in

Running these from the top lets you check everything on this page by hand.

| Step | Example | What you learn |
|---|---|---|
| 1 | [Blink](../../libraries/CH32RV/examples/01.Basics/Blink/Blink.ino) | `pinMode()`, `digitalWrite()`, `delay()` |
| 2 | [SerialEcho](../../libraries/CH32RV/examples/04.Serial/SerialEcho/SerialEcho.ino) | UART input and output |
| 3 | [Timing](../../libraries/CH32RV/examples/01.Basics/Timing/Timing.ino) | Measuring time by subtracting `millis()`, robust against wraparound |
| 4 | [DeadlinePeriod](../../libraries/CH32RVSyncKit/examples/DeadlinePeriod/README.md) | Running two schedules at once without `delay()` |
| 5 | [PinInterrupt](../../libraries/CH32RV/examples/02.GPIO/PinInterrupt/PinInterrupt.ino) | `attachInterrupt()` and how to read variables an ISR writes |
| 6 | [QueueFromInterrupt](../../libraries/CH32RVSyncKit/examples/QueueFromInterrupt/README.md) | Passing values from an ISR to `loop()` without losing any |
| 7 | [CriticalSection](../../libraries/CH32RVSyncKit/examples/CriticalSection/README.md) | Interrupt-disabled sections: what goes inside and what does not |
| 8 | [SerialEvents](../../libraries/CH32RVUsbDevice/examples/SerialEvents/README.md) | Where USB callbacks run (after `loop()` and in `deliverEvents()`) |
| 9 | [BasicWork](../../libraries/CH32RVTaskKit/examples/BasicWork/README.md) | Splitting work into "functions with a start condition" |
| 10 | [ButtonBlinkConsole](../../libraries/CH32RVTaskKit/examples/ButtonBlinkConsole/README.md) | Putting a button, blinking and commands into one sketch |

Replace `LED` and `BUTTON` in the code below with your board's pins (such as `const int LED = PA2;`). The Generic boards are
chip series, not circuit boards, so they have no `LED_BUILTIN`.

## 1. Compare times instead of `delay()`

`delay(500)` means "do nothing else for 500 ms". To blink an LED while also watching a button, check every time whether
500 ms have passed since the last toggle.

```cpp
void loop() {
  static uint32_t last;
  if (millis() - last >= 500) {   // compare by subtracting; correct even across the wraparound after 49 days
    last += 500;
    digitalWrite(LED, !digitalRead(LED));
  }
  // the button and serial can be checked here too
}
```

Written with CH32RVSyncKit's `Period` and `Deadline`, the intent shows in the names.

```cpp
#include <CH32RVSyncKit.h>

CH32RVSyncKit::Period blink(500);      // every 500 ms
CH32RVSyncKit::Deadline timeout;       // a one-time deadline

void setup() { timeout.arm(3000); }

void loop() {
  if (blink.due()) {                   // if late, the missed runs are not run all at once
    digitalWrite(LED, !digitalRead(LED));
  }
  if (timeout.expired()) {
    timeout.disarm();
    Serial.println("3 s");
  }
}
```

A greater/less comparison such as `if (millis() > next)` goes wrong at the moment of wraparound. Always compare by
subtracting.

## 2. Interrupts only signal

An interrupt (ISR) runs in the middle of whatever `loop()` is doing. Calling `Serial.print()` or `delay()` inside an ISR
hangs or delays other interrupts. The ISR records "what happened" and returns at once, and `loop()` does the work.

The simplest form is a `volatile` variable.

```cpp
volatile uint32_t presses;             // add volatile to variables an ISR writes

void onPress() { presses++; }          // just count

void loop() {
  static uint32_t shown;
  const uint32_t now = presses;        // read once, then use
  if (now != shown) {
    shown = now;
    Serial.println(now);
  }
}
```

To pass every value in order, such as the times of presses, use a `Queue`. When it is full, the new value is refused and
`trySend()` returns `false`. It never waits inside the ISR.

```cpp
CH32RVSyncKit::Queue<uint32_t, 8> times;

void onPress() { times.trySend(millis()); }

void loop() {
  uint32_t t;
  while (times.tryReceive(t)) {        // take out everything that piled up
    Serial.println(t);
  }
}
```

There is a part for each use: `Notify` when only the count matters, `BinarySemaphore` to signal "it happened" once, and
`Ring` for byte streams. The list is in [CH32RVSyncKit](../../libraries/CH32RVSyncKit/README.md).

## 3. Disable interrupts only while copying

A single 32-bit variable can be read in one instruction, so read it as is. A 64-bit value, or two variables that only
make sense as a pair, can end up half new if an ISR rewrites them while you read. Stop interrupts only while reading.

```cpp
volatile uint32_t seconds, ticks;      // the ISR updates both at once

void loop() {
  uint32_t s, t;
  {
    CH32RVSyncKit::CriticalSection cs; // interrupts stop only inside these { }
    s = seconds;
    t = ticks;
  }                                    // restored here (correct even when nested)
  Serial.println(s);                   // print outside
}
```

Arduino's `noInterrupts()` / `interrupts()` work too. But they do not nest, so `CriticalSection` is safer in parts called
from inside functions.

While interrupts are stopped, the interrupts of USB, USB PD, UART and `millis()` all wait too.

- Inside, only copy. Compute and print outside.
- Do not use `delay()`, `Serial.print()` or waiting loops inside (anything that waits for an interrupt stops there).
- Inside an ISR, interrupts are already stopped, so the ISR side does not need `CriticalSection`.

CH32RVSyncKit's parts (such as `Queue`) take this short disabled section internally themselves. As long as you use the
parts, the sketch does not need to stop interrupts.

## 4. Where library callbacks run

Callbacks such as USB's `onRx()` and `onKeyboard()` run inside `deliverEvents()`, which the core calls every time `loop()`
returns. To receive them sooner, the sketch can call `deliverEvents()` inside `loop()`.

```cpp
#include <CH32RVUsbDevice.h>

void onData(size_t available) {        // receive notification
  while (SerialUSB.available()) {
    SerialUSB.write(SerialUSB.read());
  }
}

void setup() {
  SerialUSB.onRx(onData);
  SerialUSB.begin();
}

void loop() {
  // your own work; onData() runs after loop() returns (not inside delay())
}
```

- Notification callbacks run inside `deliverEvents()`. If reading is slow, the class's buffer may fill and the other side
  may have to wait. How notifications are kept differs by class, and they are not kept without limit. USB transfers
  continue inside `delay()`, but notification callbacks do not run.
- Your functions never cut into the middle of `loop()`. Sharing global variables between callbacks and `loop()` needs no
  disabled section as with ISRs.
- If the same kind of notification happens several times before it is delivered, they may merge into one (receive
  notifications, line state and so on). It is then called once with the latest state at that point.
- The return value is the number of callbacks that ran.

There is one exception. Callbacks where the USB peer is waiting for an answer (MSC's `onRead()` / `onWrite()`, CCID's
`onApdu()`, Vendor's `onControlRequest()`, video's `onFillPayload()`, DFU's `onDetach()` and so on) cannot keep the peer
waiting, so they are called at once from inside the USB processing. Keep these short and do not put `delay()` in them.
Which ones these are is in each library's README.

## 5. When the work grows, split it into functions

As the work grows to blinking, a button and command input, `loop()` becomes a row of `if`s. CH32RVTaskKit turns each piece
of work into a pair of "function + when to run it", and makes `loop()` one line.

```cpp
#include <CH32RVTaskKit.h>

CH32RVTaskKit::Executor app;
CH32RVSyncKit::Period every500(500);

void blinkStep() { digitalWrite(LED, !digitalRead(LED)); }
CH32RVTaskKit::Work blink(blinkStep);

void setup() {
  pinMode(LED, OUTPUT);
  blink.wakeEvery(every500);           // run every 500 ms
  app.attach(blink);
}

void loop() {
  app.runOnce();                       // runs each work whose conditions are met, once
}
```

- A work (`Work`) is an ordinary function that returns without waiting. It has no stack of its own, so it cannot wait part
  way. Work that continues remembers its state in variables and returns.
- Start conditions are `post()` from an ISR, `Deadline`, `Period`, and a condition function (`wakeWhen()`).
- Work runs only inside `runOnce()`. It does not run inside an ISR or `delay()`.
- With `WorkStats` / `RoundStats` you can see which work ran how many times and for how many µs.

You do not have to use it. It can do the same as a row of `if`s in `loop()`.

## 6. The boundary between stack and heap

Local variables and function calls go on the stack; `malloc()`, `new` and `String` go on the heap. The stack's share is
reserved at the top of RAM, and the heap uses what is below.

```
RAM bottom [ global variables ][ heap → … free … ][ stack reservation (Stack Size) ]  RAM top
```

- **Reservation size (the board menu's Stack Size):** the default is 1/16 of RAM (512 B–4 KB, 16 KB on H41x). It is 512 B on
  CH32V003, 1 KB on CH32X035, 2 KB on CH32V205, and 4 KB on CH32V208 and V307. On chips with 4 KB of RAM or less, 384 B,
  smaller than the default, can also be chosen (to give RAM to global variables).
- **When the reservation is exceeded:** the stack simply grows into the heap side. If the heap is not used that far,
  nothing happens. If it is, the stack **silently** corrupts the heap's contents (`String`s, allocated buffers, library
  objects), which shows up later as misbehaviour somewhere else. It is the hardest kind of bug to trace.
- **Measuring:** setting the Stack Check menu to "Reset on overflow" lets `CH32RV.getMinFreeStack()` tell how much of the
  reservation was left at the deepest use since startup (`CH32RV.getStackSize()` is the reservation size).
- **Watching:** the same menu resets the chip when the stack reaches the bottom (64 bytes) of the reservation. At the next
  startup `CH32RV.getResetReason()` is `CH32RVResetReason::Panic` (`getResetReasonName()` is `"panic"`), the equivalent of
  ESP32's `ESP_RST_PANIC`. The cost is 76–84 bytes of flash, 4 bytes of RAM, and a 64-byte comparison every 1 ms. The
  default is Off (because sketches that exceeded the reservation but ran on top of free heap would start resetting). On
  chips with a PMP (memory protection), those 64 bytes are made a forbidden region in hardware at startup, and the chip
  resets on the very instruction that reaches them (even inside interrupt handling, without waiting for the 1 ms). X035,
  L103, V307, V407 and H417 are such chips. V20x, V205 and V00x have no PMP and use only the 1 ms comparison.

Tips for keeping it shallow:

- Do not make large arrays local variables. Make them `static` or global (they count toward RAM use and are visible at
  build time).
- Avoid recursion.
- `printf()` / `Serial.printf()` use a few hundred bytes of stack. On small series, chain `print()` calls.

If it turns out to be too small, raise Stack Size one step. The heap's upper limit drops by that much (the amount of global
variables does not change).

The functions that get the current free heap and stack are collected in [Memory and capacity](memory.md).

## Common mistakes

| Code | What happens | Fix |
|---|---|---|
| `Serial.print()` inside an ISR | Hangs, other interrupts are delayed | The ISR only puts into a `Queue` or counts. Print in `loop()` |
| No `volatile` on a variable shared with an ISR | `loop()` keeps using an old value | Add `volatile` |
| Reading a 64-bit value as is | Sometimes the digits do not match | Copy inside a `CriticalSection` |
| `delay()` inside `noInterrupts()` | Never returns (`millis()` does not advance) | Only copy inside the disabled section |
| Waiting with `while (!flag) {}` | USB stops while waiting and the host loses sight of the device | Return to `loop()` and check again next time |
| `if (millis() > next)` | Misbehaves at the wraparound after 49 days | `millis() - last >= interval` |
| A registered callback does not run | `loop()` does not return (it keeps waiting inside) | Return to `loop()`. To receive while waiting, call `deliverEvents()` inside the wait |
| Long processing in a provider (such as `onRead()`) | The host times out | Make it answer at once |
| Making a large array a local variable | Silently corrupts the heap, and something elsewhere misbehaves | Make it `static`. Check with Stack Check |

## Moving to ESP32 / Pico

On an RTOS, the same ideas become the following parts. On ESP32, with
[ESP32SyncKit](https://github.com/tanakamasayuki/ESP32SyncKit), the names stay almost the same.

| This core | ESP32 (FreeRTOS) | What changes |
|---|---|---|
| ISR → `Queue::trySend()` | `xQueueSendFromISR()` / ESP32SyncKit's `Queue` | The receiving side can wait with `receive(timeout)` |
| `Notify` / `BinarySemaphore` | Task notifications / semaphores | Waiting versions (`take(timeout)`) can be used |
| `CriticalSection` | `portENTER_CRITICAL()` | Two cores, so a spinlock is added |
| `deliverEvents()` | Library tasks, event loops | Callbacks run in another task. Shared variables need a Mutex |
| `Work` + `runOnce()` | Tasks (`xTaskCreate()`) | Each has its own stack and can wait part way |
| `Period` / `Deadline` | `vTaskDelayUntil()` / timeouts | The task sleeps while waiting |

Getting used to "do not wait" and "interrupts only signal" on a small microcontroller leads to programs with short waits
and no lost data on an RTOS too. Because an RTOS lets you wait, you will more often have to think for yourself about what
stops while you wait.
