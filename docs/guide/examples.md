# Guide to the examples

[日本語](examples.ja.md)

Open the examples from File → Examples in the IDE. This page lists which one to start with for each purpose.
Every example's folder has a README with what you need, the wiring, what to do, what you should see, and what to mind when changing it.

## Running one

1. Read its README, and check the parts it works on, the supply and the pins.
2. Choose the board and Part Number, and set the pin constants at the top of the sketch to your board.
3. Upload it and look at the [Serial Monitor](debug-output.md).
4. Compare with the result the README describes, then change one thing at a time.

On a board that is new to you, this order works well.

1. [PinCapabilities](../../libraries/CH32RV/examples/02.GPIO/PinCapabilities/README.md): prints which pins the chip has and what each can do
2. [Blink](../../libraries/CH32RV/examples/01.Basics/Blink/README.md) and [SerialEcho](../../libraries/CH32RV/examples/04.Serial/SerialEcho/README.md): an LED and the serial port
3. [Timing](../../libraries/CH32RV/examples/01.Basics/Timing/README.md): doing several things at once without stopping in `delay()`
4. The example you came for

## Basic input and output

| What you want | Example |
|---|---|
| Read a button reliably | [ButtonDebounce](../../libraries/CH32RV/examples/01.Basics/ButtonDebounce/README.md) |
| Take a pin's change in an interrupt, measure a pulse | [PinInterrupt](../../libraries/CH32RV/examples/02.GPIO/PinInterrupt/README.md), [PulseIn](../../libraries/CH32RV/examples/02.GPIO/PulseIn/README.md) |
| Read a voltage, change the resolution | [AnalogRead](../../libraries/CH32RV/examples/03.Analog/AnalogRead/README.md), [AnalogResolution](../../libraries/CH32RV/examples/03.Analog/AnalogResolution/README.md) |
| Read the supply voltage or the chip's temperature | [InternalAnalogRead](../../libraries/CH32RV/examples/03.Analog/InternalAnalogRead/README.md) |
| Amplify a small voltage with the built-in op-amp, then read it | [OpampGain](../../libraries/CH32RVOpamp/examples/OpampGain/README.md) |
| Know by interrupt which of two voltages is higher | [ComparatorEdges](../../libraries/CH32RVComparator/examples/ComparatorEdges/README.md) |
| Change brightness or speed (PWM), change its frequency | [Fade](../../libraries/CH32RV/examples/01.Basics/Fade/README.md), [PwmFrequency](../../libraries/CH32RV/examples/03.Analog/PwmFrequency/README.md) |
| Play a sound | [ToneMelody](../../libraries/CH32RV/examples/01.Basics/ToneMelody/README.md) |
| Colour LEDs such as the WS2812 | [RgbLed](../../libraries/CH32RV/examples/02.GPIO/RgbLed/README.md) |
| Read a touch | [TouchRead](../../libraries/CH32RV/examples/02.GPIO/TouchRead/README.md) |
| Move a servo | [Sweep](../../libraries/Servo/examples/Sweep/README.md) |

## Serial, I2C, SPI, CAN

| What you want | Example |
|---|---|
| Receive a line at a time, or data of a fixed form | [SerialLineReceiver](../../libraries/CH32RV/examples/04.Serial/SerialLineReceiver/README.md), [SerialPacketReceiver](../../libraries/CH32RV/examples/04.Serial/SerialPacketReceiver/README.md) |
| Receive when the line goes quiet | [SerialReceiveEvent](../../libraries/CH32RV/examples/04.Serial/SerialReceiveEvent/README.md) |
| RS-485, one wire, RTS / CTS | [SerialRS485](../../libraries/CH32RV/examples/04.Serial/SerialRS485/README.md), [SerialHalfDuplex](../../libraries/CH32RV/examples/04.Serial/SerialHalfDuplex/README.md), [SerialFlowControl](../../libraries/CH32RV/examples/04.Serial/SerialFlowControl/README.md) |
| Receive fast data without losing any (DMA) | [SerialDmaBuffers](../../libraries/CH32RV/examples/04.Serial/SerialDmaBuffers/README.md) |
| More UARTs | [SoftwareSerialExample](../../libraries/SoftwareSerial/examples/SoftwareSerialExample/README.md) |
| Find and read I2C devices | [I2CScanner](../../libraries/Wire/examples/I2CScanner/README.md), [I2CRegisterRead](../../libraries/Wire/examples/I2CRegisterRead/README.md). On any pins: [SoftI2CScanner](../../libraries/Wire/examples/SoftI2CScanner/README.md) |
| Recover a stuck I2C bus | [I2CTimeoutRecovery](../../libraries/Wire/examples/I2CTimeoutRecovery/README.md) |
| Be an I2C target | [I2CSlaveRegister](../../libraries/Wire/examples/I2CSlaveRegister/README.md) |
| Try SPI, read a flash's ID | [SPILoopback](../../libraries/SPI/examples/SPILoopback/README.md), [SpiFlashId](../../libraries/SPI/examples/SpiFlashId/README.md) |
| Two SPI devices on one set of wires | [SpiSharedBus](../../libraries/SPI/examples/SpiSharedBus/README.md) |
| Be an SPI peripheral | [SPISlaveSelfTest](../../libraries/CH32RVSPISlave/examples/SPISlaveSelfTest/README.md) |
| CAN | [CANLoopback](../../libraries/Arduino_CAN/examples/CANLoopback/README.md) |

## Displays

| Display | Example |
|---|---|
| An SH1106 OLED (I2C) | [I2COledSH1106](../../libraries/Wire/examples/I2COledSH1106/README.md) (no library), [I2COledSH1106TinyGFX](../../libraries/Wire/examples/I2COledSH1106TinyGFX/README.md), [I2COledSH1106U8g2](../../libraries/Wire/examples/I2COledSH1106U8g2/README.md) |
| An ST7789 LCD (SPI) | [SpiDisplayTinyGFX](../../libraries/SPI/examples/SpiDisplayTinyGFX/README.md); [SpiAsyncDisplay](../../libraries/SPI/examples/SpiAsyncDisplay/README.md) calculates while DMA sends |
| An RGB LCD panel | [LtdcColorBars](../../libraries/CH32RVLtdc/examples/LtdcColorBars/README.md) |

## Keeping values and files

| What you want | Example |
|---|---|
| Keep settings in the chip | [BootCounter](../../libraries/Preferences/examples/BootCounter/README.md) → [SavedSettings](../../libraries/Preferences/examples/SavedSettings/README.md) |
| Keep a struct as it is (advanced) | [FlashSettings](../../libraries/CH32RV/examples/06.System/FlashSettings/README.md). Read [Saving to flash](flash-store.md) first |
| An I2C EEPROM | [I2CEeprom](../../libraries/Wire/examples/I2CEeprom/README.md) |
| An SD card | [SdLogger](../../libraries/SD/examples/SdLogger/README.md) → [CardInfo](../../libraries/SD/examples/CardInfo/README.md) (SPI), [CardInfo](../../libraries/SD_MMC/examples/CardInfo/README.md) (SDIO) |
| Exchange files with a PC | [MSCFileSystem](../../libraries/CH32RVUsbDevice/examples/MSCFileSystem/README.md) |

The [storage guide](storage.md) explains which one to choose.

## Time, low power, watching for faults

| What you want | Example |
|---|---|
| Keep values in RAM through `deepSleep()` | [DeepSleepRecord](../../libraries/CH32RV/examples/06.System/DeepSleepRecord/README.md) |
| Measure and keep at intervals while asleep in between | [SleepLogger](../../libraries/CH32RV/examples/06.System/SleepLogger/README.md) |
| A clock and an alarm | [RtcAlarm](../../libraries/CH32RV/examples/06.System/RtcAlarm/README.md) |
| Call a function at intervals | [Blinker](../../libraries/Ticker/examples/Blinker/README.md), [TimerAlarm](../../libraries/CH32RV/examples/05.Timer/TimerAlarm/README.md) |
| Restart after a hang | [WatchdogRecovery](../../libraries/CH32RV/examples/06.System/WatchdogRecovery/README.md) |
| Find out why the chip restarted | [ResetReason](../../libraries/CH32RV/examples/06.System/ResetReason/README.md) |
| Notice the supply dropping | [LowVoltageDetect](../../libraries/CH32RV/examples/06.System/LowVoltageDetect/README.md) |

## USB

| What you want | Example |
|---|---|
| Be a USB serial port | [SerialUSBEcho](../../libraries/CH32RVUsbDevice/examples/SerialUSBEcho/README.md) |
| Type or move the mouse with buttons | [ButtonKeyboard](../../libraries/CH32RVUsbDevice/examples/ButtonKeyboard/README.md), [ButtonMouse](../../libraries/CH32RVUsbDevice/examples/ButtonMouse/README.md), [AnalogGamepad](../../libraries/CH32RVUsbDevice/examples/AnalogGamepad/README.md) |
| Other USB devices (MIDI, drive, audio, camera) | [All USB device examples](../../libraries/CH32RVUsbDevice/examples/README.md) |
| Connect USB devices to the board | [DeviceInfo](../../libraries/CH32RVUsbHost/examples/DeviceInfo/README.md) → [all USB host examples](../../libraries/CH32RVUsbHost/examples/README.md) |
| Take a voltage from a USB-C charger | [ListProfiles](../../libraries/CH32RVUsbPd/examples/ListProfiles/README.md) → [CycleVoltages](../../libraries/CH32RVUsbPd/examples/CycleVoltages/README.md) |
| Be a USB device on a chip without USB (experimental) | [SoftUsbEcho](../../libraries/CH32RVSoftUsbDevice/examples/SoftUsbEcho/README.md), [SoftUsbKeyboard](../../libraries/CH32RVSoftUsbDevice/examples/SoftUsbKeyboard/README.md) |

The keyboard and mouse examples really type and click on the PC they are connected to. Read their READMEs first.
Which pins of which chip carry USB is in [Using USB](usb.md#ports-by-series).

## Network

| What you want | Example |
|---|---|
| See whether Ethernet comes up | [EthernetStatus](../../libraries/Network/examples/EthernetStatus/README.md) → [EthernetDhcp](../../libraries/Network/examples/EthernetDhcp/README.md) |
| Talk to a PC over one USB cable | [UsbNcmNetwork](../../libraries/Network/examples/UsbNcmNetwork/README.md) |
| TCP and UDP | [TcpEchoServer](../../libraries/Network/examples/TcpEchoServer/README.md), [UdpEcho](../../libraries/Network/examples/UdpEcho/README.md) |
| Serve web pages | [HelloServer](../../libraries/WebServer/examples/HelloServer/README.md); [MdnsWebServer](../../libraries/Network/examples/MdnsWebServer/README.md) opens by name |
| Fetch from the web | [BasicHttpClient](../../libraries/HTTPClient/examples/BasicHttpClient/README.md), [HttpsGet](../../libraries/NetworkClientSecure/examples/HttpsGet/README.md) (HTTPS) |
| Set the clock | [NetworkTime](../../libraries/Network/examples/NetworkTime/README.md) |
| Update from an SD card or over Serial | [SdUpdate](../../libraries/Update/examples/SdUpdate/README.md), [SerialUpdate](../../libraries/Update/examples/SerialUpdate/README.md) |
| Upload from a distance | [BasicOTA](../../libraries/ArduinoOTA/examples/BasicOTA/README.md), [BasicHttpUpdate](../../libraries/HTTPUpdate/examples/BasicHttpUpdate/README.md) |

[Using the network](networking.md) explains how to start.

## Timers, motors, measuring signals

| What you want | Example |
|---|---|
| Read a period, a pulse width, an encoder | [PulseMeasure](../../libraries/CH32RVTimerInput/examples/PulseMeasure/README.md), [RotaryEncoder](../../libraries/CH32RVTimerInput/examples/RotaryEncoder/README.md), [EdgeTimes](../../libraries/CH32RVTimerInput/examples/EdgeTimes/README.md) |
| A complementary pair of PWMs with dead time | [HalfBridge](../../libraries/CH32RVTimerOutput/examples/HalfBridge/README.md) |
| A single pulse | [OnePulse](../../libraries/CH32RVTimerOutput/examples/OnePulse/README.md) |
| Sample the ADC without a break | [AdcStreamStats](../../libraries/CH32RVAdcStream/examples/AdcStreamStats/README.md) → [AdcTriggered](../../libraries/CH32RVAdcStream/examples/AdcTriggered/README.md) |
| Never miss a voltage leaving a range | [AdcWatchdog](../../libraries/CH32RVAdcStream/examples/AdcWatchdog/README.md) |
| Convert pins at set instants while the sketch works | [AdcTimedRounds](../../libraries/CH32RVAdcStream/examples/AdcTimedRounds/README.md) |
| The high-speed ADC (H41x) | [HsAdcRead](../../libraries/CH32RVHsAdc/examples/HsAdcRead/README.md) → [HsAdcStream](../../libraries/CH32RVHsAdc/examples/HsAdcStream/README.md) |
| Capture or drive waveforms on pins | [LogicPulseDecode](../../libraries/CH32RVLogicCapture/examples/LogicPulseDecode/README.md), [LogicOutputCounter](../../libraries/CH32RVLogicOutput/examples/LogicOutputCounter/README.md) |
| Output a waveform's voltage (DAC) | [DacWaves](../../libraries/CH32RVDac/examples/DacWaves/README.md) |
| Output sound (I2S) | [SineWave](../../libraries/I2S/examples/SineWave/README.md) |

## Structure, and what the chips offer

| What you want | Example |
|---|---|
| Pass data from an interrupt to `loop()` | [QueueFromInterrupt](../../libraries/CH32RVSyncKit/examples/QueueFromInterrupt/README.md) |
| Write several jobs separately | [BasicWork](../../libraries/CH32RVTaskKit/examples/BasicWork/README.md) → [ButtonBlinkConsole](../../libraries/CH32RVTaskKit/examples/ButtonBlinkConsole/README.md) |
| Use both cores (H417) | [DualCoreV3F](../../libraries/CH32RV/examples/07.Chips/CH32H417/DualCoreV3F/README.md), [DualCoreMessages](../../libraries/CH32RV/examples/07.Chips/CH32H417/DualCoreMessages/README.md) |
| Use the small I/O processor (X03x, V205, H41x) | [PiocWs2812](../../libraries/CH32RVPioc/examples/PiocWs2812/README.md), [the other PIOC examples](../../libraries/CH32RVPioc/README.md) |
| Leave copying memory to DMA | [DmaCopy](../../libraries/CH32RVDma/examples/DmaCopy/README.md) |
| Run a function from RAM to make it faster | [RunFromRam](../../libraries/CH32RV/examples/06.System/RunFromRam/README.md) |
| Put a clock of the chip on a pin | [ClockOutput](../../libraries/CH32RV/examples/06.System/ClockOutput/README.md) |
| Encryption (H41x) | [EcdcAes](../../libraries/CH32RVEcdc/examples/EcdcAes/README.md) |
| A camera, a PDM microphone | [DvpFrameInfo](../../libraries/CH32RVDvp/examples/DvpFrameInfo/README.md), [PdmLevel](../../libraries/CH32RVDfsdm/examples/PdmLevel/README.md) |

Anything not listed here can be found from [Bundled libraries](../reference/libraries.md).

## Before combining

When you join two examples, check these.

- **Do they use the same pins?** Interrupts on pins with the same number (`PA3` and `PB3`) clash too.
- **Does one stop in `delay()`?** While one waits, the other stands still. [How to structure a sketch](sketch-guide.md) shows how to write without stopping.
- **Do you look at the return values?** Communication functions report failure there.
- **Does anything change a buffer while it is being sent?** With DMA and direct transfers, leave it alone until you are told it is done.
- **Is there enough RAM?** See [Memory and capacity](memory.md).
