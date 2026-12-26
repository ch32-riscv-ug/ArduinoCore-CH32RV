# Series caveats

[日本語](chip-caveats.ja.md)

Behaviour that trips you up if you do not know about it. Most items are not in the official errata.
Errata items are listed too when they affect how the chip is used (the errata ids are those
in ch32-device-data's `curated/errata.csv`).

Each item has three parts.

- **What happens:** what was seen.
- **Core:** what this core does about it. A sketch that uses only the Arduino APIs can mostly ignore these.
- **When you write it yourself:** what you need when you touch registers directly, write your own interrupt handlers, or
  bring in code from WCH's EVT.

The details are in code comments (the file names are given). Items whose cause is not yet known are marked
"Under investigation".

## Common to every series (QingKe)

| What happens | Core | When you write it yourself |
|---|---|---|
| On V3B / V3F / V4 cores the sketch runs in U mode. Reading or writing mstatus is an illegal instruction (mcause 2) and stops in the trap handler | `interrupts()` / `noInterrupts()` and the core's internal `ch32rv_irq_save()` / `ch32rv_irq_restore()` use CSR 0x800 (gintenr) (`internal/ch32rv_irq.h`) | Do not write things like `csrci mstatus, 8` to stop interrupts. Use `noInterrupts()` or gintenr (0x800). V2 cores and V103 (V3A) run in M mode and use mstatus |
| EVT's `TIM_ICPolarity_BothEdge` (setting both CCxP and CCxNP) does not capture both edges. CCxP wins and only falling edges are captured (TIM1 / TIM2 on V003, X035, V205, V203; TIM1 on H417). Both edges are captured when channel 1 takes its input from TRC with SMCFGR's TS set to TI1F_ED (on everything measured; with CTLR1's CAPLVL, bit 16 of CHxCVR holds the level before the edge; this worked even on V203, whose RM has no CAPLVL), and with H417's AUX CAP_ED (CH2–4, CCxS = 11; bit 16 is not filled) | `CH32RVInputCapture`'s CHANGE captures rising edges on one channel of a pair (1-2, 3-4) and falling edges on the other (works on every series; it does not use SMCFGR, so it does not clash with the timer's other leases) | To capture both edges on one channel, use TRC + TI1F_ED (channel 1 only; uses the whole timer's SMCFGR) or H417's AUX |
| On every series except V103, the hardware saves registers on interrupt entry (HPE) | Interrupt handlers are made with `CH32RV_INTERRUPT` (WCH-Interrupt-fast) (`internal/ch32rv_interrupt.h`) | When you write your own interrupt handler, add `CH32RV_INTERRUPT` or use a core entry point such as `attachInterrupt()`. The ordinary `interrupt` attribute also works, but the registers are saved twice and it is slow |
| The reset flags after waking from standby differ by series. V307 sets SBF, V203 only WUF, and V103 leaves nothing | `CH32RV.getResetReason()` maps these to `CH32RVResetReason::DeepSleep` (`ch32rv_power.c`) | Do not read RCC_RSTSCKR yourself to decide why the chip woke. Use `getResetReason()` |
| While the core sleeps in WFI, the bus masters stop on V003, V20x, X03x and V30x: a DMA does not advance until the next interrupt, and bytes received over USB can come out changed. AHBPCENR's SRAMEN does not help. On X305 and X315 a DMA goes on and its completion interrupt comes, but what it writes to the SRAM is lost (on V00x, V205, L103, V4x7, H41x and M030 they go on, and the DMA's completion interrupt ends the WFI) | Neither `delay()` nor CH32RVDma's `wait()` uses WFI. `CH32RV.idle()` and `waitForPin()` do not sleep while a DMA, USB, the network and the like is at work (`ch32rv_wfi.c`). `lightSleep()` stops HCLK altogether (DMA stops too) | Do not wait for a DMA transfer in WFI. Read its completion flag instead |
| The reset flags (RCC_RSTSCKR) are not cleared until RMVF is written. They stay at the oldest reset | `getResetReason()` reads them on the first call and clears them | The UIAPduino bootloader stays only while the NRST flag is set. A sketch that calls `getResetReason()` in setup() clears that flag ([HID upload for the UIAPduino Pro Micro CH32V003 V1.4](../guide/uiapduino-hid-upload.md)) |
| With a timer's complementary outputs, clearing both CCxE and CCxNE disables the outputs even with OSSR = 1, and the pins float (V205) | `CH32RVSixStep`'s stopped phase is forced inactive with only CCxE set, so CHxN is also driven Low by OSSR | When stopping a phase, do not clear both enable bits. Stop it with forced inactive |

## What the core makes up for (emulation and substitutes)

Places where the core makes up in software for features the chip lacks or for the chip's quirks. The Arduino APIs look the
same as on other platforms, but speed, what survives a power cut and so on differ.

| Feature | Series | The chip's situation | What the core does | Differences and cost |
|---|---|---|---|---|
| `OUTPUT_OPENDRAIN` | X035 / X033 | The GPIO has no open drain | Switches the pin mode: High to a floating input, Low to a push-pull 0 (`wiring_digital.c`, `ch32rv_gpio_od_write()`) | Each switch reads and writes the configuration register, so it is slower than the real thing. One `digitalWrite()` takes 74 cycles against 54 for push-pull (1.1 µs and 1.5 µs at 48 MHz; V205, which has a real open drain, takes 11 cycles for both. All are values for a constant pin with the function inlined; called as a function, X035 push-pull takes 134 cycles, most of it instruction fetch with 3 flash wait states). The upper limits of SoftWire and 1-Wire drop. Hardware I2C is unaffected, because the chip switches to open drain by itself |
| `UsartSPI` MSBFIRST | All series | The USART only sends least significant bit first | Reorders the bits of each byte (`HardwareSerialSync.cpp`) | A few instructions slower per byte |
| `rgbLedWrite()` | Pins other than those of the WS2812 block (ARGB) | No peripheral outputs WS2812 (only on PA15 of V4x7 and PA15 / PD3 / PD4 of X3x5) | Stops interrupts and outputs the bits in software (`ch32rv_rgb_led.c`) | Interrupts stop for about 30 µs per LED (24 bits). Interrupts during that time are delayed |
| `analogReference()` | All series | The reference voltage cannot be chosen (the ADC always uses the analog supply) | Does nothing when called (`wiring_analog.c`) | Readings are always a ratio to the supply voltage |
| `analogReadMilliVolts()` | All series (except M030) | — | Measures the supply voltage against the internal reference (Vrefint) on every call and converts to mV from it | M030 has no Vrefint and assumes a 3300 mV supply. On early-lot X035, IN15 (Vrefint) is off |
| `ch32rv_random()` | Series without a random-number peripheral (RNG) (all but V30x, V4x7, H41x) | No RNG peripheral | Mixes the chip ID and the SysTick value in software (`ch32rv_random.c`) | Not for cryptography (predictable to someone who knows how). When you need the real thing, use `ch32rv_rng_read()` (false on series without it) |
| `CH32RV.getUniqueId()` | All series | Of the 96-bit ID, the top 32 bits (UNIID3) do not differ between chips (errata `esig-uniid3-not-unique`) | Uses only the low 64 bits | The ID is 64 bits |
| RTC backup registers (`ch32rv_backup_*()`) | H41x, X305 / X315 | No backup data registers (BKP) | Kept in a `.noinit` area of RAM (`internal/ch32rv_rtc.h`) | They survive resets that keep RAM powered, but are lost when power is cut (VBAT does not keep them either). The RTC also counts again from 1970 |
| `lightSleep()` / `deepSleep()` and the IWDG | All series | A running IWDG cannot be stopped | Splits the sleep into pieces shorter than the IWDG period and feeds the IWDG in between (`internal/ch32rv_power.h`) | With the IWDG in use, the chip wakes many times during a sleep (and draws more current for it) |
| Keeping the RAM through `deepSleep()` | V103, some V30x chips | V103 has no bits that keep the RAM powered in standby, and on some V30x chips they do not take | Writes the bits, reads them back, and `keepRamInDeepSleep()` returns `false` when they did not take | Keep values with `setBackupRegister()` or in flash |
| `millis()` during sleep | All series | SysTick stops during sleep | Adds back the time measured by the auto-wakeup (AWU). When woken by a pin and the length is unknown, it adds nothing and advances `ch32rv_time_domain` | When woken by a pin, `millis()` falls behind by that sleep |
| `attachInterrupt()` | All series | There is one EXTI line per pin number (line 3 is one of PA3, PB3, PC3) | The pin attached later replaces the earlier one (`wiring_interrupts.c`) | PA3 and PB3 cannot both be interrupts. There is no error; the earlier one is silently detached |
| Writes right after enabling a peripheral clock | H41x | V5F is 4 times faster than the peripheral bus, and writes take effect late | Reads RCC back before writing. Rereads MOE and the like until they take effect | A few instructions inside the core. When you write registers yourself, the same is needed (see the H41x section below) |

## When connecting with a debugger (WCH-LinkE / WCH-Link)

| What happens | Core / ch32rv | When you write it yourself |
|---|---|---|
| Attaching to a running chip corrupts one register. V103 (Link CH549) overwrote s1 with the chip ID, and V205 (LinkE fw 2.22) overwrote s0 with 0xE000D004. On H417's V3F, a0 became 0 about once in two. The next read or write raises an alignment exception or an access fault | ch32rv restarts the chip after attaching to avoid it | Measurements that attach to a running sketch and read values many times must assume the corruption. Read only once per reset. If you see an unexplained crash only right after attaching, suspect this first |
| Attaching reconfigures the chip's clock. On H417 the HSE was cut and the USB SS link had to re-establish | ch32rv's discovery does not attach to the chip behind a LinkE | In tests that look at the clock or USB state, start after attaching. If you use USB SS, connect the terminal before starting SS |
| On H417, writing with a LinkE while UHSIF is running fails with "read-back mismatch". Stopping the CPU does not stop the DMA, which overwrites the write loader | — | Stop UHSIF in the sketch before writing ([Analysis of the CH32H417 UHSIF](../dev/h417-uhsif.md)) |

## CH32H41x (H417 / H416 / H415)

A chip with assumptions different from the other series: it has two cores, and the CPU is much faster than the peripheral
bus. The CPU Core menu defaults to V5F; V3F starts and wakes V5F.

| What happens | Core | When you write it yourself |
|---|---|---|
| V5F (400 MHz) is 4 times faster than the peripheral bus (100 MHz), and writes take effect late. The first write right after enabling a clock was lost (WWDG_CFGR stayed at its default, and the first output on a pin right after reset did not appear) | After enabling a clock, reads an RCC register back before the next write (`internal/ch32rv_registers.h`) | After enabling a peripheral's clock, read the RCC register back once before writing to that peripheral |
| Reading right after writing can still return the old value. Reading TIM1's BDTR right after writing MOE still gave 0 | `CH32RVComplementaryPwm::resume()` rereads up to 64 times | Do not decide on a value read right after writing it. Reread until it takes effect, or use a read-back to wait for the write to complete |
| RTC's RTCSEL, written right after a backup-domain reset, was lost (only RTCEN was set, and the RTC had no clock) | Reads each item back before writing the next (`ch32rv_rtc.c`) | Write RCC_BDCTLR one item at a time and check each by reading back |
| Without the AFIO clock, writes selecting a pin function are lost and the pin stays without its function (an analogWrite() pin stuck High) | Enables the AFIO clock before selecting a function (`internal/ch32rv_gpio.h`) | Enable the AFIO clock before writing AFIO registers |
| RCC_RSTSCKR is at 0x28 (0x24 on other series). Reading 0x24 does not give the reset reason | Uses the per-series location (`internal/ch32rv_registers.h`) | When bringing in code from another series than EVT's, fix the location of RSTSCKR |
| PFIC_SCTLR is one register for the two cores. The V3F's wait sets SLEEPDEEP, so a plain WFI on the V5F stops the chip. That stop restarted a running low-power timer's count and raised its period-end interrupt | The core's WFIs (`lightSleep()`'s rest under a second, `CH32RV.idle()`) clear SLEEPDEEP before sleeping and put it back after | When you write a WFI of your own on the V5F, clear SLEEPDEEP before it and put it back after |
| If V5F spins on the same word of the shared SRAM without pause, V3F is locked out of that bank and the whole chip stops | The core's V3F waits with WFI (waiting for an event) (`crt0_ch32.S`) | Do not spin on a flag in the shared SRAM without pause when waiting between the two cores. Use IPC or HSEM |
| picolibc's malloc has no lock across cores. When the two cores allocated at the same time, the heap was corrupted | In V5F builds, malloc / free and so on are wrapped in an HSEM lock (`ch32rv_heap_lock.c`) | When both cores use dynamic allocation, use the core's malloc (do not bring your own allocator) |
| The I2C input clock is HCLK itself and cannot be divided. It exceeds the FREQ field's limit (60 MHz) | Caps FREQ at 60 | The I2C speed can come out slower than the standard's limit ([peripheral support table (by family)](peripheral-support.md)) |
| When USART interrupts keep coming with V5F reading the vector table and rodata in the shared SRAM and writing to .bss, V5F hangs. It stays "running" and cannot be stopped even by the debugger (with a stream of short commands and replies, this happens after tens to thousands of them) | The same layout as EVT's V5F: vector table, code and rodata in ITCM; .data, .bss and the stack in DTCM. For large images that overflow ITCM (128 KB), the overflow goes in the shared SRAM | If a large image that uses Serial a lot hangs, set CPU Core to V3F or move the console to DMSeq ([debug output](../guide/debug-output.md)) |
| The SAI's SPDIF parity is computed over DATAR[23:0] (the 24 sample bits) only. RM 36.3.8 table 36-4 says [26:0], but subframes with exactly one of V, U and C set had wrong parity, and setting both U and C gave correct parity (H417, WireSkein's spdif) | Sets U equal to the channel-status C, keeping the number of ones in V, U and C even (the I2S library's `I2S_MODE_SPDIF_TX`) | When you write V, U and C yourself, keep the number of ones even |
| On the evaluation board, PB8 / PB9 are shared with SWD. VIO18 is 1.2 V at startup | Handled by the board definition | [Writing to and recovering the CH32H417 evaluation board](../dev/h417-bench.md) |
| Right after waking from stop, the RTC counter reads stale until RSF is set (the RM's "special read-write"). With the stale value, the alarm interrupt judged the sketch's alarm "still early", rewrote it to a value already past the sleep, and it never rang | Rereads the RTC inside the alarm interrupt before comparing (`ch32rv_rtc_resync()`) | When reading the RTC right after waking, clear RSF and wait for it to be set |

## CH32X035 / X033

| What happens | Core | When you write it yourself |
|---|---|---|
| At 48 MHz with fewer than 2 flash wait states, instructions are misread and it stops before setup() | Sets the wait states before raising the clock (`wiring_time.c`) | When you change the clock yourself, increase the wait states first |
| The LSI is 46.9 kHz (128 kHz on other series). The calibration window for sleep time is long, and the first lightSleep() after startup was about 100 ms longer than asked (317 ms for 200 ms) | Shortened the calibration window for X035 (`ch32rv_power.c`) | The very first sleep may be a little longer |
| A USART in synchronous mode does not set TC until it has sent once. end() waited for the end of transmission and never returned | end() in synchronous mode does not wait for the end of transmission (`HardwareSerial.cpp`) | Before waiting for TC, check that something was sent at least once |
| PA16–PA23 cannot be driven with BSHR like the other pins (use BSXR / BCR) | `digitalWrite()` and friends use the per-series registers | Code that drives pins directly must treat PA16 and above separately |
| The GPIO has no open-drain output. CNF = 01 in output mode drives High just like push-pull (errata `x035-no-gpio-open-drain`). Only AF open drain (CNF = 11) releases the line, and then the peripheral owns the pin | `OUTPUT_OPENDRAIN` emulates it by switching Low to a push-pull 0 and High to a floating input (`wiring_digital.c`). SoftWire does the same | Do not write CNF = 01 in the register and assume open drain. When driving I2C or 1-Wire lines yourself, switch between input and Low output |
| PC16 / PC17 are USB PHY pins, and while AFIO_CTLR's USB_PHY_V33 (part of the reset value 0x45) is set, open drain drives High instead of releasing. I2C peers could not ACK, and Wire routes 2 / 4 always got an address NACK (errata `x035-usb-pads-open-drain`) | Clears USB_PHY_V33 when either pin becomes an output (`internal/ch32rv_gpio.h`). When USB starts, the USB side sets it again | When using PC16 / PC17 for I2C or the like, clear USB_PHY_V33 |
| Early lots (the fifth digit from the end of the lot number is 0) cannot use hardware I2C. Enabling I2C1 makes SDA drive High push-pull even when idle (both in AF open drain and push-pull). The same lots also cannot use ADC channels 3, 7, 11 and 15; IN3 and IN7 return the previous channel's value (IN2, IN6), so they are plausibly wrong (errata `x035-adc-ch-i2c-unavailable`) | The chip's lot cannot be read, so the core does not tell them apart | On early-lot chips, use SoftWire for I2C. Do not trust ADC channels 3, 7, 11 and 15. If the marking cannot be read, check whether IN3 reads the same as IN2 |
| In packages other than F8U6 and D8U6, PC10 and PC17, and PC11 and PC16, are connected inside (errata `x035-pc10-pc17-bonded`) | — | Do not make both pins of a pair outputs at the same time |
| On C8T6, PA9 / PB9 / PB17 / PC17 have CNF fixed at `01`, and only MODE can be written (writing the 16 values gives `0→4, 1→5, 2→6, 3→7, 8→4, b→7 …`). They can be floating inputs, but pulls do not work and they cannot be AF outputs. USART4 routes 3 and 5, SPI1 route 1, and I2C1 routes 2 and 4 cannot be used on this part. PC17 is explained by note 4 of datasheet V2.3, but PA9 / PB9 / PB17 are not described | Not distinguished by part number | On C8T6, do not ask for pulls or AF outputs on these four pins. Choose other values for the routes above |
| A compare match on the first count right after a timer update was lost | `CH32RVPhaseShift` and others start the counter one count early so the match does not fall on the first count (`CH32RVTimerGroup.cpp`) | Do not rely on a match on the first count right after an update (UG) |

## CH32V003 / V002 / V004 / V005 / V006 / V007 (V00x)

| What happens | Core | When you write it yourself |
|---|---|---|
| RAM is small, 2 KB (V003). Adding HardwareSerial's code and buffers (64 + 64 bytes) may not fit together with other features | The test console stays on DMSeq on chips with less than 4 KB of RAM | Using DMSeq or SDI for the console saves RAM ([debug output](../guide/debug-output.md)) |
| On the V006 family (V002 / V004 / V005 / V006 / V007 / M007), the AFIO remap register PCFR1 is at `0x4001000C` (EXTICR at `0x40010008`). Writing to `0x04` as on other series has no effect (CH32V00XRM and the hardware) | `CH32RV_AFIO_PCFR1_OFFSET` is set per series (generated from the device data) | When you write the remap yourself, use the series' `CH32RV_AFIO_PCFR1` |
| Interrupt entry is slow and misses the start bit of the next frame when frames come back to back. SoftwareSerial dropped every other character at 115200 (V006 and X035) | SoftwareSerial reads following frames inside the same interrupt (`SoftwareSerial.cpp`) | When you write a software UART or similar yourself, assume the next edge comes sooner than the interrupt response |
| Writing 0 to V003's ADC CTLR1 also clears CALVOLSELECT (bits 26:25, reset value 01), and the self-calibration in that state stays about 100 counts low. VDD derived from Vrefint was about 35 % high (4.45 V on a 3.3 V board) | Keeps the reset value when writing CTLR1 (`CH32RV_ADC_CTLR1_RESET`) | Do not write the whole ADC CTLR1 |
| A stopped V006 timer holds its output at the value of the last clock. Moving CNT or forcing Low while stopped does not change it | To make the output Low while waiting, forces Low and runs the counter for a few counts before stopping (`restartCounter()`) | To change the output of a stopped timer, run it briefly |

## CH32V103

| What happens | Core | When you write it yourself |
|---|---|---|
| The USART word length (CTLR1's M) changes only after a write that stops both transmit and receive (TE and RE). Address wake-up (RWU) is set only by the write after the one that enables the UART (sets UE) | Ordered the writes to match (`HardwareSerialMode.cpp`) | When you set up 9-bit or multiprocessor mode yourself, stop TE and RE before changing M, and set RWU in the write after the one that sets UE |
| There is no HPE (QingKe V3A). The vector table is a list of jump instructions, not addresses | Interrupt handlers are made with the ordinary `interrupt` attribute | When bringing in code from outside EVT, mind the different vector-table format |
| It has U mode but no gintenr | The sketch runs in M mode | Use mstatus to stop interrupts (the core's `noInterrupts()` is enough) |
| Waking from standby leaves no reset flags at all | `getResetReason()` maps it to a wake from sleep | Same as "Common" above |
| The RTC alarm flag (ALRF) is set one count after the ALR value. Right after it is set, CNT still reads the ALR value | Writes one less, as on other series, and rereads the RTC in the alarm interrupt | Write one less than the target second to ALR |
| WFI waiting for a sub-second remainder with SysTick never ends (QingKe V3A) | On V103 only, the remainder of a sleep is waited out awake | On V103, do not use WFI woken by SysTick for waiting |
| While TIM3's clock is on, PB0 and PB1 belong to TIM3 (CH3, CH4), and TIM1's CH2N and CH3N on remap 1 do not come out, even with TIM3's channels off. PA7 (TIM3 CH2 and TIM1 CH1N) is not affected | A released timer's clock is turned off too (`ch32rv_timer.c`) | While PB0 / PB1 serve as TIM1's CHxN, do not use TIM3 for anything else either (PWM on another pin, for example). If you need both, put TIM1's CHxN on PB13–PB15 (the default route) |

## CH32V20x / V30x / V407 / V467

| What happens | Core | When you write it yourself |
|---|---|---|
| When entering standby with LPDS set together with PDDS, V203C8T6 did not wake on the alarm | Enters with PDDS only, as EVT does (`ch32rv_power.c`) | When you write the standby entry yourself, use PDDS only, as EVT does |
| V205 did not wake from standby on the alarm with the sleep setting (bits 10–11 of PWR_CTLR) at 01 | Uses 10 | Match V205's standby steps to the core's settings |
| lightSleep() on V205 / L103 / M103 enters stop mode 1 (LPDS = 0). With LPDS = 1, entering without setting FLASH_LP did not come back | Uses stop mode 1 | To use stop mode 3 for lower current, set FLASH_LP first |
| The same (USART, remap value) can mean different pins on different dies. On V203C8T6 (D6 die), USART4 value 0 is PB0 / PB1 (PC10 / PC11 on the D8 die). D6 has neither the remap bits for USART2 (bit 3) and USART3 (bits 4, 5) nor PCFR2 bit 26 (writes do not read back). Pins the die lacks always read 0 in the GPIO configuration | Choosing a part number keeps only that part's routes (`variants/CH32V203/pins_arduino.h`) | When you write route values yourself without choosing a part number, check the die differences |
| The I2C input clock (FREQ) is 4–60 MHz. A fast APB1 falls outside the range | Divides APB1 for each CPU Clock item to keep it at 60 MHz or less | If you change the APB1 divider yourself, the I2C speed shifts |

## CH32L103 / M103

| What happens | Core | When you write it yourself |
|---|---|---|
| The stop mode for lightSleep() is the same as above (stop mode 1) | Uses stop mode 1 | Same as above |
| The ADC calibration (CTLR2.CAL) needs bit 9 of an undocumented FLASH word (0x4002202C, "offset calibration", behind the flash keys and the lock at bit 29 of 0x40022034) set first, as the EVT's `ADC_FIFO_Cmd()` does. Without it the calibration leaves every conversion about 530 counts high or more (0 V read 536-1550) | Sets the bit before calibrating, and puts FLASH_CTLR.LOCK back (`wiring_analog.c`) | Set the bit before `ADC_StartCalibration()`, or call `ADC_FIFO_Cmd()` first |
| The ADC is in its low-power mode after reset (ADC_LP of ADC_CFG 0, for up to 1 MS/s). At the shortest sample time (1.5 clocks) it then converts at 3.4 MS/s, past the chip's 2.4, and a pin at 3.3 V read after one at 0 V comes out about 3500 instead of 4095 | `CH32RVAdcStream` and `analogContinuous()` set ADC_LP in the steps above 1 MS/s (`ch32rv_adc_run.h`) | Set ADC_LP = 1 above 1 MS/s. The sample times change with it (7.5 clocks at the least) |

## CH32M030

| What happens | Core | When you write it yourself |
|---|---|---|
| The auto-wakeup (AWU) divider is fixed, and one count (about 150 ms) is the shortest. The first sleep after startup is up to about 300 ms longer for calibration | Measures one period on the first sleep (`ch32rv_power.c`) | Not suited to repeated short sleeps |
| The I2C input clock is HCLK itself and exceeds FREQ's limit (48 MHz) | Caps FREQ at 48 | The I2C speed can come out slower than the standard's limit |

## CH32X315

| What happens | Core | When you write it yourself |
|---|---|---|
| The I2C input clock is HCLK (240 MHz) itself, cannot be divided, and exceeds FREQ's limit (60 MHz) (EVT writes HCLK's value as is and overflows the field) | Caps FREQ at 60 | The I2C speed can come out slower than the standard's limit |
| CAL_AUTO (bit 6) of the ADC's CTLR2 has reset value 1 (hardware auto-calibration). Writing the whole register clears it (the effect on readings was small) | Keeps the reset value when writing CTLR2 (`CH32RV_ADC_CTLR2_RESET`) | Do not write the whole ADC CTLR2 |
| On at least PA0 to PA2, PA5, PA6, PA15 and PD3 with a wire on them, a line that was low and went high only briefly comes down slowly when only a weak pull-down (the internal one, about 45 kΩ) is left on it: up to about 30 µs instead of 1 µs. Going up with a pull-up is not slowed | Nothing: a line that is driven low is not affected | Wait before reading, drive the line low first, or use a stronger external resistor |

## Related

- [Peripheral support table (by family)](peripheral-support.md): what each peripheral supports, and its limits
- [How to structure a sketch](../guide/sketch-guide.md): how to write interrupts and disable them
- [Debug output](../guide/debug-output.md): which console to use
- [How the CH32H417 cores are used](../dev/h417-cores.md): the design of
  the two H41x cores
