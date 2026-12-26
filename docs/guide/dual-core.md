# Using both cores of CH32H41x

[日本語](dual-core.ja.md)

CH32H415 / H416 / H417 have two cores: the fast V5F (400 MHz) and the V3F (100 MHz).
If you do nothing, the sketch runs on the V5F and the V3F sleeps. This guide is for when you want to use the V3F as well.

## When to use it

- To keep work that must not be interrupted (sampling at a steady rate, motor control, refreshing LEDs) apart from USB or the network.
- To hand a long calculation to the other core.

Write for one core first. The V5F alone is often enough, and with two cores shared variables become harder to get right.

## Getting started

Write `setup1()` and `loop1()`, and they run on the V3F. You upload once.

```cpp
volatile uint32_t count;       // shared by both cores; only one of them writes it

void setup1() {}               // the V3F
void loop1() {
  count = count + 1;
  delay(1);
}

void setup() {                 // the V5F
  Serial.begin(115200);
}
void loop() {
  Serial.println(count);
  delay(1000);
}
```

- The V3F starts before `setup()`.
- To use the V3F only when needed, to stop it, or to give it another job, [hand it a function](#hand-over-a-function-and-stop-it) instead.

## Hand over a function, and stop it

Without `setup1()` / `loop1()`, `CH32RV.startV3F()` hands the V3F a function. The V3F runs it once and sleeps again when it returns.
You can do this any number of times. To be able to stop the work, write the function so that it returns by itself.

```cpp
alignas(16) static uint8_t workerStack[4096];  // the V3F's stack
volatile bool keepWorking;

void worker(void *) {                          // runs on the V3F
  while (keepWorking) {
    // the work
    delay(1);
  }
}

bool startWorker() {
  keepWorking = true;
  return CH32RV.startV3F(worker, nullptr, workerStack, sizeof workerStack);
}

void stopWorker() {
  keepWorking = false;
  while (CH32RV.isV3FRunning()) {              // until the function has returned
    delay(1);
  }
}
```

- The arguments are the function, a pointer passed to it, the array for the stack, and its size in bytes.
- While the V3F still runs the previous function, `startV3F()` returns `false` and does nothing.
- For one calculation, hand over a function without a loop and wait until `isV3FRunning()` is `false`.
- **Nothing can stop the V3F from outside.** `loop1()`, or a function that never returns, runs until a reset.

## Passing data

| What to pass | With |
|---|---|
| One number or flag, written by one side only | A `volatile` variable |
| Two or more values that must be read together | The hardware semaphore, `CH32RV.hsemTake(ch)` / `hsemRelease(ch)` |
| "It is ready", or a short command | A message, `CH32RV.ipcSend(value)` and `CH32RV.onIpcReceive(callback)` |

```cpp
CH32RV.hsemTake(0);            // any channel from 0 to 29, your choice
x = newX;
y = newY;
CH32RV.hsemRelease(0);
```

The side that reads does the same with the same channel. Hold it for a short time. In an interrupt use `hsemTryTake()`, which does not wait.

You do not have to think about caches for shared variables.

## The rules

1. **One peripheral belongs to one core.** `Serial` is the V5F's; to print from the V3F use another, such as `Serial1`. The core that calls `begin()` also gets the interrupts.
2. **USB, the network, USB PD, sleep, the watchdog and saving to the flash are for the V5F only.**
3. **Put a pause such as `delay(1)` in a loop that waits for the other core.** Reading the same variable without a pause competes for the memory and can keep the other core from getting on.
4. **The stack of `setup1()` / `loop1()` is 4 KB.** Put large arrays outside the function.

`String` and `new` work on both cores, and so do `delay()`, `millis()`, `digitalWrite()`, `attachInterrupt()` and the timers.

## Speed

- The V5F runs the same calculation 5 to 6 times as fast as the V3F.
- Mark a DMA buffer that has to be fast with `CH32RV_DMA_MEM`; ordinary variables on the V5F live in memory of its own.

```cpp
static uint8_t frame[4096] CH32RV_DMA_MEM;   // starts as zeros; no other initial value
```

- You can also run the sketch on the V3F alone (Tools > **CPU Core** > V3F). The V5F then stays asleep and `setup1()` does not run.

## Examples

- [DualCoreV3F](../../libraries/CH32RV/examples/07.Chips/CH32H417/DualCoreV3F/README.md): the V3F keeps counting and the V5F prints.
- [DualCoreMessages](../../libraries/CH32RV/examples/07.Chips/CH32H417/DualCoreMessages/README.md): messages and a semaphore.

The API is listed in [CH32RV](../../libraries/CH32RV/README.md), and how it works, with measurements, is in [How the CH32H417 cores are used](../dev/h417-cores.md).
