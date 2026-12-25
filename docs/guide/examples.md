# Example sketch guide

[日本語](examples.ja.md)

Start with a small example, confirm wiring and I/O, then combine functions. Every sketch has a neighboring `../README.ja.md` (Japanese) and README describing hardware, operation, expected results, API use and adaptation notes.

## Choose by purpose

| Purpose | Library and guide | Start here |
|---|---|---|
| Basic I/O | [CH32RV](../../libraries/CH32RV/examples/README.md) | PinCapabilities → Blink / SerialEcho → Timing |
| Hardware I2C | [Wire](../../libraries/Wire/examples/I2CScanner/README.md) | I2CScanner → I2CRegisterRead / I2CSlaveRegister → I2CTimeoutRecovery, I2COledSH1106 / I2COledSH1106U8g2 / I2COledSH1106TinyGFX (an OLED) |
| Software I2C | [SoftWire](../../libraries/Wire/examples/SoftI2CScanner/README.md) | SoftI2CScanner |
| Hardware SPI | [SPI](../../libraries/SPI/examples/SPILoopback/README.md) | SPILoopback → SpiFlashId, SpiAsyncDisplay / SpiDisplayTinyGFX (an ST7789 display) |
| Ethernet, TCP / UDP, HTTP, mDNS, NTP | [Network](../../libraries/Network/README.md) | EthernetStatus → EthernetDhcp → TcpEchoServer / UdpEcho → HttpGet → MdnsWebServer / NetworkTime |
| HTTPS (TLS, certificate checked) | [NetworkClientSecure](../../libraries/NetworkClientSecure/examples/HttpsGet/README.md) | HttpGet → HttpsGet |
| HTTP client and web server (ESP32's API) | [HTTPClient](../../libraries/HTTPClient/README.md), [WebServer](../../libraries/WebServer/README.md) | BasicHttpClient, HelloServer |
| Updating the sketch over HTTP, a DNS server (ESP32's API) | [HTTPUpdate](../../libraries/HTTPUpdate/README.md), [DNSServer](../../libraries/DNSServer/README.md) | BasicHttpUpdate, CaptivePortal |
| Uploading from the IDE over the network (ESP32's API) | [ArduinoOTA](../../libraries/ArduinoOTA/README.md) | BasicOTA |
| Files on FAT (RAM disk, shared with a PC over USB) | [FS](../../libraries/FS/README.md) | RamDisk → MSCFileSystem (CH32RVUsbDevice) |
| SD cards (SPI, SDIO) | [SD](../../libraries/SD/README.md), [SD_MMC](../../libraries/SD_MMC/README.md) | CardInfo |
| SPI slave | [CH32RVSPISlave](../../libraries/CH32RVSPISlave/README.md) | SPISlaveSelfTest |
| Software SPI | [SoftSPI](../../libraries/SPI/examples/SoftSPILoopback/README.md) | SoftSPILoopback |
| Software UART | [SoftwareSerial](../../libraries/SoftwareSerial/README.md) | SoftwareSerialExample |
| Servo control | [Servo](../../libraries/Servo/examples/Sweep/README.md) | Sweep |
| ISR data transfer | [CH32RVSyncKit](../../libraries/CH32RVSyncKit/examples/README.md) | QueueFromInterrupt / DeadlinePeriod |
| Combining work | [CH32RVTaskKit](../../libraries/CH32RVTaskKit/examples/README.md) | BasicWork → ButtonBlinkConsole |
| A USB device connected to a PC | [CH32RVUsbDevice](../../libraries/CH32RVUsbDevice/examples/README.md) | SerialUSBEcho → class examples |
| USB peripherals connected to the board | [CH32RVUsbHost](../../libraries/CH32RVUsbHost/examples/README.md) | DeviceInfo → class examples |
| Type-C power negotiation | [CH32RVUsbPd](../../libraries/CH32RVUsbPd/examples/README.md) | ListProfiles / CycleVoltages / WeActCH32X035OledTouch (OLED and touch) |
| Continuous ADC capture, on a timer or a pin's edge | [CH32RVAdcStream](../../libraries/CH32RVAdcStream/README.md) | AdcStreamStats → AdcTriggered → AdcFourTogether (X305 / X315) |
| High-speed ADC | [CH32RVHsAdc](../../libraries/CH32RVHsAdc/README.md) | HsAdcRead → HsAdcStream |
| Timer inputs (period, pulse width, encoders, edge times) | [CH32RVTimerInput](../../libraries/CH32RVTimerInput/README.md) | PulseMeasure / RotaryEncoder / EdgeTimes |
| Timer outputs (complementary PWM, dead time, break, one pulse, output compare) | [CH32RVTimerOutput](../../libraries/CH32RVTimerOutput/README.md) | HalfBridge / OnePulse |
| I2S audio in / out | [I2S](../../libraries/I2S/README.md) | SineWave |
| Low-power timer (timing and waking in a sleep, counting pulses) | [CH32RVLowPowerTimer](../../libraries/CH32RVLowPowerTimer/README.md) | LowPowerTick |
| QSPI flash | [CH32RVQspi](../../libraries/CH32RVQspi/README.md) | QspiFlashInfo |
| RGB LCD panel | [CH32RVLtdc](../../libraries/CH32RVLtdc/README.md) | LtdcColorBars (H417) |
| PDM microphone, sigma-delta modulator | [CH32RVDfsdm](../../libraries/CH32RVDfsdm/README.md) | PdmLevel (H41x) |
| Camera sensor (DVP) | [CH32RVDvp](../../libraries/CH32RVDvp/README.md) | DvpFrameInfo (V307 / V317, V4x7, H41x) |
| Periodic and one-shot calls | [Ticker](../../libraries/Ticker/README.md) | Blinker |
| Named values kept in the internal flash | [Preferences](../../libraries/Preferences/README.md) | BootCounter → SavedSettings |
| GPIO capture | [CH32RVLogicCapture](../../libraries/CH32RVLogicCapture/README.md) | LogicPulseDecode (every family) / LogicBurst → LogicStream (H41x) / LogicUhsif (H41x, the UHSIF at 200 MS/s) |
| GPIO pattern output | [CH32RVLogicOutput](../../libraries/CH32RVLogicOutput/README.md) | LogicOutputCounter (every family: a counter by DMA, each half refilled) |
| UHSIF state machine | [CH32RVUhsif](../../libraries/CH32RVUhsif/README.md) | UhsifStates, UhsifTrigger (H41x) |
| Debug text output | [SerialSDI](../../libraries/SerialSDI/README.md) | HelloSDI / PrintfToSDI |
| Bidirectional debug terminal | [SerialDMDATA](../../libraries/SerialDMDATA/README.md) | HelloDMDATA |
| Bidirectional debug terminal | [SerialDMSeq](../../libraries/SerialDMSeq/README.md) | HelloDMSeq |
| USB done in software (serial, keyboard, mouse, gamepad; experimental) | [CH32RVSoftUsbDevice](../../libraries/CH32RVSoftUsbDevice/README.md) | SoftUsbEcho (V003, V00x, M007; as it is on the UIAPduino, setPins for D+ / D- elsewhere), SoftUsbOledMonitor (lines and a bar graph on an SH1106 OLED; TinyGFX), SoftUsbKeyboard (a pin to GND types a line; Caps Lock on the LED) |

Distinguish USB roles first: Device connects as a peripheral to a PC or another host; Host controls connected peripherals; PD negotiates power. A USB-UART adapter for diagnostics is separate from the MCU's own USB data connection.

## Further UART and system examples

After `SerialEcho`, try the fixed-buffer [line receiver](../../libraries/CH32RV/examples/04.Serial/SerialLineReceiver/README.md) and [binary packet receiver](../../libraries/CH32RV/examples/04.Serial/SerialPacketReceiver/README.md) to process input incrementally.
[SerialReceiveEvent](../../libraries/CH32RV/examples/04.Serial/SerialReceiveEvent/README.md) takes a message at once when the line goes quiet; [SerialFlowControl](../../libraries/CH32RV/examples/04.Serial/SerialFlowControl/README.md) (RTS / CTS), [SerialRS485](../../libraries/CH32RV/examples/04.Serial/SerialRS485/README.md) (a transceiver's driver enable) and [SerialHalfDuplex](../../libraries/CH32RV/examples/04.Serial/SerialHalfDuplex/README.md) (one wire) show the UART's other modes; [SerialDmaBuffers](../../libraries/CH32RV/examples/04.Serial/SerialDmaBuffers/README.md) takes a 1 Mbaud stream into larger buffers moved by DMA.
[SystemInfo](../../libraries/CH32RV/examples/06.System/SystemInfo/README.md), [ResetReason](../../libraries/CH32RV/examples/06.System/ResetReason/README.md) and [WatchdogRecovery](../../libraries/CH32RV/examples/06.System/WatchdogRecovery/README.md) introduce system APIs using only UART; [WindowWatchdog](../../libraries/CH32RV/examples/06.System/WindowWatchdog/README.md) (the window watchdog) and [RtcAlarm](../../libraries/CH32RV/examples/06.System/RtcAlarm/README.md) (the RTC's calendar and alarm, sleeping until it, backup registers) go further.
To keep named values in the internal flash, see [BootCounter](../../libraries/Preferences/examples/BootCounter/README.md) and [SavedSettings](../../libraries/Preferences/examples/SavedSettings/README.md) of [Preferences](../../libraries/Preferences/README.md) (ESP32's API).
[FlashSettings](../../libraries/CH32RV/examples/06.System/FlashSettings/README.md) and [FlashSettingsTwoBanks](../../libraries/CH32RV/examples/06.System/FlashSettingsTwoBanks/README.md) keep a struct as it is; they are for advanced use - read [storing in flash](flash-store.md) for the limits and costs first.
After `Fade`, use [PwmFrequency](../../libraries/CH32RV/examples/03.Analog/PwmFrequency/README.md) to distinguish frequency from duty.

## From physical input to USB HID

Start with [ButtonDebounce](../../libraries/CH32RV/examples/01.Basics/ButtonDebounce/README.md), then use
[ButtonKeyboard](../../libraries/CH32RVUsbDevice/examples/ButtonKeyboard/README.md) or [ButtonMouse](../../libraries/CH32RVUsbDevice/examples/ButtonMouse/README.md) to turn stable switch state into host input.
After [AnalogInputToPwm](../../libraries/CH32RV/examples/01.Basics/AnalogInputToPwm/README.md) introduces numeric scaling,
[AnalogGamepad](../../libraries/CH32RVUsbDevice/examples/AnalogGamepad/README.md) adds two-axis center calibration and a dead zone.

## Run an example

1. Read the `.ino` and its README. Check the exact part, power, input voltage and pins.
2. Choose the board and Part Number, then adapt pin constants to the PCB.
3. Upload using an appropriate [upload route](upload-routes.md).
4. Open the monitor or class application and compare the steps with the expected results.
5. Change one thing at a time. Check failure returns, disconnects and absent-input behavior too.

In Arduino IDE, open File → Examples → library name. For CLI builds, replace the board selection and sketch path in the common guide's command. Profiles describe build conditions, not verified hardware operation; see [example build rules](../dev/examples-build-rules.md).

## Before combining examples

| Check | Why |
|---|---|
| Pins, power and external circuits | Shared pads, voltage domains and motor supply conditions cannot be solved in software alone |
| Units | Distinguish ms/µs, Hz, mV/mA, samples and bytes |
| Return values | Distinguish `bool` success, actual processed length and `-1` for no received byte |
| Object and buffer lifetime | Keep functions, callback targets, DMA and direct-transfer buffers alive and unchanged while used |
| Execution context | Distinguish ISR, `loop()`, notification callbacks and response providers |
| Waiting and retries | Demonstration `delay()` calls and verbose output can hold up other input or transfer work |

The [sketch composition guide](sketch-guide.md) explains elapsed-time checks, ISR handoff, `deliverEvents()` and short work functions. For supported series and implementation limits, use the library README, [USB support table](usb.md#support) and [peripheral guide](../reference/peripheral-support.md), rather than duplicating them in every example.
