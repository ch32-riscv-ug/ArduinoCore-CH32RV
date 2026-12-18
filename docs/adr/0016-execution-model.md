# ADR-0016: The execution model (the system starts by itself on begin, users' code runs where it is written)

[日本語](0016-execution-model.ja.md)

- Status: Accepted

## Decision

Each core has one flow of normal processing and no per-task stacks (the same premise as ADR-0006). On top of that, these
rules apply.

1. **A driver's normal processing is a system service, registered by `begin()`.** `delay()` and the return from
   `loop()` advance it. Users do not write calls such as `maintain()`. A registration is a node the driver owns
   (`ch32rv_service_t`), with no slots and no capacity. A sketch that registers nothing links none of the mechanism.
   `end()` removes it, but a service that returns at once when there is no device need not be removed. USB device has
   small parts that call `end()` only to restart (DFU detach), so it favours size and is not removed.
   Nodes that deliver notifications have the same form; the delivering function is pointed to by the class when a
   callback is registered (as a virtual function it would be linked even for classes that register nothing).
2. **Users' code runs only in set places.** Notification callbacks run from `deliverEvents()`, which the core calls
   after every `loop()` and users may call wherever they like. Optional Work (CH32RVTaskKit) runs from
   `Executor::runOnce()`. Neither is called from `delay()` or from inside system services.
3. **The only exception is protocol providers.** Where the other side waits with a timeout and users' code is the source
   of the data (an MSC medium and the like), it is called synchronously from inside the system only when registered as
   such. Notifications are never providers.
4. **No nesting.** The system's round, the Work round and each driver's progress never restart from inside themselves.
   Queries (`ready()` and the like) only read state; services do the progress.
5. **Parts that do not wait come first.** The parts that connect ISRs and normal processing (CH32RVSyncKit) have only
   operations that try once and return, with no blocking versions. Whether a part is shared with an ISR is declared by
   type (`IsrSafe` / `LoopOnly`).

There is no timing guarantee. A `loop()` or callback that does not return stops everything. Protocol handling with fixed
timing belongs in IRQs and hardware.

## Reasons

The small series (V003's 2 KB of RAM) cannot keep an RTOS resident, and yet USB, PD and Ethernet should "just work after
begin" (no more failing because a call was forgotten). On the other hand, if users' functions ran in the middle of
`delay()`, users would have to handle being interrupted in the middle of loop, which is a heavy load for people learning
on a small board. So only the drivers' insides are automatic, and users' code runs only at the boundary of `loop()` and
where users call it. What people learn on ESP32 or Pico RTOSes, "an ISR only signals, the work is on the normal side"
and "full is an answer, not a wait", carries over unchanged.

## What is implemented

- 1 and 4: `cores/arduino/ch32rv_service.{h,c}`. USB device, USB host, Network and USB PD register.
- 5: `libraries/CH32RVSyncKit`. Hardware tests against a 10 kHz interrupt pass on V003, V103, V307, X035 and H417.
- 2's Work: `libraries/CH32RVTaskKit` (optional).
- 2's library notifications: `deliverEvents()` in `cores/arduino/ch32rv_deliver.{h,c}`. The USB device and USB host
  notification callbacks (`onRx()`, `onBusEvent()`, `onKeyboard()` and so on) are called only from here. The core calls
  it after every `loop()` (main.cpp; a weak reference, so nothing is linked when no driver registers a notification),
  and sketches may call it too. Until delivered, the data waits in the class's buffer or on the other side. The way the
  Network library takes raw USB frames is not users' code, so it is a separate entry called inside the service
  (`CH32RVUsbDeviceNet::onStackFrame()`).
- 3's providers: MSC's `onRead()` / `onWrite()` / `onStartStop()`, CCID's `onApdu()` / `onEscape()`, Vendor's
  `onControlRequest()`, Video's `onFillPayload()`, DFU's `onDetach()`, and USB PD Source's `onSetVoltage()` /
  `onVbus()` are called from inside the service.
