# Public API

[日本語](public-api.ja.md)

What this core keeps from one version to the next. **This table decides what is public.** Anything not in it is internal
and changes between versions. Most internal things can also be told by where they are (the core's
`cores/arduino/internal/` and each library's `src/internal/`). A name in an internal/ header that `Arduino.h` includes is
still public when it is listed here (`CH32RV_PIN_BIT()`, `CH32RV_HCLK_HZ`, `CH32RV_EXTI_<name>` and others).

## What sketches and libraries may use

| Kind | Contents |
|---|---|
| The Arduino API | `Arduino.h` (ArduinoCore-API 1.5.2 and what this core adds: `HardwareSerial::setPins()` / `setRoute()`, ESP32's `onReceiveError()` and `HardwareSerial::takeErrors()`, which reads them on the spot (returns and clears the receive errors since the last call: PE 0x01, FE 0x02, NE 0x04, ORE 0x08, `CH32RV_SERIAL_MARK_BREAK` 0x10, `CH32RV_SERIAL_MARK_FULL` 0x20), `analogReadMilliVolts()`, `rgbLedWrite()` / `rgbLedWriteOrdered()` (`neopixelWrite()` is a deprecated alias), `ch32rv_rgb_led_write()`, which sends a chain in one frame, `ch32rv_rgb_led_is_hardware()`, which tells whether a pad sends through the ARGB block, and the rest each README describes), `StreamString.h` (a String that is a Stream too), `util/atomic.h` (`ATOMIC_BLOCK`) |
| Bundled libraries | The classes, functions, types and constants each library's README describes, and the types that appear in their parameters, return values, members and bases (UsbDevice's event structs, UsbAudio's settings, `CH32RVUhsifState` and others: public even where the README has no list of them). Include the header the README names (the umbrella header). Names in the split headers it includes (UsbDevice's per-class headers, Network, SyncKit, FS's `FSImpl` and others) are public by the same rule; how the files are split changes between versions. `src/internal/` is internal |
| Chip features | The `CH32RV` object of `CH32RV.h` (`restart()`, `getResetReason()`, `getUniqueId()`, sleep, the WDT and so on) |
| Flash | `ch32rv_flash.h` (`CH32RV_FLASH_STORE(T, name)`, `CH32RV_FLASH_STORE_DUAL(T, name)`, `CH32RV_FLASH_READ()`, `CH32RV_FLASH_WRITE()`, `ch32rv_flash_*_unit()`, `ch32rv_flash_unit_t`, sizes such as `CH32RV_FLASH_UNIT_SIZE`; [saving to flash](../guide/flash-store.md)) |
| Timers | `CH32RVTimer.h` (`ch32rv_timer_*()`, the `CH32RVTimer*` types, constants such as `CH32RV_TIMER_ANY`), `CH32RVHwTimer.h` (arduino-esp32 3.x's `timerBegin()` and the rest; included by Arduino.h) |
| Two cores | `ch32rv_multicore.h` (CH32H41x: `ch32rv_hsem_*()`, `ch32rv_ipc_*()`; the same as `CH32RV.hsem*()` / `ipc*()`) |
| DMA buffers | `CH32RV_DMA_MEM` of `ch32rv_dma_mem.h` (included by Arduino.h; puts a buffer the DMA reads or writes on a CH32H41x's V5F in shared SRAM; does nothing on other series) |
| Variables left alone | `CH32RV_NOINIT` of `ch32rv_noinit.h` (included by Arduino.h; not initialised at startup, kept across resets and through a `deepSleep()` after `CH32RV.keepRamInDeepSleep()`) |
| Callback type | `CH32RVCallback<R(Args...)>` of `CH32RVCallback.h` ("Shapes" below) |
| Random numbers | `ch32rv_random()` / `ch32rv_fill_random()` of `Arduino.h` (arduino-esp32's `esp_random()` / `esp_fill_random()`; on series without the circuit a software value not fit for cryptography), and `ch32rv_rng_read()` of `ch32rv_rng.h` (series with a hardware RNG; test `CH32RV_RNG_BASE`; returns false on failure) |
| CRC | `ch32rv_crc32()` / `ch32rv_crc32_update()` and `CH32RV_CRC32_INIT` of `ch32rv_crc.h` (CRC-32/MPEG-2; the same as `CH32RV.crc32()`) |
| Option bytes | `ch32rv_option_user()` / `ch32rv_option_user_set()` of `ch32rv_option.h` (USER; a rewrite resets the chip to load it), `ch32rv_option_data()` / `ch32rv_option_data_set()` (DATA0 and DATA1, two bytes for the sketch; no reset; CH32V103 reads the old value until the next reset; each rewrite erases the option bytes once, so not in a loop) |
| Memory protection | `ch32rv_pmp_protect()` / `ch32rv_pmp_unprotect()` / `ch32rv_pmp_free()` and `CH32RV_PMP_READ` / `WRITE` / `EXEC` / `LOCK` of `ch32rv_pmp.h` (the cores with PMP: X035 / X033, L103, V30x, V4x7, H41x. A power-of-two range of 8 bytes or more, aligned to its size, that the sketch may only read, or not touch; a refused access faults at once. Interrupt handlers are held only with `CH32RV_PMP_LOCK`, which keeps the range until reset. Up to 3 ranges, 1 with the Stack Check guard; false elsewhere) |
| Vector unit | `CH32RV_VECTOR` and `CH32RV_HAS_VECTOR` of `ch32rv_vector.h` (QingKe V3V: V407 / V467. A function marked `CH32RV_VECTOR` is compiled with RVV - Zve64x, Zvbb, VLEN 64 - and uses the intrinsics of `<riscv_vector.h>`, which the header includes; the rest of the build stays scalar. Not for code run in an interrupt) |
| Interrupt handlers | `CH32RV_INTERRUPT` (included by Arduino.h; the attribute for a handler you write yourself; on series with HPE it matches the hardware save) |
| EXTI lines that are not pins | `CH32RV_EXTI_<name>` (included by Arduino.h; for `CH32RV.attachExtiLine()` / `enableExtiLineWakeup()`. A line the series lacks is not defined: test with `#ifdef`) |
| Interrupt priority | `ch32rv_irq_set_priority()` / `ch32rv_irq_get_priority()`, `ch32rv_pin_irqn()`, `CH32RV_IRQ_PRIORITY()`, `CH32RV_IRQ_PREEMPT_BITS` / `_LEVELS`, `CH32RV_IRQ_PRIORITY_CORE`, `CH32RV_IRQN_CORE_SYSTICK` and the interrupt numbers `CH32RV_IRQN_<name>` (EVT's names) of `ch32rv_priority.h` (the contract with the core's interrupts is in the CH32RV README) |
| Pins | The pad names (`PA0` and so on), `CH32RV_PORT_COUNT`, `CH32RV_PIN_BIT()`, `CH32RV_PIN_RESOLVE()`, `CH32RV_PWM_PIN_TO_TIMER()`, `CH32RV_PWM_PIN_TO_CHANNEL()` and each instance's default pads (`CH32RV_SPI1_SCK` and so on) of `pins_arduino.h` (included by Arduino.h) |
| lwIP | Only the calls described in the Network README's "Calling lwIP directly". lwIP's version and `lwipopts.h` are not kept |

## Macros

| Kind | Names |
|---|---|
| Version and board | `ARDUINO_ARCH_CH32RV`, `ARDUINO_<board>`, `CH32RV_SERIES_<series>`, `CH32RV_PART_<part>`, `CH32RV_FLASH_SIZE` / `CH32RV_RAM_SIZE` (the bytes of flash and RAM the sketch can use on the chosen part; ANY is the series' smallest part, V30x follows the Flash / RAM Split menu), `CH32RV_VERSION`, `CH32RV_VERSION_VAL()` |
| Set by menus | `CH32RV_RAMSPLIT_RAM_KB` (the RAM KB of Flash / RAM Split), `F_CPU` (the clock of the core that runs the sketch), `CH32RV_HCLK_HZ` (the HCLK the peripherals and timers count; on a CH32H41x's V5F the V3F figure of the CPU Clock item (100 MHz against F_CPU 400 MHz by default), elsewhere the same as F_CPU), `CH32RV_RUN_V5F` (1 when a CH32H41x's CPU Core is the V5F) |
| Feature tests | `CH32RV_HAS_UNIQUE_ID`, `CH32RV_HAS_VIO18`, `CH32RV_HAS_CRC_HARDWARE`, `CH32RV_RNG_BASE`, `CH32RV_USBPD_BASE` (on a series that cannot sleep, `CH32RV.lightSleep()` returns `CH32RVSleepResult::Unsupported`; not a macro) |
| Sizes and times the user chooses | Those each README describes (`CH32RV_WIRE_BUFFER_SIZE`, `CH32RV_WIRE_TIMEOUT_US`, `CH32RV_DMSEQ_RX_BUFFER_SIZE`, `CH32RV_DMDATA_RX_BUFFER_SIZE` and others). Define them before the sketch (`build_opt.h`, ADR-0007) |
| Library constants | Those each library's README describes (`CH32RV_USB_HID_KEY_*` and others) |

The other `CH32RV_*` (register addresses `boards.txt` passes, clock settings, internal switches and so on) are internal.
Names and values change between versions.

## Shapes

| Kind | Rule | Exceptions |
|---|---|---|
| Callbacks | `CH32RVCallback<R(Args...)>` (`CH32RVCallback.h`). Takes a function or a lambda with a small capture (`[this]` and the like, up to two pointers). No heap. ESP's `std::function` style works as it is. No "function and `void *`" pairs (pass through the lambda's capture) | C headers (`CH32RVTimer.h`, `ch32rv_multicore.h`, `ch32rv_irq_attach()`) take a function pointer and a `void *`. Arduino and ESP shapes stay: `attachInterrupt()` / `attachInterruptArg()`, Wire's `onReceive()` / `onRequest()`, Ticker, `timerAttachInterrupt()`. Those taking a function pointer (`CH32RV`'s `setAlarm()`, `attachExtiLine()`, `wwdgEnable()`, `setLowVoltageDetect()`, `onIpcReceive()`, CH32RVLowPowerTimer's `onPeriod()` / `onCompare()`, CH32RVUsbDeviceMsc's `onRead()` / `onWrite()` / `onStartStop()`) keep the same calls if widened to CH32RVCallback later |
| Names | `on<event>(cb)` sets a callback. A state query is `is<state>()` (`isOnV3F()`, `isAttached()`) | Arduino and ESP names |
| Errors | Operations return `bool`; the reason is read with `lastError()` (an enum class `<name>Error`) and `lastErrorName()` | Arduino and ESP conventions stay: Wire, `hostByName()`, `NetworkClientSecure::lastError(buf, size)` (the Mbed TLS number), `ccidLastError()` (the bError the reader returned), `CH32RV.lightSleep()`'s result |
| C functions | `ch32rv_<part>_<action>()` (`ch32rv_flash_write_unit()`, `ch32rv_timer_try_acquire()`) | Arduino names (`deliverEvents()` and others) |
| Types and enums | Enum classes named `CH32RV<library or class>...`, values starting with a capital (`CH32RVUsbPdSupply::Fixed`, `CH32RVResetReason::PowerOn`, `CH32RVPwmTimerAlign::Center`) | C headers use C enums (`CH32RV_TIMER_KIND_*` of `CH32RVTimer.h`). Arduino and ESP shapes stay: `PinStatus`, HardwareSerial's `UART_MODE_*` and `hardwareSerial_error_t`, I2S's `I2S_MODE_*` and others, the `CH32RV_USB_HOST_*` constants that follow EspUsbHost |
| I2C and SPI classes | `TwoWire` (Wire library) and `SPIClass` (SPI library; ArduinoCore-API's typedef is removed by the vendor patch) are the common type of the hardware and software buses (the role `HardwareSerial` has for Serial). Hardware is `CH32RVTwoWire` / `CH32RVSPIClass`, software `SoftWire` / `SoftSPI`. Which peripheral is used is decided by the pads given to `begin()`; software or hardware by the class (never switched automatically). The board menu's I2Cn / SPIn Software makes that name (`Wire`, `SPI` ...) software | `Wire` / `SPI` have concrete types, so `extern TwoWire Wire;`, `extern SPIClass SPI;` and ESP32's `SPIClass spi(bus)` do not compile |

## Internal (changes between versions)

- Everything in `cores/arduino/internal/`. The register layer (`internal/ch32rv_registers.h`, `internal/ch32rv_gpio.h`,
  `internal/ch32rv_pins.h`, `internal/ch32rv_route.h`) can be included by name, but the core uses the same registers
  ("Escape hatches" in [the CH32RV README](../../libraries/CH32RV/README.md)). The generated files (`clock_init_*`, `irqn_*`,
  `exti_*`, `vectors_*`) are here too.
- Each library's `src/internal/` (`CH32RVUsbDeviceInternal.h`, `CH32RVUsbDcd.h`, `NetworkCore.h`, `pd_frames.h`,
  `usbpd_hw.h` and others). Bundled libraries ship in the same version, so one may read another's `src/internal/`
  (CH32RVSPISlave reads SPI's `ch32rv_spi_claim.h`, NetworkClientSecure reads Network's `NetworkCore.h`).
- Helpers in a public header that only that header's inline functions use (`ch32rv_usbpd_profile()`,
  `ch32rv_usb_host_connected_primary`, `ch32rv_usb_host_disconnected_primary`).
- The versions of the bundled third-party code (lwIP, Mbed TLS, the copy of ArduinoCore-API).
