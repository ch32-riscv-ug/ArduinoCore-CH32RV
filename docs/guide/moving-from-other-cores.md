# Moving from another environment

[日本語](moving-from-other-cores.ja.md)

What is different, and what to write instead, when you come from an Arduino Uno (AVR), an ESP32, WCH's own Arduino core or ch32fun.

## For everyone

1. **Pins are written by name:** `PC13`, not `13` ([Pins and peripherals](pins-and-peripherals.md)).
2. **The Generic boards have no `LED_BUILTIN`.** Write your LED's pin.
3. **There is no Wi-Fi, no Bluetooth and no RTOS.**
4. **RAM is small:** 2 KB on V003. For sketches that use `String` a lot, see [Writing for a small chip](small-sketch.md).

## From an Arduino Uno / Nano (AVR)

| AVR | This core |
|---|---|
| `analogRead()` gives 0-1023 | 0-4095 (0-1023 on V003 only). `analogReadResolution(10)` in `setup()` makes it the same |
| `int` is 16 bits, `double` 32 bits | `int` is 32 bits, `double` 64 bits (slow). Use `float` for fractions |
| I2C may work on the internal pull-ups | It needs external pull-ups (about 4.7 kΩ) |
| 5 V | Most series are 3.3 V. V00x, V103 and X03x run from 5 V too |
| `EEPROM.h` | Not here. Use [Preferences](../../libraries/Preferences/README.md) |
| `F("...")`, `PROGMEM` | They work, and are not needed: strings stay in the flash without them |
| AVR registers such as `PORTB \|= _BV(5)` or `TCCR1A` | Do not work. Use `digitalWrite()` or a [timer library](../../libraries/CH32RVTimerOutput/README.md) |
| `MsTimer2`, `TimerOne` | [Ticker](../../libraries/Ticker/README.md) or `timerBegin()` |
| `analogReference()` | Not here. The reference is the supply; `analogReadMilliVolts()` makes up for its changes |
| `SoftwareSerial`, `Servo`, `tone()`, `SPI`, `Wire` | The same names |

A library written with nothing but the Arduino API (`digitalWrite()`, `Wire`, `SPI`, `Print`) often works unchanged. One that touches AVR registers does not.

## From an ESP32

Names and the order of arguments follow the ESP32 Arduino core 3.x wherever they can.

| ESP32 | This core |
|---|---|
| `Serial.begin(baud, config, rx, tx)`, `setPins(rx, tx)` | The same, but the pins come from fixed sets |
| `Wire.begin(sda, scl)`, `SPI.begin(sck, miso, mosi)` | The same, again from fixed sets |
| `Serial` over USB (CDC On Boot) | `Serial` is always a UART. USB is `SerialUSB` |
| `Preferences`, `Ticker`, `Update`, `ArduinoOTA`, `HTTPUpdate` | The same names. Send to `ArduinoOTA` from the IDE or `ch32rv`, not with `espota.py` |
| `ETH`, `Network`, `NetworkClient`, `NetworkClientSecure`, `WebServer`, `HTTPClient`, `DNSServer`, `MDNS` | The same names. `WiFiClient` becomes `NetworkClient` |
| `SD`, `SD_MMC`, `FS`, `File` | The same names. There is no LittleFS and no SPIFFS |
| `timerBegin()`, `touchRead()`, `analogReadMilliVolts()`, `analogContinuous()`, `rgbLedWrite()` | The same names |
| `ledcAttach()`, `ledcWrite()` | `analogWrite()`, `analogWriteFrequency()`, `analogWriteResolution()` |
| `dacWrite(pin, v)` | `analogWrite(CH32RV_DAC1_PIN, v)` |
| `ESP.restart()`, `esp_reset_reason()` | `CH32RV.restart()`, `CH32RV.getResetReason()` |
| `esp_light_sleep_start()`, `esp_deep_sleep_start()` | `CH32RV.lightSleep()`, `CH32RV.deepSleep()` ([Sleep and time](low-power-and-time.md)) |
| `esp_task_wdt_*()` | `CH32RV.wdtEnable()`, `CH32RV.wdtFeed()` |
| `esp_random()` | `ch32rv_random()` |
| `IRAM_ATTR` | `CH32RV_RAMFUNC` |
| `xTaskCreate()`, queues, semaphores | [CH32RVTaskKit](../../libraries/CH32RVTaskKit/README.md) and [CH32RVSyncKit](../../libraries/CH32RVSyncKit/README.md). CH32H41x has a second core as well ([Using both cores](dual-core.md)) |

As there is no RTOS, a long wait inside `loop()` stops USB and the network too. How to write code that waits is in [How to structure a sketch](sketch-guide.md).

## From WCH's own Arduino core

You can have both installed at once. The boards appear in separate groups of the menu.

| WCH's core | This core |
|---|---|
| Boards are named after the evaluation boards | Choose the "Generic" entry of the series and the part under Part Number |
| `PA0` or `PA_0` | `PA0` only |
| After `Serial` comes `Serial2` | After `Serial` comes `Serial1`: the number counts up and is not the USART's |
| Create a `HardwareSerial` with its pins | Call `setPins(rx, tx)` on `Serial1` and so on, which already exist |
| `ch32v20x.h` and library functions such as `GPIO_Init()` | Not included. Use the Arduino API or the bundled libraries |
| An interrupt function `TIM2_IRQHandler` | The same name works. In C++ add `extern "C"`, and add `CH32RV_INTERRUPT` |

```cpp
extern "C" CH32RV_INTERRUPT void TIM2_IRQHandler(void) { /* ... */ }
```

## From ch32fun

| ch32fun | This core |
|---|---|
| `funDigitalWrite(PD4, 1)`, `funPinMode()` | `digitalWrite(PD4, HIGH)`, `pinMode()`. With a constant pin they are a few instructions |
| `Delay_Ms()`, `Delay_Us()` | `delay()`, `delayMicroseconds()` |
| `printf()` goes to the probe | [SerialDMDATA](../../libraries/SerialDMDATA/README.md) or [SerialDMSeq](../../libraries/SerialDMSeq/README.md) ([Choosing the debug output](debug-output.md)) |
| Register names such as `GPIOD->BSHR = ...` | Not included. The core has names of its own inside, which change between versions ([the escape hatch](../../libraries/CH32RV/README.md#the-escape-hatch)) |
| `funconfig.h` | The Tools menu ([Choosing the board menus](board-menus.md)) |

The difference in size is about 370 bytes for Blink on CH32V003 ([comparison](../dev/size-vs-ch32fun.md)).

## How to go about it

1. First see that an empty sketch uploads and an LED blinks ([Getting started](getting-started.md)).
2. Change pin numbers to names.
3. Replace what the build rejects, one at a time, with the tables above.
4. Bring up one peripheral at a time: I2C with I2CScanner, a UART by looping it back.

If something is missing, look in [Support and limits by series](../reference/support-status.md).
