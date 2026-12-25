"""English text for the peripheral table (docs/reference/peripheral-support.md).

peripheral_matrix.py keys every row by its Japanese name and keeps the Japanese status in STATUS. This file gives the
English for the same rows: the row name where it is not already English, the API where it has Japanese in it, and every
note. peripheral_matrix.py refuses to write the table when a row lacks its English here, so a row added in Japanese
only cannot slip into the English page untranslated.
"""

STATE = {"実装済": "Implemented", "一部実装": "Partial", "未実装": "Not implemented", "除外": "Excluded"}

GROUP = {
    "basic": "Basic peripherals",
    "analog": "Analog and touch",
    "usb": "USB",
    "comm": "Communication and external buses",
    "debug": "Debug output",
    "rtos": "RTOS",
}

NAME = {
    "EXTI (外部割込み)": "EXTI (external interrupts)",
    "PFIC (割込みコントローラ)": "PFIC (interrupt controller)",
    "RCC (クロック)": "RCC (clock)",
    "PWR (低消費電力)": "PWR (low power)",
    "FLASH (自己書き換え)": "FLASH (self-programming)",
    "BKP (バックアップレジスタ)": "BKP (backup registers)",
    "HSADC (高速ADC)": "HSADC (high-speed ADC)",
    "DFSDM (ΣΔフィルタ)": "DFSDM (ΣΔ filter)",
    "PIOC (プログラマブルIO)": "PIOC (programmable IO)",
    "SAI (音声)": "SAI (audio)",
    "UHSIF (高速パラレル)": "UHSIF (high-speed parallel)",
    "DVP (カメラ)": "DVP (camera)",
    "ARGB (LEDドライバ)": "ARGB (LED driver)",
    "SDI print (debug出力)": "SDI print (debug output)",
    "DMDATA mailbox (debug出力)": "DMDATA mailbox (debug output)",
    "DMSEQ console (debug出力)": "DMSEQ console (debug output)",
    "TIM 入力捕捉": "TIM input capture",
    "TIM エンコーダ": "TIM encoder",
    "TIM 相補PWM・デッドタイム・ワンパルス": "TIM complementary PWM, dead time, one pulse",
    "ADC 連続・DMA・トリガ": "ADC continuous, DMA, trigger",
    "ADC アナログウォッチドッグ": "ADC analog watchdog",
    "ADC デュアル": "ADC dual",
    "コンパレータ": "Comparator",
    "PVD (電圧検出)": "PVD (voltage detection)",
    "MCO (クロック出力)": "MCO (clock output)",
    "USART フロー制御 (RTS/CTS)": "USART flow control (RTS/CTS)",
    "USART 1線半二重": "USART single-wire half duplex",
    "USART 受信イベント (IDLE)": "USART receive event (IDLE)",
    "HSE (外部水晶)": "HSE (external crystal)",
    "PMP (メモリ保護)": "PMP (memory protection)",
    "V5F (2つ目のコア)/HSEM/IPC": "V5F (second core)/HSEM/IPC",
    "RAM実行": "Running from RAM",
    "AWU (自動起床)": "AWU (auto wake-up)",
    "オプションバイト": "Option bytes",
    "ソフト USB（GPIO、LS device）": "Soft USB (GPIO, LS device)",
}

API = {
    "DAC": "analogWrite(CH32RV_DACn_PIN), CH32RVDac (triangle wave, noise, DMA playback, timer trigger)",
    "USB PD": "`CH32RVUsbPd` (library: `USBPD`, `USBPDSource`)",
    "CAN": "`CAN` (Arduino_CAN library, ArduinoCore-API's HardwareCAN)",
    "I2S": "`I2SClass` (I2S library, the shape of ESP_I2S)",
    "HSE (外部水晶)": "Clock Source menu",
}

NOTE = {
    "EXTI (外部割込み)":
        "GPIO lines: 24 on X033/X035 and X305/X315, 16 elsewhere. Lines other than GPIO, such as PVD, the RTC alarm and "
        "the USB/ETH/LPTIM/CMP wake-ups, use `CH32RV.attachExtiLine(CH32RV_EXTI_<name>, cb, edge)`, "
        "`triggerExtiLine()` (SWIEVR) and `enableExtiLineWakeup()` (wake from sleep). The RTC alarm line is shared with "
        "setAlarm(), and the AWU line belongs to sleep and is not exposed. Event mode (EVENR) is not supported",
    "PFIC (割込みコントローラ)":
        "Priorities with `ch32rv_irq_set_priority()` in `ch32rv_priority.h` (PFIC's IPRIOR, the same byte as WCH's "
        "`NVIC_SetPriority()`). 4 interrupt levels on V30x and M030, 8 on H41x's V5F, 2 elsewhere. The core writes no "
        "priorities and leaves its own interrupts at 0 (most urgent). The core's interrupts preempt lowered ones (the "
        "contract is in the CH32RV README). VTF (entered without the vector table fetch, faster) is `ch32rv_irq_set_fast()`, a handler attached at run time `ch32rv_irq_attach()` (the vector table is not copied to RAM)",
    "RCC (クロック)":
        "HSI (and PLL from HSI). Chosen at build time with the CPU Clock menu (the entries list what works there; read "
        "with `getCpuFrequencyMhz()`/`getApbFrequency()`; no API changes it while running). Defaults: V103 72 MHz, "
        "V20x/V30x 144 MHz, X033/X035 and V00x/M007 48 MHz, L103/M103 96 MHz, M030 72 MHz, V205 160 MHz (the EVT's "
        "default). X315 is 240 MHz (20 MHz can also be chosen; USBHS PLL from HSI, written in the order of the EVT's "
        "steps). The default is the fastest that works, and on series with USB one where USB works too. At 120/144 MHz "
        "on V20x/V30x, APB2 is halved so the ADC stays under 14 MHz (USART1, SPI1 and ADC clocks halve; APB2 timers stay "
        "at HCLK; internal/ch32rv_bus_clock.h), costing 100-130 B for that calculation only then. Ethernet on "
        "V208/V203RB needs 120 or 60 MHz. X305 has the same entries as X315 (240 MHz default). H415/H416/H417 entries "
        "are pairs of V5F and V3F (HCLK), only the EVT's 400/100 MHz (SetSYSCLK_400M); CPU Core decides which is "
        "`F_CPU`. The EVT's 480 MHz setting (USBHS PLL as SYSCLK; V5F at 480 MHz raises the core voltage), 295 MHz and "
        "600 MHz (HSE only) are not offered. HSE is the Clock Source menu below",
    "PWR (低消費電力)":
        "Sleeps on all 12 families. V003, V00x, M030 and X033/X035 wake with AWU; V103, V20x, V205, V30x, V4x7, "
        "L103/M103, X305/X315 and H41x with the RTC alarm. Deep sleep keeping RAM (standby on V00x, M030 and X035, stop "
        "on the RTC series; H41x and X305/X315 have no standby), waking by timer, pin (EXTI) and RTC alarm "
        "(`enableAlarmWakeup()`), millis() adds the measured time (RTC series can measure pin wake-ups too), IWDG looks "
        "stopped during sleep (stretched and fed in between), deepSleep() uses real standby on RTC series with standby "
        "when only timer or alarm wake it and no WDT, and otherwise restarts after sleeping. M030's AWU works in steps "
        "of about 150 ms, with the remainder waited in a normal WFI. Design in docs/dev/time-sleep-clock.md",
    "FLASH (自己書き換え)":
        "The same on every series. CH32RV_FLASH_STORE(T, name) (reserved by type at the end), CH32RV_FLASH_STORE_DUAL "
        "(alternating between two copies) with CH32RV_FLASH_READ/WRITE, and per-unit functions (erase, read, write). "
        "For advanced users; external SD or EEPROM is recommended. Named values are kept with Preferences (library, "
        "ESP32's API). There is no EEPROM.h. Examples FlashSettings and FlashSettingsTwoBanks. H415/H416/H417 can also rewrite their own image (used by the DFU runtime). "
        "docs/guide/flash-store.md",
    "USART":
        "Every instance (including USART6-10 on V205/V30x/V407/V467, up to Serial9). V205 and X305/X315 write per-pin "
        "AF numbers. RS485 direction control with `setMode(UART_MODE_RS485_HALF_DUPLEX)` (the core drives any pin named "
        "as RTS for DE from the TC interrupt; no USART has DE). Receive errors are reported with `onReceiveError()` "
        "(noise too, as UART_NOISE_ERROR). A GPIO UART is SoftwareSerial (library, every series). IrDA with "
        "`setMode(UART_MODE_IRDA)`. Multiprocessor (mute mode) with `setAddress()`, `writeAddress()`, `mute()`. "
        "Synchronous mode as an SPI controller, `UsartSPI` (SPI library; not on V00x and M007). LIN with "
        "`setMode(UART_MODE_LIN)` and `sendBreak()` (a 13-bit break; a received break is `onReceiveError()`'s "
        "UART_BREAK_ERROR). Smart card is not implemented",
    "USART フロー制御 (RTS/CTS)":
        "The ESP32 shape. Pins come from the variant's `CH32RV_SERIALn_CTS_ROUTES`/`_RTS_ROUTES` (device-data's pinout, "
        "those of the TX/RX route). RTS: when the receive buffer reaches the threshold, the next byte is left in the "
        "data register and RTS rises (the core moves bytes into the buffer from the interrupt, so the USART's RTS alone "
        "would not stop it). CTS pins get a pull-up. false on USARTs without CTS/RTS (V30x's UART4-8 and others)",
    "USART 1線半二重":
        "The ESP32 one-wire shape. HDSEL on the TX pin alone, open drain (needs a pull-up). A transmitting USART does not "
        "receive, so unlike ESP32 its own transmission does not come back into the receive buffer. X033/X035 have no "
        "open drain and stay push-pull",
    "USART 受信イベント (IDLE)":
        "The ESP32 shape. One symbol with the IDLE flag; more are counted in the delivery after loop() "
        "(ch32rv_deliver.h). Instead of a FIFO, a byte count of the receive buffer (half by default). Every USART has "
        "IDLE (even series without an EVT example)",
    "USART DMA":
        "ESP32's names (before begin()). DMA moves a buffer of that size: receiving, a circular DMA keeps filling it "
        "without interrupts (data arrives even with interrupts masked), and the reader sees the position in CNTR. "
        "Overflow overwrites the oldest and reports UART_BUFFER_FULL_ERROR. Sending, what write() filled goes in one "
        "transfer, the next from the TC interrupt. Up to the built-in 64 bytes it uses that area, larger from the heap. "
        "Channels come from device-data's dma.csv (on H41x the generator picks through DMAMUX), contended with "
        "CH32RVAdcStream and CH32RVLogicCapture through ch32rv_dma_claim(); a direction without a channel, and RTS flow "
        "control, use the interrupt path",
    "I2C":
        "The controller polls and the peripheral (slave) is interrupt driven; one Wire does both. Multi-master "
        "arbitration (retry on loss), 10-bit addresses (`WIRE_10BIT`), General Call, SMBus PEC. V205 and X305/X315 "
        "write per-pin AF numbers",
    "SPI":
        "The controller is SPI. The peripheral (slave) is CH32RVSPISlave (transfers framed by CS, CS on any pin, an "
        "interrupt per byte). V205 and X305/X315 write per-pin AF numbers. M103 has SPI1 only",
    "ADC":
        "On X305/X315 ADC1-4 share pads, switched with `CH32RV_PIN_TO_ADC_INSTANCE`. Internal channels are "
        "`analogReadVref()`, `analogReadTemp()` and `CH32RV.getVddMillivolts()` (M030 has none in silicon (not in the "
        "RM); the temperature sensor is only on V103/V20x/V205/V30x/V4x7/L103/M103/H41x, converted from one factory "
        "calibration point). `analogRead()` returns the converter's value as it is (as arduino-esp32). The VDDA/2 offset "
        "correction of L103/M103's EVT is applied by `analogReadCalibrated()` (the same as `analogRead()` on other "
        "series). mV with `analogReadMilliVolts()` (arduino-esp32's name; converted with the supply voltage just "
        "measured with Vrefint, 3300 mV assumed on M030). The reference cannot be chosen (`analogReference()` does "
        "nothing). V003 is 10 bit. M030's software start is EXTSEL[19:16]=0000 (RM 8.3.3)",
    "DAC": "V303/V305/V307/V317/V407/V467 only. Pads come from device-data",
    "TIM (PWM/tone)":
        "`tone()` toggles the pin from a timer interrupt. The variant chooses the timer (`CH32RV_TONE_TIMER`). V00x, "
        "X035 and M030 have none free and **share it with PWM**. PWM comes out on any pin a channel of TIM1-5, TIM8-10 "
        "(V30x, V4x7, H41x) or TIM11-12 (H41x) reaches: the default pin, AFIO remap targets, per-pin AF numbers on V205, "
        "X305/X315 and H41x, and a complementary output CHxN alone (not inverted). The pin table is the variant's "
        "`CH32RV_TIMER_PADS` (device-data, default PWM first). Moving to another route stops that timer's PWM on the old "
        "route and leaves it Low. TIM4/5, used by tone/Servo, are excluded (`CH32RV_PWM_TIMER_MASK`). The user timer "
        "API (`timerBegin()`/`timerAlarm()` and others, the arduino-esp32 3.x shape, `CH32RVHwTimer.h`) and the Ticker "
        "library (arduino-esp32's API) take a whole timer. Timer management covers TIM1-12 (V30x's TIM8-10, V4x7's TIM8, "
        "H41x's TIM8-12). Input capture and encoders are CH32RVTimerInput (library). The ETR as an external clock is "
        "CH32RVTimerInput's `CH32RVPulseCounter`, DMA bursts (DMACFGR) go through `CH32RVDma`'s `beginRequest()`. CH32RVLogicCapture (capturing a port with TIM+DMA) is on every series",
    "LPTIM":
        "L103 and H41x. Counts on LSI/LSE even during lightSleep() and wakes through its wake-up line. Pin edge counting "
        "(asynchronous, without a clock), encoder, PWM",
    "DMA":
        "CH32RVDma: memory-to-memory copy and fill (waiting, or in the background with a callback), and transfers on a "
        "peripheral's requests (`beginRequest()` with the variant's `CH32RV_<PERIPHERAL>_DMA_<REQUEST>`, "
        "`startCircular()`/`startOnce()`, `onHalf()`/`onDone()`/`halvesFilled()` for each half; a timer's DMA burst is "
        "a `startOnce()` into its DMAADR). CH32RVLogicOutput: "
        "patterns to a port's BSHR at a timer's period (once, refilling halves to continue, or the DMA's fastest). "
        "Transfers to peripherals live inside each library: HardwareSerial's `setRxBufferSize()`/`setTxBufferSize()` "
        "(every series; per-USART channels in the variant's `CH32RV_SERIALn_DMA_RX`/`_TX`), CH32RVLogicCapture (every "
        "series), CH32RVHsAdc (H41x) and CH32RVAdcStream (continuous ADC1 capture; every series, channel 12 of DMA1 on "
        "V4x7, channel 1 of DMA1 through DMAMUX on H41x). Channels are contended through `ch32rv_dma_claim()` "
        "(internal/ch32rv_dma.h)",
    "IWDG": "X033/X035 have no LSI and run on HSI/1024. M030 has no IWDG",
    "WWDG":
        "A 7-bit counter counting PCLK1/4096/1-8. Timeout (up to `wwdgMaxTimeoutUs()`, about 43 ms at 48 MHz), window "
        "(feeding too early resets), and the early-warning interrupt (a callback). `getResetReason()` tells it apart "
        "from IWDG with CH32RVResetReason::WindowWatchdog. Cannot be stopped",
    "RTC":
        "V103, V20x, V205, V30x, V4x7, L103/M103, X305/X315 and H41x: time() and settimeofday() read and write the RTC "
        "(LSI measured for 1 Hz, the counter in UNIX seconds), and the time survives reset and standby. The calendar is "
        "POSIX (localtime_r/mktime). Alarms with `CH32RV.setAlarm(time_t or struct tm, callback)` (once, from the "
        "interrupt, 1 s resolution) and `enableAlarmWakeup()` (ends sleep), sharing the register with sleep's alarm. "
        "X305/X315 have no BDCTLR; RTCEN/RTCSEL are in RTC_CTLRL and the alarm is EXTI line 20. LSE with the RTC Clock "
        "menu (falls back to LSI if it does not start; X305/X315 have no LSE). Calibration is `CH32RV.setRtcCalibration(ppm)`, output on the TAMPER pin `setRtcOutput()`",
    "BKP (バックアップレジスタ)":
        "16-bit words read and written by index (from 0). DR1-DR4 belong to the core (the RTC mark, the divider, the "
        "settimeofday() offset), so DR5 onward are exposed: 6 words on V103, V205 and L103/M103; 6 or 38 on V20x, V30x "
        "and V4x7 (the chip is asked whether DR42 holds). They survive power loss with VBAT. H41x and X305/X315 have no "
        "BKP data registers; 16 words of .noinit RAM stand in (with a check word; they survive reset and return to 0 "
        "when power is cut; `backupRegistersKeepPower()` is false)",
    "CRC":
        "`CH32RV.crc32()` and `ch32rv_crc32()` (ch32rv_crc.h). CRC-32/MPEG-2 (polynomial 0x04C11DB7, initial "
        "0xFFFFFFFF, no reflection or final XOR). Whole words in hardware; the remainder, and series without a CRC "
        "unit, use a 16-entry table for the same value. Can continue from a previous result",
    "ECDC (AES/SM4)": "AES-128/192/256 and SM4, ECB and CTR only. TLS (mbedTLS) computes in software",
    "OPA":
        "CH32-specific. The OPA in open loop or PGA (internal gain) with the pins given. Pins and selection values are "
        "generated from the RM. Not on M030 yet (the comparator is the row below)",
    "TouchKey":
        "Raw numbers under arduino-esp32's names. ADC1's TKey (CTLR1 bit24), measured with the shortest sample time and "
        "EXTTRIG off (with the EVT's long setting it reads 4095 or 0). The default charge time puts an unconnected pin "
        "around half the range. V006, V007/M007, X033/X035, V20x, V30x. L103/M103 use the same register, with the "
        "charge time in ADCCLK counts, so it is set to 200 ns for the CPU Clock (at 8 MHz an unconnected pin sticks at "
        "4095). H41x uses the same register, with the charge time in HCLK counts (500 ns). V205 charges with the current "
        "source of a separate TKEY block (35 µA, 500 ns). V103 counts TKEY_V's oscillation over 500 µs (CCSEL matched "
        "to HCLK). V002-V005 without TouchKey (V005 has no TKey) flip the pin's direction with its input pull and sample "
        "the middle of the charge and discharge with the ADC (aligned to the ADCCLK phase with SysTick; the difference "
        "between rising and falling cancels supply ripple). On every series the value rises when touched (TKey returns "
        "the maximum minus the count; a firm touch lowers the count by about 30 %). Thresholds and interrupts "
        "(touchAttachInterrupt) are not yet",
    "PIOC (プログラマブルIO)":
        "X035/V205/H41x. The .S program is assembled by clang with the core's macros, and CH32RVPioc loads it. On "
        "X035/V205 the PIOC SRAM's 4 KiB is freed only in sketches that use it",
    "HSADC (高速ADC)": "H415/H416/H417. Continuous capture with DMA, streamed over USB (HsAdcStream)",
    "DFSDM (ΣΔフィルタ)":
        "PDM microphones, ΣΔ modulator input. sinc filters, two filters, CKOUT/CKIN. Watchdog, extremes and short-circuit detection "
        "(polled). Clock-absence detection, injected conversion, parallel input and DMA are not supported",
    "USB (FS device/host)":
        "Our own stack. Device on X035/X033, H417, V103, V20x (USBFS and USBD), V30x, V205, L103/M103, M030 (controllers "
        "and drivers are listed in docs/guide/usb.md). L103/M103 and V20x/V30x only when CPU Clock is a frequency USB "
        "can be made from (the menu entries say so). Host on X035 (R8T6/C8T6/G8U6/G8R6; F8U6 and others lack it in "
        "silicon) and the USBFS of USBOTG_FS series (V20x, V30x, V205, L103/M103, M030, H41x), and V103's older IP. "
        "Switching to factory ISP on X033/X035 and X305/X315; elsewhere there is no BOOT_MODE, or it does not work, as "
        "on H41x",
    "USB HS":
        "Device drivers for first-generation USBHS (V305/V307/V317, needs HSE) and second-generation USBHS (V205, "
        "V407/V467, X305/X315, H41x). Host on both generations too (second generation reaches FS and LS behind an HS "
        "hub with split). V303 has no USBHS. H41x's USBHS shares pins with SWD",
    "USB SS":
        "USBSS device on H417/H416 and device on X315. Several bursts per isochronous interval (Mult 1-2, "
        "`superSpeedBurst()`). Host is a draft (CH32RVUsbHcdUsbss, no test case yet)",
    "ソフト USB（GPIO、LS device）":
        "V003, V00x and M007 at 48 MHz, D+ / D- on two of bits 0-7 of the same port (setPins). Byte streams both ways "
        "in HID feature report frames",
    "USB PD":
        "Sink and source. X035, L103/M103, V205, X305/X315, H41x, M030 (CC pins and settings in "
        "libraries/CH32RVUsbPd/README.md). X033 has no CC pins. M030 only USBPD0 (PA0/PA1) (its comparator bits differ; "
        "USBPD1 is not supported)",
    "CAN":
        "bxCAN. V20x, V205, V30x, V4x7, L103/M103, H41x. CAN 2.0B, standard and extended IDs, loopback and silent. "
        "Receiving uses no interrupt (hardware FIFO 3 and RAM 8). CAN FD, time-triggered mode and CAN wake-up are not "
        "supported",
    "Ethernet":
        "H417's internal MAC + 10/100 PHY (`NetworkEthernet.h`). DHCP to HTTPS (docs/dev/network-stack.md). H415/H416 "
        "have no ETH. V307, V407, V208, V467, V317 and V203RB work too (V208/V203RB need HCLK at 60/120 MHz: choose "
        "CPU Clock `120MHz` or `60MHz (Ethernet, no USB)`; calling `ETH.begin()` at other clocks is a build error)",
    "I2S":
        "I2S2 and I2S3. Master output or input (SPI's I2S is half duplex), 16/24/32 bit, Philips/left/right "
        "justified/PCM, MCK. DMA in two halves. H41x, V30x, V4x7. Slave is not supported",
    "SDIO":
        "SD_MMC library. SD (SDSC/SDHC/SDXC) at 1/4 bit with high speed (CMD6, 50 MHz); MMC/eMMC at 1/4/8 bit "
        "(EXT_CSD's BUS_WIDTH, HS_TIMING). Blocks by DMA (CPU when no channel is free). Pins from the variant's table "
        "(V4x7's remap, H41x's AF). H416 cannot use it: device-data has no pin for D0",
    "FSMC/FMC": "H417's FMC also handles SDRAM",
    "SDMMC": "H417. Host (HS200/HS400) and SDIO slave",
    "SAI (音声)":
        "The I2S library uses it when the pins are SAI's. Standard and TDM, transmit and receive, SPDIF output, block "
        "synchronisation (beginSlaveOf). AC'97 is not supported",
    "SWPMI": "SWP master for NFC/UICC",
    "UHSIF (高速パラレル)":
        "8/16/32-bit input with the internal clock only (slave mode, output and external clock are not supported). The "
        "registers are not public and were worked out from measurements (docs/dev/h417-uhsif.md). Used by "
        "CH32RVLogicCapture's begin(CH32RVLogicUhsif::Data)",
    "SerDes": "A 1.5 Gbps differential link",
    "QSPI": "1, 2 or 4 lines per phase, a second flash, mode 0/3. Memory mapping only on H41x's QSPI1",
    "DVP (カメラ)": "Camera frames in (8/10/12 data lines, PCLK, HSYNC, VSYNC, their polarity). One frame at a time, row "
        "by row into RAM by DMA. JPEG mode, cropping and continuous capture are not supported. The sensor's own set-up "
        "(SCCB) is the sketch's",
    "LTDC (LCD)": "Two layers, background colour, 8 formats. V4x7 has one layer and uses the Ethernet PLL",
    "GPHA (2D DMA)": "fill, copy (format conversion), blend, CLUT; waiting, or not (`fillAsync()` and the like, "
                     "`onDone()`, `pause()`/`resume()`)",
    "ARGB (LEDドライバ)":
        "On ARGB pins (PA15 on V4x7; PA15, PD3 and PD4 on X3x5) the same functions send with the block and DMA, without "
        "masking interrupts. Other pins and series use software (arduino-esp32's names, any pin, every series)",
    "RNG":
        "`ch32rv_random()` and `ch32rv_fill_random()` (arduino-esp32's `esp_random()` and `esp_fill_random()`). Also "
        "used for TLS (mbedTLS) and TCP randomness (`ch32rv_rng_read`). Series without the circuit get a software value "
        "mixing the UID and time (not for cryptography). `random()` stays Arduino's reproducible pseudo-random "
        "generator (`randomSeed(ch32rv_random())`)",
    "BLE": "V208 only. Not built, by the user's decision",
    "SDI print (debug出力)": "Transmit only",
    "DMDATA mailbox (debug出力)": "Both ways. Cannot be used together with SerialSDI",
    "DMSEQ console (debug出力)": "Both ways. Uses sequence numbers and CRC-8",
    "V5F (2つ目のコア)/HSEM/IPC":
        "H417. The sketch runs on the V5F and can use the V3F as a second core (examples DualCoreV3F and "
        "DualCoreMessages). The V3F can use interrupts and peripherals the V5F does not use (Serial1 and so on). Public "
        "HSEM and IPC APIs. A heap for the V3F, and stopping the V3F from outside, are not yet",
    "FreeRTOS": "The core is bare metal (ADR-0006). RTOS ports are not added for now (reviewed individually when a request or need appears)",
    "RT-Thread": "The core is bare metal (ADR-0006). RTOS ports are not added for now (reviewed individually when a request or need appears)",
    "HarmonyOS": "The core is bare metal (ADR-0006). RTOS ports are not added for now (reviewed individually when a request or need appears)",
    "TencentOS": "The core is bare metal (ADR-0006). RTOS ports are not added for now (reviewed individually when a request or need appears)",
    "TIM 入力捕捉":
        "`CH32RVPulseCapture`: period and high time in PWM input mode (no interrupts; `read()` gives the latest period). "
        "Pins on a timer's CH1/CH2 (any route). `CH32RVInputCapture`: per-edge times (64-bit) into a queue (8) or a "
        "callback, on any channel and route (CHANGE uses the paired channel too, capturing rising and falling "
        "separately). `timerPulseIn()`: `pulseIn()` with timer capture (1 µs steps, opt-in; `pulseIn()` stays software)",
    "TIM エンコーダ":
        "`CH32RVEncoder`: x4/x2/x1 in encoder mode, a 64-bit count (overflows counted by the update interrupt). Names "
        "follow ESP32Encoder. Pins on a timer's CH1/CH2 (any route, A and B on the same timer and route)",
    "TIM 相補PWM・デッドタイム・ワンパルス":
        "`CH32RVComplementaryPwm`: CHx and CHxN (high and low side of a half bridge; dead time rounded to DTG steps; "
        "break input BKIN drives both Low; `resume()`). `CH32RVOnePulse`: one pulse (`fire()`, or started by hardware "
        "on an edge of CH1/CH2 of the same timer). `CH32RVOutputCompare`: output compare (ACTIVE/INACTIVE/TOGGLE/FORCE, "
        "a match callback). Pins on any route. Asymmetric dead time (M030, H417), 6-step and phase shift are not "
        "implemented",
    "ADC 連続・DMA・トリガ":
        "Free-running continuous conversion received in a two-sided DMA buffer (1-6 channels, every series). Timer "
        "trigger (`beginTimer()`: a free timer among the series' trigger sources, TRGO or compare; the period is exact "
        "and can be slower than free running allows) and pin edge trigger (`beginExternal()`: bit 11's pin on most "
        "series, bit 12 on X305/X315, PD3/PC2 on V00x, PA14/PB6 on M030), `conversions()`, discontinuous mode "
        "(`setDiscontinuous()`), M030's moving average (`setMovingAverage()`). arduino-esp32's `analogContinuous()` "
        "(timer driven, averaged per frame) is in the core too. Injected conversion is `CH32RVAdcInjected` (up to 4 "
        "pins, started by a timer or software, auto-injection). On X305/X315 both work on any of the four ADCs, at once "
        "too: `follow()` (started with another ADC, at the same instant or a set delay later), `setScanOutput()` (the "
        "count of rounds on PA10-PA12, for an external analog switch), and the injected `alternate(front)` (two to four "
        "take turns)",
    "ADC アナログウォッチドッグ":
        "`setWatchdog(low, high, pinIndex)`: a flag (`watchdogTripped()`) when a converted value leaves the range. "
        "Compared in hardware, nothing to do per sample",
    "ADC デュアル":
        "The series with an ADC2 (V203 parts with a second ADC, V30x, V4x7, X305/X315, H41x). `CH32RVAdcStream`: "
        "`simultaneous()`, `beginInterleaved(pin, Fast/Slow)` (taking turns, twice the free-running rate). "
        "`CH32RVAdcInjected`: `simultaneous()` (injected simultaneous), `alternate()` (alternate trigger)",
    "コンパレータ":
        "The comparator (CMP) inside the OPA. Pins given, read(), attachInterrupt on the output pin, hysteresis, H41x's "
        "internal reference, `setOutputTarget()` (to a timer's capture, a break input, the LPTIM), `setWakeupEdge()` (wake "
        "from sleep; V205, L103, M103). Among V00x only V007/M007. V205's DAC as the - input and M030 are not yet",
    "PVD (電圧検出)":
        "A callback when VDD drops below the threshold (the datasheet's typical falling value, 4-8 steps per series). "
        "Wake from sleep with `enableExtiLineWakeup(CH32RV_EXTI_PVD)`. Not supported on H41x (no PVD interrupt) or on "
        "V004/V007/M007 (device-data has no steps)",
    "MCO (クロック出力)":
        "Outputs a clock (SYSCLK, HSI, HSE, PLL and the others the series offers) on the pin `CH32RV_MCO_PIN`. Also "
        "useful for measuring the clock on the bench. False on parts with no MCO pin (X033, M103 and others)",
    "PMP (メモリ保護)":
        "Ranges the sketch's code (user mode) may only read or not touch (the NAPOT form, up to 3, 1 with the Stack "
        "Check guard). False on V203, whose V4B has none",
    "HSE (外部水晶)":
        "`clocksrc=crystal` makes the same CPU Clock frequency from the crystal the EVT assumes (V00x 24 MHz; "
        "V103/V20x/V205/V30x/L103/M030 8 MHz; X305/X315 20 MHz; V407/V467 25 MHz; V208 32 MHz; Y1 in the EVT schematics "
        "agrees). `crystal` is the default on V208. If the crystal does not start, HSI gives the same frequency. "
        "`CH32RV.getClockSource()`. On H41x `crystal` at 25 MHz is the default (UHSIF and HSADC rates become exact "
        "instead of HSI's error of about 1 %). X3x5 and V4x7 follow the EVT's HSE steps as written (X3x5's PLL is the "
        "USBHS PLL; V4x7's 60/120 MHz use the USBHS PLL from the crystal; with HSI the main PLL). V4x7's 20 MHz differs "
        "from the crystal (25 MHz) and stays on HSI. H41x's 25 MHz entry uses HSE directly as SYSCLK. On M030 the USB "
        "PLL (×18) also comes from the crystal when it starts. X035 has no HSE",
    "FPU": "Single-precision FPU. The compiler uses it through the f in `-march`",
    "ICache": "Writes the same CORECFGR as the EVT at start-up",
    "RAM実行":
        "Marking a function places it in RAM (.highcode, copied with .data at start-up), using that much RAM. H41x runs "
        "entirely from RAM; on the V5F marked functions go at the start of ITCM, and a link error results if they do "
        "not fit (unmarked code is not guaranteed ITCM)",
    "AWU (自動起床)":
        "Used for timer wake-up from sleep (inside PWR on V003, V00x and M030; a separate block on X035). Those running "
        "on LSI (V00x, M030) measure its rate at the first sleep after start. M030's divider is fixed at 51000, steps of "
        "about 150 ms",
    "LVDS": "V205. Its use is unconfirmed (asked of ch32-device-data)",
    "オプションバイト":
        "USER's bits (the reset pin, the watchdog, where it starts and so on; written, then a reset) and DATA0/DATA1. "
        "Read and write protection are not yet",
}

INTRO = [
    "# Peripheral support table (by family)",
    "",
    "[日本語](peripheral-support.ja.md)",
    "",
    "**Generated**: `tools/generate/peripheral_matrix.py` builds it from the listing of the EVT's `EXAM/` directories. "
    "Do not edit it by hand.",
    "",
    "```",
    "uv run --no-project python tools/generate/peripheral_matrix.py \\",
    "    --evt-root ~/dev_wch --tables ~/dev_wch/ch32-device-data --out docs/reference/peripheral-support.ja.md",
    "```",
    "",
    "Columns are per family (the EVT's unit), and a cell says **whether this core can be used on that family**. Whether "
    "the silicon has it is judged from either **an EVT example for that peripheral** (including subfolders of examples, "
    "such as `RCC/MCO` and `TIM/Encoder`) or **a register block** in `ch32-device-data`'s `index/register_blocks.csv` "
    "(the EVT is **reference only** and is not taken into this repository). Differences between series within a family "
    "(V303 has no USBHS, X305 has no SPI1 and so on) are in the notes.",
    "",
    "The status and each cell are this core's implementation state, maintained not by generation but in "
    "`peripheral_matrix.py`'s `STATUS` and `CELLS` (English in `peripheral_matrix_en.py`). For what was checked on "
    "hardware, see [Implementation and test coverage](../dev/test-coverage.md).",
    "",
    "| Mark | Meaning |", "|---|---|",
    "| ● | Usable |",
    "| ◐ | Partly usable (see the notes) |",
    "| ○ | In the silicon but not implemented |",
    "| − | Decided not to build (the user's decision; only BLE today) |",
    "| blank | No EVT example and no register block |",
    "",
    "**A blank does not necessarily mean \"not in the silicon\".** The EVT may simply have no example. Before "
    "implementing, confirm with the reference manual or `ch32-device-data`.",
    "",
    "| Status | Meaning |", "|---|---|",
    "| Implemented | A public API and implementation exist |",
    "| Partial | Implemented only as far as the notes say |",
    "| Not implemented | The silicon has the feature but the core has no public API/implementation |",
    "| Excluded | Decided not to build (the user's decision; only BLE today). Everything else is to be built. The list "
    "and order of unimplemented features is [Unimplemented features](unimplemented.md) |",
    "",
]

OUTRO = [
    "## Using this table",
    "",
    "- The status describes the implementation in this repository.",
    "- A peripheral with a blank series column is either not in that family's silicon or has no EVT example. When "
    "implementing, confirm on the `ch32-device-data` side too.",
    "",
]

HEADER = ("Peripheral", "Status", "Arduino API", "Notes")
