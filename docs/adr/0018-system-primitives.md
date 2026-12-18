# ADR-0018: Runtime interrupts, DMA, the two cores' heap and PMP

[日本語](0018-system-primitives.ja.md)

- Status: Accepted

Each was tried in experiments first and then chosen by comparing how other cores do it.

## Decision

1. **Interrupt handlers are attached at run time with `ch32rv_irq_attach(irqn, fn, arg)` / `ch32rv_irq_detach(irqn)`.
   The vector table is not copied to RAM.** A vector without a linked handler comes to Default_Handler, so crt0's
   Default_Handler jumps to `ch32rv_irq_unhandled`. In a sketch that attaches nothing, that is the old endless loop
   (weak); in a sketch that attaches, it is replaced by ch32rv_irq_attach.c's dispatcher (it looks up mcause's number in
   a table and calls `fn(arg)`). A vector with a linked handler (its table entry is not Default_Handler) returns false
   and keeps that handler. There are `CH32RV_IRQ_ATTACH_SLOTS` (8) slots.
2. **The public DMA API is the CH32RVDma library's class.** `begin()` takes a channel nobody else holds
   (`ch32rv_dma_claim()`) and whose interrupt can be attached (1), searching from the last. Memory-to-memory `copy()` /
   `fill()` (waiting) and `copyAsync()` / `fillAsync()` (in the background), `onDone(cb)` (CH32RVCallback), `busy()` /
   `wait()` / `abort()`. A transfer over 65535 units starts its next part from the interrupt. The table of all channels
   is the variant's `CH32RV_DMA_CHANNELS` (generated).
3. **The heap of H41x's two cores: in CPU Core = V5F builds, malloc's entries are wrapped with `--wrap` and called inside
   a lock.** The lock masks that core's interrupts and takes HSEM channel 30 (nesting is only counted). In a sketch that
   never starts the V3F, `ch32rv_cores_shared` is the constant 0 and the lock disappears. `hsemCount()` becomes 30.
4. **PMP is used inside the Stack Check menu's "Reset on overflow".** On cores with PMP, at boot (while in machine mode)
   the bottom 64 B of the reserved stack become a locked, forbidden region, and the access fault there (mcause 5 / 7)
   becomes the same PANIC reset as the SysTick check. Whether there is PMP is decided by reading a CSR back. There is no
   public API that touches PMP directly.
5. **H41x gets the Watchdog Auto Start menu in the same form as other series.** `ch32rv_iwdg_check` is called from the
   LOADCODE boot path (after moving to RAM), and the option byte write puts a fence after each write (ADR-0017).

## Reasons

- **1: Not copying the table is lighter and works on every series.** Compared: mbed's `NVIC_SetVector()` and
  arduino-pico's `irq_set_exclusive_handler()` put the table in RAM. ESP-IDF's `esp_intr_alloc()` registers with an
  argument. STM32duino has only weak handlers and no run-time registration. Copying the table to RAM worked in the
  experiment on X035, V203 and H417, but it takes RAM on a 1 KB boundary (about 512 B on V30x), series running in user
  mode need an ecall to write mtvec, and V00x drops the low bits of mtvec's base so the table cannot move. Dispatching
  from Default_Handler uses only the 8-slot table in RAM (96 B), needs no ecall and works on V00x. Entry takes a few
  more instructions in exchange; interrupts that need speed have VTF (`ch32rv_irq_set_fast()`). The argument
  (`fn(arg)`), as in ESP-IDF, lets one function serve several instances of a class (CH32RVDma uses it).
- **2: The class came out 520 B larger in the experiment than a single function (`dmaMemcpy()`), but background
  transfers, callbacks and holding a channel cannot be written as one function.** Compared: Teensy's `DMAChannel` and
  Adafruit_ZeroDMA are classes, pico-sdk is a set of C functions (claim, configure, start, wait), and ESP-IDF's
  `esp_async_memcpy()` is asynchronous with a callback. A class is the natural form for an Arduino library, and sketches
  that do not use it get nothing. Peripheral transfers have request lines that differ by series (fixed channels, H41x's
  DMAMUX), and each library (Serial's DMA buffers, ADC, DAC, SD_MMC) holds them in its own way, so the public class
  starts with memory to memory.
- **3: arduino-pico also wraps malloc with `--wrap` and locks.** picolibc has no hook for replacing its locks
  (`__retarget_lock_*`). Masking interrupts is what ESP-IDF's heap does too, and it also protects malloc inside the same
  core's interrupt handlers. In the experiment and the test (selfapi::test_cores_heap), without the lock the heap broke
  and the V3F stopped; with it, nothing broke. +396 B in sketches that use the V3F.
- **4: The only use of PMP that helps Arduino users is catching stack overflow.** Address 0 is a region where code runs
  (an alias of flash), so it cannot catch null pointers. arduino-pico (guarding core 1's stack) and Zephyr (hardware
  stack guard) use it for this too. It goes inside an existing menu, so there is no new API or menu. Being locked, it
  also catches overflows in interrupt handlers (machine mode). QingKe V4B (V20x), V3B (V205) and V2 (V00x) have no PMP;
  there only the SysTick check runs.
- **5: In the experiment, writing and restoring passed from both the V5F and the V3F of h417qeu6-pico, and the option
  bytes did not differ from the original by a single byte.**

## Implementation

- 1: `cores/arduino/ch32rv_irq_attach.c`, `ch32rv_priority.h`, Default_Handler in `crt0_ch32.S`. Test selfapi::test_irq_attach.
- 2: `libraries/CH32RVDma`, `CH32RV_DMA_CHANNELS` in `tools/generate/generate.py`. Test selfapi::test_dma.
- 3: `cores/arduino/ch32rv_heap_lock.c`, `HEAP_WRAP_FLAGS` in `generate.py`. Test selfapi::test_cores_heap.
- 4: `cores/arduino/ch32rv_stack.c` (`ch32rv_stack_guard()`, HardFault_Handler), `crt0_ch32.S`. Using up the stack by
  recursion gives a PANIC reset (on series without PMP, through the SysTick check).
- 5: `crt0_ch32.S`, `ch32rv_option_user.c`, `IWDG_SERIES` in `generate.py`.
