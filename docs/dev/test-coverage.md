# Implementation and test coverage

[日本語](test-coverage.ja.md)

This sorts what the [test plan](../../tests/TEST_PLAN.md) guarantees by both implementation and existing tests. It is an
inventory made by reading the sources. It does not mean hardware was run when this document was written, and it shows
neither past PASSes, guarantees for every target, nor line coverage.

## How to read it

Implementation distinguishes "yes", "partial" and "not implemented". Basically every feature is built (only special ones
are not, currently just BLE). A missing implementation is never written as "out of scope". Even "yes" has conditions by
silicon/part/route; it does not mean it works on every series. Test definitions distinguish "yes, limited", "indirect
use", "build only" and "none". "None" means no dedicated behaviour test could be found. Compiling the examples does not
count as a behaviour test. The gap column lists candidates for new contracts, not an obligation to keep existing tests.

Execution coverage records contract × target × environment × observation results in a separate artifact. Hardware
results are tallied with [tests/coverage.toml](../../tests/coverage.toml) (what is checked and how widely) and
[tests/coverage.py](../../tests/coverage.py) (matching against `run_hardware.py` results) (usage under "Coverage" in the
[tests README](../../tests/README.md)). The existence of a test file for a series is not turned into a
hardware PASS for that series. Release state and meaningless counts of features, tests or percentages are not kept.

## Checks run in the workspace

Normal pytest and CI run the hardware-free checks in unit/ and platform/. Hardware contracts are tests/run_hardware.py
cases; the "Hardware contracts" table in the [tests README](../../tests/README.md) is the source of truth
for each case's tests, observations and non-guarantees (not copied here). What passed per series is seen in coverage.py's
report (results of the latest run).

| Entry | Guarantees | Does not guarantee |
|---|---|---|
| tests/unit/test_workspace.py | The normal collection scope, separation of Python tests and sketches, separation from the old harness | Core API behaviour |
| tests/unit/test_core_bringup_safety.py | Preservation of the restore prefix, refusal when an unwritable region is not blank | Real erase/restore, hardware behaviour |
| tests/unit/test_maintenance_tools.py | Profile sync, limiting what version updates touch, self-contained package inputs, CI not depending on the old suite | CH32 compile, hardware behaviour |
| tests/platform/test_source_locks.py | Offline match of the file lists of ArduinoCore-API, lwIP and Mbed TLS with the lock hashes | Provenance of the upstream commit, compile, hardware behaviour |
| tests/unit/test_bench_place.py | Address shapes, finding probes, refusing records that point at another unit, choosing part number candidates, checking records, choosing cases to run, that the only port whose power is cut is the probe's | Actual hardware operations |
| tests/unit/test_coverage_report.py | That coverage.toml items point at real cases, how the latest run and the past best are shown, n/a skips | The hardware results themselves |

## What CI guarantees now and what is not in place

What CI runs is in ["What CI covers" of the development workflow](development-workflow.md#what-ci-covers): the tests that
need no hardware, the generated files' consistency, a build of every example × profile, a build of every value of every
Tools menu of every board, and the package installation. The package check uses compile-only sources inside the standalone
tool and does not load the old bench sketches.

Building every combination of the menus' values, start-up equivalence, interrupt table comparison, size baselines and
individual contracts for recipes/udev/chip database have no entry point yet. A passing CI does not count as these being
verified. Hardware contracts are not collected by normal pytest; tests/run_hardware.py names the target explicitly. The explicitly run
[core bring-up](../../tools/diagnostics/core-bringup/README.md) covers only V205RCT6/X315MCU6 over LinkE
and RVSWD, handling initialisation, constructors, DMSEQ request/response and the progress of the time API. Its results
are kept as local artifacts and are not extended to whole series, OEP or external peripherals.

## Basic API and runtime

Implementation in [cores/arduino](../../cores/arduino/) and [CH32RV](../../libraries/CH32RV/src/). "Current" means
tests/run_hardware.py cases and test functions (`<case>::<function>`); "old" names are design references, not part of
today's collection or CI guarantees.

| Contract | Implementation | Current tests / old references | Missing guarantees / equipment needed |
|---|---|---|---|
| Start-up, RAM initialisation, constructors | Yes | Yes, limited: startup/crt0_probe, build/startup | ABI/series differences, isolating failures. P4 with representative DUTs, builds for every target |
| Pin encoding, mode, digital I/O | Yes | Yes, limited: core_api, gpio_probe, unit/board_layer | Unwired pads/routes, differences by package and part number. External drive and observation |
| EXTI, attach/detach | Yes | Current: signals::test_interrupt (RISING, FALLING, CHANGE counts on a line the probe drives), selfcheck::test_gpio (self-check) | Several lines, after detach, conflicts, the argument callback contract |
| millis/micros/delay | Yes | Current: selfcheck::test_time_rate (against the host clock), runtime (coarse progress) | Wrap boundaries, clock conditions, long-term error against an independent reference |
| pulseIn | Yes (software) | Current: signals::test_pulse_in (high and low of the probe's PWM, 1 kHz 25 % and 50 Hz, within 3 µs and 2 ticks after correcting by the DUT clock, 0 on timeout when the line does not move), selfsys::test_servo (Servo widths read by pulseIn, self-check) | Boundaries (widths around 1 µs), timeout limit |
| timerPulseIn (CH32RVTimerInput, timer capture, opt-in) | Yes (build only) | Current: signals::test_timer_pulse_in (high and low of the probe's PWM, 1 kHz and 10 kHz) | Falling back to pulseIn when the timer is in use, timeout |
| pulseInLong | Yes (same as pulseIn) | Current: signals::test_pulse_in (same conditions and judgement as pulseIn) | Calls with interrupts masked (where AVR's pulseInLong is needed) |
| shiftIn/shiftOut | Yes | Current: softspi::test_shift (3 bytes of shiftOut and 3 of shiftIn on SoftSPI's lines, MSB and LSB; WireSkein's spi (mode 0) and the probe's spi-target; SCK 0.13-1.8 MHz) | The peer's limit on fast chips (SCK is digitalWrite's speed) |
| Heap, String, new/delete | Yes | Yes, limited: heap_string | OOM, fragmentation, boundaries, small RAM, repetition. Host and small-RAM DUTs |
| Print/Stream, printf | Yes | Yes, limited: print_format, stdio_printf, serial_echo | Overloads, timeout, partial read/write, boundaries. Host and an independent serial peer |
| math/random etc. | Yes | Yes, limited: core_api | Reproducibility, boundary values, API contract. Native/host and hardware |
| initVariant/yield/serialEvent | Yes | Yes, limited: hooks_selftest | Dispatch/re-entry conditions and coexistence with other features. Host and hardware |
| Reset/system information | Yes | Current: system::test_reset_reasons (SOFTWARE after restart, EXTERNAL with the probe's NRST), selfsys::test_identity and test_restart. The WWDG reason is in the WWDG row below | The POWERON reason, series differences |
| IWDG | Yes, conditionally (none on M030) | Current: system::test_watchdog (time from the last feed to reset measured externally, next boot is WATCHDOG), selfsys::test_watchdog | Long periods, sleeping with the watchdog on |
| WWDG (`CH32RV.wwdgEnable` / `wwdgFeed`) | Yes (all 12 families build only) | Current: system::test_window_watchdog (300 ms of feeding inside the window, then no feeding and feeding before the window, measured externally; next boot is WINDOW_WATCHDOG; the early-warning callback once in the slow case and never in the fast one), selfsys::test_window_watchdog (the same through the DUT's report) | Hardware results, feeding from the early warning and carrying on, combination with sleep |
| BKP (`CH32RV.get/setBackupRegister`) | Yes (RTC series; H41x and X3x5 use .noinit RAM; build only) | Current: system::test_backup_registers and selfsys::test_backup_registers (write a pattern to every word and read it across a restart; n/a on series with 0 words) | Across power loss and VBAT, across standby, measuring the word count (10 or 42) on V20x, V30x and V4x7 |
| Sleep (`CH32RV.lightSleep` / `deepSleep`) and the RTC clock (`time()` / `settimeofday()`) | All 12 families: AWU series (V003, V00x, M030, X033/X035) and RTC series (V103, V20x, V205, V30x, V4x7, L103/M103, X305/X315, H41x). V103, V4x7, X3x5 and M030 build only | Current: system::test_keep_ram (`deepSleep()` with the RAM kept, not kept and taken back), system::test_sleep (lightSleep woken by timer and pin, timer deepSleep, measured externally), selfsys::test_rtc and test_light_sleep. Manual: sleep length off by +3 % on X035, −10 % on V006 | Hardware on V103, V4x7, X3x5 and M030, deepSleep length on standby series, checking against an external clock |
| RTC alarm (`CH32RV.setAlarm` / `enableAlarmWakeup`) | RTC series (build only) | Current: system::test_rtc_alarm (the callback lowers a line; lightSleep and deepSleep woken by the alarm, measured externally), selfsys::test_rtc_alarm (the DUT measures the time to the callback and lightSleep with the alarm). n/a on series without an RTC | Hardware results, alarms across settimeofday(), the struct tm form (mktime and TZ) |
| EEPROM API | Not provided ([flash-store](../guide/flash-store.md); internal flash is `ch32rv_flash.h` and Preferences) | — | — |

## Communication

Implementation: [Wire](../../libraries/Wire/src/), [SoftWire](../../libraries/Wire/src/SoftWire.cpp),
[SPI](../../libraries/SPI/src/), [SoftSPI](../../libraries/SPI/src/SoftSPI.cpp),
[HardwareSerial](../../cores/arduino/HardwareSerial.cpp), [HardwareSerialMode](../../cores/arduino/HardwareSerialMode.cpp),
[SoftwareSerial](../../libraries/SoftwareSerial/src/SoftwareSerial.cpp).

| Contract | Implementation | Current tests / old references | Missing guarantees / equipment needed |
|---|---|---|---|
| UART TX/RX, settings, buffers | Yes | Current: uart::test_uart_contract (round trip with an independent UART), test_uart_output_only, test_uart_formats (9600-1 Mbaud, 8E1, 8O1, 8N2, 7E1, 7O1, on the wire with WireSkein), test_uart_receive_errors (parity, frame, break, buffer full, overrun), periph::test_serial_routes (per Serial route), selfbus (self-check) | Every instance, sorting out what reset covers |
| UART hardware flow control (RTS/CTS) | Yes (not checked on the bench) | Current: uart::test_uart_flow_control (the DUT finds Serial's CTS / RTS pins among the probe's bare lines; with CTS high TX stays quiet, with it low 16 bytes go out; with an RTS threshold of 16, 32 bytes received without reading keep RTS high from the 17th byte until read, low after reading, 16 held and 17 readable) | Benches without both CTS / RTS on bare lines are skipped. The probe's UART has no CTS, so the peer stopping on RTS is not observed |
| UART RS485 (DE) | Yes (not checked on the bench) | Current: uart::test_uart_rs485 (a bare line as DE, two writes at 115200 and 1 Mbaud; WireSkein's `rs485` checks that the DE window covers the frame within 20 µs either side) | A bus through a transceiver (benches labelled `rs485_*`) |
| UART single-wire half duplex | Yes (not checked on the bench) | Current: uart::test_uart_half_duplex (only the DUT's TX pin, 9600, the probe's pull-up; DUT transmission (not echoed into its own receiver) and reception from the probe UART's TX. X033/X035, without open drain, skip reception) | Reception on X033/X035, fast speeds (pull-up rise time) |
| UART receive events (`onReceive()`) | Yes (not checked on the bench) | Current: uart::test_uart_receive_event (IDLE of 1 symbol, 10 symbols, 8 bytes of receive buffer), uart-dma::test_uart_dma_receive_event (the same with the DMA receive buffer) | Reproducing noise (NE) |
| UART DMA (`setRxBufferSize()`, `setTxBufferSize()`) | Yes (not checked on the bench) | Current: uart-dma::test_uart_dma_receive (4096 bytes at 1 and 2 Mbaud, FNV-1a), test_uart_dma_interrupts_off (all 400 bytes with interrupts masked for 1 s; with 640 bytes an overflow report and the newest 511), test_uart_dma_transmit (2048 bytes at 1 and 2 Mbaud, within 5 % and 1 ms of the longer of line time and write() time, including writes with interrupts masked). sketch_support/uart_dma | Contention for DMA channels (with CH32RVAdcStream), RTS with DMA receive, speeds above 2 Mbaud, overflows larger than one buffer lap (may be invisible) |
| SoftwareSerial | Yes (not checked on the bench) | Current: software-serial::test_software_serial (two bare lines, 8N1 at 9600, 57600 and 115200, 8E1, 8O1, 8N2 and 7E1 at 9600, both directions with the probe's UART) | Receiving faster than 115200, receiving while sending (lost, being half duplex), overlap with other interrupts |
| Wire master normal transfers | Yes | Current: wire::test_wire_output_only (the clock question: SCL from 20 kHz to 3.4 MHz, never faster than requested), wire::test_wire_repeated_start (the transaction question: repeated START and read/write with the probe's i2c-target, 20 kHz) | Instance/route, buffer boundaries, compatibility with other drivers |
| Wire master NACK/timeout/recovery | Yes (timeout, recovery, stretch. H417's hardware Wire is a known failure with a crushed clock; SoftWire passes) | Current: address NACK (wire::test_wire_output_only, selfbus::test_i2c_nack), wire::test_wire_data_nack (i2c-target's nack_from NACKs from byte n: 3; without it 0; no data to a target that is there: 0), wire::test_wire_timeout (the probe's gpio holds SCL, then SDA, then both: each 5 with the timeout flag within 50 ms, 2 on the next once released, also with the flag of the one before still set; i2c-target stretching 3 times the DUT's timeout: 5, passing within 2 tries once stopped), wire::test_wire_clock_stretch (i2c-target stretches 500 µs per byte; writes and reads pass), wire::test_wire_bus_recovery (the DUT stops at the 3rd bit of a read and the peer holds SDA; the next transfer may fail, the one after is 0; automatic bus clear). SoftWire runs the same tests (softwire::) | H417's hardware Wire (re-measure on a bench with external pull-ups) |
| Wire 10-bit, General Call, PEC | Yes (not checked on the bench) | Current: wire::test_wire_10bit (the controller up to the header NACK, since the probe's i2c-target refuses reserved addresses; target 0x2A5 gets writes, reads, another 10-bit and a 7-bit from the probe's i2c-controller), wire::test_wire_general_call (address 0 from the controller, on / off as target), wire::test_wire_pec (PEC on writes, read word with correct and wrong PEC). SoftWire the same (softwire::) | A peer that ACKs a 10-bit controller |
| Wire controller and target together, multi-master | Yes (not checked on the bench) | Current: wire::test_wire_controller_and_target (writes as controller while being a target, alternating with the probe's controller; then both write at once: the DUT gets only 2, the probe done, address NACK or lost, and the count received). n/a for SoftWire (one role at a time) | A test that deliberately loses arbitration (wire::test_wire_arbitration_lost is skipped: it needs a way to align the probe controller's START within one bit of the DUT's) |
| Wire slave receive/respond | Yes | Current: wire::test_wire_slave (the probe's i2c-controller as an independent master at 100 kHz: order and contents of onReceive / onRequest, register read with repeated START, 0xFF padding, the first 32 bytes, another address) | Callback context, recovery |
| SoftWire master | Yes | Current: softwire::test_wire_output_only and test_wire_repeated_start (the same questions as wire on any two pins), softwire::test_wire_data_nack, test_wire_timeout, test_wire_clock_stretch, test_wire_bus_recovery | |
| SoftWire slave | Yes (follows the lines from the START interrupt to STOP; confirmed on V003, V006, V103, V203, V205, X035, H417) | Current: softwire::test_wire_slave (the same questions as wire.slave on SoftWire's two lines, 100 kHz) | Upper bound of interrupt latency (fast clocks), overlap with other interrupts |
| SPI master | Yes | Current: spi::test_spi_output_only and test_spi_contract (mode/order, CS, round trip with the probe), spi::test_spi_crc (CRC-8 with setCRC / transferCRC), selfbus::test_spi_out / test_spi_in (self-check) | Data/buffer boundaries, real observation per clock |
| SoftSPI master | Yes | Current: softspi (the same questions as spi on any pins) | 8/16/32-bit/block, no MISO, clock floor |
| SPI slave (CH32RVSPISlave), SoftSPI slave (SoftSPISlave) | Both yes (SoftSPISlave confirmed on V203, V006, V205, V103) | Current: spi::test_spi_slave (the probe as master), softspi::test_spi_slave (the same questions on SoftSPI's four lines, 50 kHz) | SPI slave DMA boundaries, recovery. SoftSPISlave's top clock |
| The SPI library's peripheral mode (`SPI_HAS_PERIPHERAL_MODE`, `SPI_PERIPHERAL`) | Yes (SPI and SoftSPI; confirmed on V203, V006, V205, V103) | Current: spi::test_spi_peripheral, softspi::test_spi_peripheral (the probe as master, 4 modes and 2 bit orders, 4 bytes) | A master with bytes packed closely, long transfers |
| I2S (the I2S library, V30x, V4x7, H41x) | Yes (master output and input; confirmed on H417, V30x and V4x7 build only) | Current: spi::test_i2s (16 and 32-bit Philips, 24-bit left and right justified, 8 random frames of 16-bit mono, 32 kHz, WireSkein's i2s), spi::test_i2s_input (the probe's PWM into SD; the ratio of 1s and 0s in the slots read and the number of rising edges) | Real data input (needs I2S output on the probe), PCM, MCK, hardware on V30x and V4x7 |
| SerialDMSeq | Yes | Indirect use: the Console of many sketches | Independent contracts for loss, buffers, absent host, reconnection, reset. Supported probes and another observation path |
| SerialSDI | Yes | Current: console-sdi::test_console_sdi | Buffers, absent host, reset. RX is not expected |
| SerialDMDATA | Yes | Current: console-dmdata::test_console_two_way | Capacity, absent host, reconnection |
| SerialSoftUSB (USB on V003's GPIO, UIAPduino) | Yes (passes on UIAPduino, 3826 B/s, 0 transfer failures) | Current: softusb::test_softusb_echo (the PC reads and writes HID feature reports in 64-byte frames, and a round trip of 8000 random bytes all comes back; transfers dropped by the hub are filled by retries). softusb-hid and others also check the declared DFU runtime interface (`CH32RV`). softusb-upload::test_softusb_upload (arduino-cli uploads to a running sketch's `ch32rv-hid://`; SerialSoftUSB's CMD `B` brings up the HID bootloader at the same position, and after the upload the sketch returns and echo passes) | Other V00x boards, ports not through a hub |

Wire slave is tested even on DUTs with a single I2C by making the probe's i2c-controller an independent master (the old
loopback of I2C1 master and I2C2 slave inside one DUT is not used).

The existing external SPI decoding has an observation limit. Getting a fast capture is a different thing from verifying
the payload/mode at that speed. SoftWire/SoftSPI clock settings are a lower bound on the half-period, not a guarantee of
the achieved frequency. Hardware's exact frequency expectations are not applied to them as they are.

## Analog and timers

Implementation: [wiring_analog.c](../../cores/arduino/wiring_analog.c), [wiring_pwm.c](../../cores/arduino/wiring_pwm.c),
[CH32RVTimer.h](../../cores/arduino/CH32RVTimer.h), [Servo](../../libraries/Servo/README.md).

| Contract | Implementation | Current tests / old references | Missing guarantees / equipment needed |
|---|---|---|---|
| analogRead, channel/pad | Yes | Current: periph::test_adc (reads lines the probe drives), selfsys::test_adc_pads (self-check), selfcheck::test_vref | Mid voltages, accuracy (a manual test taking a curve with an external voltage source), instance choice, interference from other channels |
| analogReadResolution | Yes (narrower drops low bits, wider shifts left) | Current: periph::test_adc_resolution (lines the probe holds Low / High read at 8, 10, 16 bits and the chip's width: fits the width, the widened low bits are 0, Low under 1/4 and High over 3/4) | Conversion error at mid voltages (accuracy is a manual test) |
| analogReference | Compatibility no-op | Current: periph::test_adc_resolution (passing 0-3 keeps the High line over 3/4) | Accuracy of the real ADC reference (the analog supply) is a manual test |
| PWM analogWrite | Yes (including remap targets, per-pin AF and CHxN) | Current: signals::test_pwm (64, 128, 192 at 1 kHz, the end values, after stopping), signals::test_pwm_route (a pin on another route without a default PWM), signals::test_pwm_complementary (CHxN alone), selfcheck::test_pwm (self-check) | That switching routes stops the old route's PWM, load, conditions for sharing with other channels |
| analogWriteFrequency / Resolution | Yes | Current: signals::test_pwm (changing to 2 kHz and 500 Hz), analog::test_dac (12 bit) | Rounding, limits, effect on other channels |
| DAC analogWrite | Series with a DAC (V30x, V317, V4x7, H41x) | Current: analog::test_dac (reads the same pin back with analogRead) | Checking with an external voltmeter / reference ADC |
| tone/noTone | Yes | Current: signals::test_tone (440 Hz and 2 kHz, after noTone, 30 ms duration), selfsys::test_tone | Timer conflicts |
| `rgbLedWrite()` (WS2812 / SK6812, software) | Yes (every series build only) | Current: signals::test_rgb_led (one LED and three with `ch32rv_rgb_led_write()`, 60 MS/s; WireSkein's rgb_led judges the bytes and T0H, T1H, period and latch. One LED passed on 7 series) | Real LEDs, each clock entry (1.625 µs per bit at 8 MHz), chains of separate calls |
| ARGB hardware (the same `rgbLedWrite()` / `ch32rv_rgb_led_write()` on the ARGB pins of V4x7 and X3x5) | Yes (build only) | Current: signals::test_rgb_led_hardware (the same judgement as test_rgb_led plus 8 LEDs on the ARGB pin's line, 60 MS/s), selfsys::test_rgb_led_irq (during 100 LEDs, a 100 µs timer interrupt keeps intervals of 500 µs or less and at least half its count; on the software pin the interval is at least half the frame, as a control for the method. Masked interrupts catch up together afterwards, so counts alone cannot tell) | Bench lines (V407 has no probe line on PA15, X315 has no probe), real LEDs, frames over 65535 bytes (fall back to software) |
| Servo | Yes | Current: signals::test_servo (50 Hz, widths 544-2400 µs, after detach), selfsys::test_servo | Several channels, resource conflicts |
| Timer input (CH32RVTimerInput / CH32RVPulseCapture) | Yes | Current: signals::test_timer_input (period and high of the probe's PWM), signals::test_capture_after_pwm (can start on the same pin after stopping analogWrite) | Several channels, high frequencies, remap target pins |
| Per-edge capture (CH32RVInputCapture) | Yes (build only) | Current: signals::test_edge_capture (the probe's 1 kHz 25 % with CHANGE, RISING and FALLING, preferring CH3/CH4 or a pin on another route) | The callback form, queue overflow, signals with close edges |
| Complementary PWM, one pulse, output compare (CH32RVTimerOutput) | Yes (build only; not in V003's signals) | Current: signals::test_complementary (20 kHz, dead times of 500 and 1000 ns checked by WireSkein's dead_time at 20 MS/s, break and resume when there is a BKIN line), signals::test_one_pulse (single 50 µs and 1 ms pulses), signals::test_output_compare (TOGGLE at 500 Hz, FORCE) | Hardware trigger of one pulse, output compare callback, asymmetric dead time |
| User timers (timerBegin / timerAlarm), Ticker | Yes (build only; not in V003's signals) | Current: signals::test_hw_timer (an alarm every 250 µs, a single one at 1500 µs), signals::test_ticker (attach_us 500 and 100, once_us 2000) | timerWrite and timerStop, 64-bit overflow, several Tickers |
| Low-power timer (CH32RVLowPowerTimer, L103, H41x) | Yes (confirmed on H417, L103 build only) | Current: periph::test_lptim (bus clock period, LSI rate, sampled and asynchronous counting of CH1 edges at 1 kHz and 10 kHz, waking from lightSleep() on the LSI period) | Output (PWM, one pulse) and encoder (no lines), LSE, L103 hardware |
| ADC DMA (CH32RVAdcStream) | Yes | Current: periph::test_adc_stream (1-2 channels, frequency and duty of the probe's square wave), selfapi::test_adc_four_streams, test_adc_four_follow, test_adc_four_follow_timer, test_adc_scan_output (X305 / X315's four ADCs: all at once, `follow()` with delays of 0 and 4 clocks, on a timer, the count of rounds on pads); injected: selfapi::test_adc_four_injected | Sequences of 3 or more, long runs |
| HSADC (CH32RVHsAdc, H41x) | Yes | Current: periph::test_hsadc (20 Msps and 1.25 Msps). The resident H417 has no line on the HSADC pin (TODO) | Hardware results |
| Logic capture (CH32RVLogicCapture) | Yes | Current: logic | — |
| Pattern output to a port (CH32RVLogicOutput) | Yes (V003F4P6, V006, X035, V203, H417) | Current: logicout | — |
| SyncKit / TaskKit | Yes | Current: synckit::test_synckit_contract and test_taskkit_contract (no wiring, timer interrupts) | — |
| Timer ownership, takeover, release | Yes | Yes, limited: manual/uiapduino_timer_fixture | Generation, shared base/channel, stale owners, mixing PWM/tone/Servo, interrupt owner |

ADC rail tests are useful for detecting gross channel faults, but do not guarantee calibrated accuracy. A particular
unit's ADC fault or measured thresholds are not made a general spec for the series. Measuring a DUT's PWM with the same
DUT's pulseIn cannot detect errors in the shared time base.

## USB, power, HID

Implementation: [CH32RVUsbDevice](../../libraries/CH32RVUsbDevice/README.md),
[CH32RVUsbPd](../../libraries/CH32RVUsbPd/README.md), [UIAPduino HID](../guide/uiapduino-hid-upload.md).

| Contract | Implementation | Current tests / old references | Missing guarantees / equipment needed |
|---|---|---|---|
| Arduino USB initialisation, device API | CDC, HID, MIDI, vendor, MSC, CCID, NCM, audio, video, DFU runtime, WebUSB / MS OS 2.0 on X033/X035, V20x, V30x, V4x7, H41x, X305/X315 | Current: usb, usb-classes, usb-media (the PC as host), peer/usb/device (ESP32-S3 / ESP32-P4 / RP2040 as host). Manually checked: enumeration and behaviour of every example, CDC 32 KiB both ways, writing with `ch32rv isp flash --entry auto` | Suspend / resume, bulk transfers, telling results apart per controller (coverage items are still per series) |
| Arduino USB host API | USBFS on X035 R8T6/C8T6/G8U6/G8R6, V20x, V30x; second-generation USBHS on V4x7, X305/X315 (CH32RVUsbHost: HID, CDC, MIDI, MSC, vendor, CCID, hubs); H41x's USBSS (CH32RVUsbHcdUsbss) | Current: peer/usb/host (usb-peer-host / -classes on ESP32-S3, ESP32-P4 and RP2040; -input / -storage on RP2040). Gamepad, system, raw HID input, report descriptors, GET/SET_REPORT, Feature, SET_PROTOCOL, locks and layouts; two CDC ports with line settings and control lines; MSC LUNs and media not ready; MIDI messages and SysEx; vendor OUT requests; writes after one cut short by its timeout; endpoint halts and their clearing; CCID status, Escape, power off and card insertion/removal; plugging and unplugging the peer. Unsupported confirmed on hardware on F8U6 | Through hubs, low-speed devices, several devices. USBSS host: usb-peer-host, -classes, -input, -storage and -media run between two directly cabled H417s; still open are the return from U1-U3, isochronous with several bursts an interval, SS hubs, and large reads/writes with USB3 memory. A bench that can power SS peers in order (a USB3 hub that switches VBUS per port) |
| USB peers (CH32RV device ⇔ ESP32-S3 / ESP32-P4 / RP2040 host) | Every device class | Current: peer/usb/device (usb-peer / -classes / -net / -fs / -input on RP2040 and ESP32-S3, -media on ESP32-S3 / ESP32-P4; the RP2040 host has no isochronous) | Bulk UVC (EspUsbHost does not read it), full-duplex audio (S3 drops it), getting every microphone frame, suspend / resume and remote wakeup, packet boundaries, coexistence with the core. Communication after the peer resets is usb-ss-iso::test_usb_vendor_after_reset (the PC resets the port 3 times, it comes back at the same speed and round trips pass; H417's SS). Clearing STALL is usb-ss-iso::test_usb_vendor_halt with the PC's libusb (H417's SS; round trips after EPIPE, GET_STATUS and CLEAR_FEATURE whichever side halts), and for the FS / HS DCDs usb-peer-classes (the peer halts; what waited on the halted IN comes after the clear; the refusal on OUT with the RP2040 peer only). ACKs lost on the wire are usb-peer-classes with the RP2040 peer: at full speed only, so not the USBHS DCDs at high speed |
| Series differences in USB controller/speed | V103 (USB), V20x (USBFS, USBD), V30x/V317 (USBFS, first-generation USBHS), V4x7 and X305/X315 (second-generation USBHS), H41x (USBFS, USBHS, USBSS) | Current: writing the record's usb per controller runs the usb / usb-peer cases on that controller (USB_TEST_CONTROLLER). usb-ss-iso for USBSS only (isochronous Mult 0-2, IN and OUT, with the PC's libusb) | A vendor driver's existence alone is not support. Separating results per controller in coverage |
| ADC internal channels (Vrefint, temperature, VDD) and L103 offset calibration | Series with a temperature sensor or Vrefint other than V00x | Current: selfcheck::test_vref, selfsys::test_temperature. Manual: values checked on X035, L103, V103, V307 | Calibration values on V20x / V30x, checking against an external voltage |
| `analogReadMilliVolts()` | Yes (every series build only) | Current: selfapi::test_millivolts (a driven pin reads 80-110 % of the supply at 1 and 10 % or less at 0; wide bounds only) | Accuracy (a manual test taking a curve with an external voltage source), mid voltages |
| CRC (`CH32RV.crc32()`) | Yes (hardware on series with a CRC unit, software elsewhere; build only) | Current: selfapi::test_crc (known values, split computation, misaligned addresses) | Long data, use from interrupts at the same time |
| Random numbers (`ch32rv_random()` / `ch32rv_fill_random()`) | Yes (hardware on V30x, V4x7, H41x, software elsewhere; build only) | Current: selfapi::test_rng (not stuck, bits not too biased; statistical hints only), test_rng_words (no two of 2048 words alike), test_rng_boots (the first words of 32 restarts all differ) | Randomness quality (NIST and other tests), recovery from circuit errors |
| Interrupt priorities (`ch32rv_irq_set_priority()`) | Yes (every series build only) | Current: selfapi::test_priorities (two timers: the higher one nests into the lowered one's handler, not at the same level or the other way round) | 3 levels or more (V30x, M030, V5F), V103 (no HPE), lowering the core's interrupts (SysTick, USART) |
| IWDG (`wdtEnable` period) | All but M030 | Current: system::test_watchdog (250 ms and 1000 ms measured externally). Manual: 1 s reset | Long periods |
| Saving to internal flash (`ch32rv_flash.h`, examples FlashSettings / FlashSettingsTwoBanks) | Every series | Current: tests/instrumented/flash (every function and the refused ranges, reading back after a software reset, timing during writes). Manual (PERSIST-01 M19-M21): every function and both examples on 12 series, 130 power cuts of the two-bank form on V003, V203 and X035 | Automatic power cuts, endurance, retention per upload route (not promised) |
| Named values (the Preferences library) | Every series | Current: preferences (each type put and got, what is refused, an unchanged put that writes nothing, 50 random puts against a copy in RAM, the area's order, the neighbouring areas untouched, reading back after a software reset). On the host: tests/unit/test_preferences.py (in the shape of 5 series, units of 64 B to 8 KB: the power cut at any step of a write leaves the values before or after it, the area made larger and smaller, a flash that refuses the write, the generation wrapping) | Automatic power cuts on the chip, endurance |
| The printf family and floating-point output (`ch32rv_format.c`, the Floating Point menu) | Every series | Current: unit/test_core_format (6 configurations on a PC, compared with `snprintf`), unit/test_core_parse_float (parseFloat's 3 computations compared with the PC's `strtof`). Manual: on V003, X035 and V307, Double `Serial.print` / `String(float)` / `dtostrf` give the same output as before the core's formatter replaced them, Float output matches across the 3 series, `snprintf` truncation, ordering of `printf` and `puts`, parseFloat's 3 computations bit-identical to the PC. Manual: on series without an FPU, output computing float with integers matches the original float procedure (over 100 million cases and every float bit pattern on a PC, hashes on V003, X035 and V307 hardware) | Automatic hardware tests, output of the newlib options, ordering when mixed with `fputs` |
| Soft-float parts (`ch32rv_softfloat.c`: float/double conversion, `__clzsi2`, `__ctzsi2`) | Series without an FPU (double: series without a double-precision FPU) | Current: unit/test_core_softfloat (`__clzsi2`, `__ctzsi2`, `__extendsfdf2`, `__truncdfsf2` against the PC's results at edge values and 1 in 251; clang and lld confirm calls created after LTO reach the core's definitions). Manual: conversions and clz against the PC for every 32-bit value; on V003 and X035, 1.3-4.5 million conversions and 1 million clz bit-identical to libgcc's | Subtraction is compiler-rt's (it only calls addition) and not in the core |
| Time functions (`ch32rv_strftime.c`, `ch32rv_gmtime.c`, `ch32rv_localtime.c`, `ch32rv_tzset.c`) | Every series | Current: unit/test_core_strftime (`strftime` against a table of newlib 4.5 output, `tzset` against a table of newlib results (47 cases including broken TZ), `gmtime_r` against the PC's for 3 million cases). Manual: all of 30 million `strftime` / `gmtime_r` and 3 million `tzset` cases match newlib's sources compiled on a PC. On X035 the hash of 9000 outputs of `gmtime_r`, `localtime_r` and `strftime` matches newlib, and V003 too | Automatic tests of `localtime_r`, random comparison with newlib (manual, since it needs newlib's sources), hardware tests combined with `mktime` |
| Per-pin AF (Serial / Wire / SPI / PWM on V205 and X305 / X315), Serial6-9 | Implemented | Current: periph::test_serial_routes (per Serial route, labelled line pairs). Wire / SPI / PWM routes build only | Hardware for Wire / SPI / PWM routes |
| USB PD frame / fixed / PPS calculation | Yes | Yes, limited: unit/test_pd_frames, pd_selftest | Boundaries, invalid input and target differences. Native and hardware |
| USB PD sink negotiation | Implemented on X033/X035 | Current: pd (sink; needs the record's pd and PD wiring on the resident bench; TODO). Old: pd_sink, pd_vbus | Detach/reattach, source reset, faults, independent checking of negotiation and VBUS. A PD source and a voltmeter/power control |
| USB PD source | Implemented on X033/X035 | Yes, limited: unit/test_pd_frames_source (Source_Capabilities PDOs, Request validation), example builds | X035 to X035 (Rd detection and orientation, fixed/PPS contracts, Reset, PPS loss, removal, callback failures). Real voltages are out of range |
| UIAPduino HID upload recipe | Yes (external bootloader route) | Yes, limited: run_hardware's hid plus runtime on an independent console (hid and runtime both pass with a `?via=tty:` address opening the ESP32 probe over UART) | HID write → re-enumeration → sketch start, recovery, product pin map. UIAPduino and an independent console |

USB data is tested with peers per speed (RP2040 and ESP32-S3 for FS, ESP32-P4 for HS; "USB peer plan" in the
[test plan](../../tests/TEST_PLAN.md)) in both configurations: DUT host / peer device and DUT device / peer host. Board
roles are not fixed; each case's profile sets them. Host and device coverage and results are recorded separately.
Repeated testing with cheap CH32X035 peers (no case yet) and interoperability with independent implementations have
separate coverage rows. Passing USB data does not guarantee PD negotiation, voltages or the bootloader's HID.

## Series and the Arduino ecosystem

Implementation is the board/variant definitions and the platform recipes. The existence of an old check does not mean a
current pass/fail gate.

| Contract | Implementation / definition | Old references (not in place in the new suite) | Missing guarantees |
|---|---|---|---|
| board/part/options and generated files | Yes | unit, build/generated, compile matrix | Combining the contract of generating from the source of truth with the build targets. Redesign status tests that depend on how document tables are written |
| Series start-up/clock/interrupt/registers | Yes | build/startup, clock_prescaler, crt0_probe/reg_probe | Parts/packages/routes and clock conditions beyond the representatives. Make unit's compiler dependence explicit |
| API compatibility of the examples | Yes | compile/examples/profile matrix | Separate compiling from behaviour. Unsupported profiles excluded with reasons |
| Compatibility with external Arduino libraries | Compatible APIs such as TwoWire/SPI | Mostly compiling; interoperability with dedicated drivers is limited | Fix representative drivers and test reads and writes with known devices/peers |
| Package installation, FQBN resolution | Yes | build/package | Isolation and no-overwrite conditions, dependency resolution, reinstall, real upload/monitor contracts |
| upload/reset/monitor | Recipes exist | Indirect use in unit/recipe and hardware tests | Minimal E2E distinguishing P4/LinkE/Link/HID, preventing wrong targets, reconnection |
| discovery / udev | Recipes/rules exist | unit/recipe, build/vendor/udev | Real enumeration on Linux, permissions, identity, re-enumeration, choosing among several DUTs |
| UIAPduino product pins/routes | Defined | unit/compile, manual fixture/pin_map | Separate the product's public pin contract from the generic series contract and connect it to HID E2E |
| Probe protocol / TCP internals | External implementation | Mixed into trace/tcp_link | This core keeps only DUT E2E. Internal checks move to the ch32rv/probe side |

Ethernet (Network's NetworkEthernet, current: eth) and SD (SD over SPI and SD_MMC over SDIO, current: sd::test_sd_spi and
test_sd_sdio) have public APIs and tests. Things the silicon has but the core does not are not implemented yet and are
to be built (planned items in coverage.toml; listed in [Unimplemented features](unimplemented.md)). The denominator is
the silicon's features (excluding BLE).

## How the contract matrix is made

Each row ties together a contract ID, implementation scope, test definition, target/profile, required fixture
capability, observation method and expected values. Implementation scope comes from parts/packages and code conditions;
test scope comes from assertions. Test file names, listed profiles or console use alone do not add guarantees.

After common contracts are checked on series representatives, difference contracts for instances/routes/ABI/product pins
and so on are added. P4/LinkE/Link/HID do not add to the API denominator; they are an axis of per-route integration.
Not implemented, test not defined, equipment missing, not run and run failed are tallied separately. The concrete
target/wiring matrix is made by connecting the local equipment schema with the contract definitions; this inventory's
tables are not used as a hardware PASS table.
