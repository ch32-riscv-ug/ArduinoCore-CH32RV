/* A function the SysTick interrupt calls once a millisecond, after millis()
 * moves on. For the debug consoles over the debug module's mailbox
 * (SerialDMSeq, SerialDMDATA, SerialSDI): they never wait for the host, so
 * something has to look at the mailbox while the sketch does not call them -
 * to take the host's answer, hand over the next frame and bring input in.
 *
 * One hook: those consoles share the mailbox, so a sketch uses one. begin()
 * sets it, end() clears it. It runs in the interrupt: keep it to a look at the
 * mailbox and a few stores, never a wait. With interrupts masked it does not
 * run; the console's own calls still move it on. */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*ch32rv_tick_hook_fn)(void);
extern volatile ch32rv_tick_hook_fn ch32rv_tick_hook;

#ifdef __cplusplus
}
#endif
