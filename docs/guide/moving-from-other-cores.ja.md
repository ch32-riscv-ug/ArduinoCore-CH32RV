# ほかの環境から移るとき

[English](moving-from-other-cores.md)

Arduino Uno（AVR）、ESP32、WCH 公式の Arduino コア、ch32fun から移る人のための、違いと書き換え方です。

## だれにも共通の違い

1. **端子は名前で書く。** `13` ではなく `PC13`（[端子と周辺の基本](pins-and-peripherals.ja.md)）。
2. **`LED_BUILTIN` は Generic のボードに無い。** LED の端子を自分で書く。
3. **Wi-Fi、Bluetooth、RTOS は無い。**
4. **RAM が小さい。** V003 は 2 KB です。`String` を多用するスケッチは [メモリの少ない石で書く](small-sketch.ja.md) を見てください。

## Arduino Uno / Nano（AVR）から

| AVR | このコア |
|---|---|
| `analogRead()` は 0〜1023 | 0〜4095（V003 だけ 0〜1023）。`setup()` で `analogReadResolution(10)` を呼ぶと同じになる |
| `int` は 16 ビット、`double` は 32 ビット | `int` は 32 ビット、`double` は 64 ビット（遅い）。小数は `float` を使う |
| I2C は内蔵プルアップで動くことがある | 外付けのプルアップ（4.7 kΩ ほど）が要る |
| 5 V | 多くの系列は 3.3 V。V00x、V103、X03x は 5 V でも動く |
| `EEPROM.h` | 無い。[Preferences](../../libraries/Preferences/README.ja.md) を使う |
| `F("...")`、`PROGMEM` | 書いてあっても動く。付けなくても文字列は flash に置かれる |
| `PORTB \|= _BV(5)`、`TCCR1A` など AVR のレジスタ | 動かない。`digitalWrite()` や、[タイマー](../../libraries/CH32RVTimerOutput/README.ja.md) のライブラリに替える |
| `MsTimer2`、`TimerOne` | [Ticker](../../libraries/Ticker/README.ja.md) か `timerBegin()` |
| `analogReference()` | 無い。基準は電源電圧。`analogReadMilliVolts()` が電源の変化を補う |
| `SoftwareSerial`、`Servo`、`tone()`、`SPI`、`Wire` | 同じ名前で使える |

ライブラリは、Arduino の API（`digitalWrite()`、`Wire`、`SPI`、`Print`）だけで書かれたものなら、多くがそのまま動きます。AVR のレジスタを直接使うものは動きません。

## ESP32 から

API の名前と引数の順番を、できるだけ ESP32 の Arduino コア 3.x に合わせています。

| ESP32 | このコア |
|---|---|
| `Serial.begin(baud, config, rx, tx)`、`setPins(rx, tx)` | 同じ。ただし選べる端子の組が決まっている |
| `Wire.begin(sda, scl)`、`SPI.begin(sck, miso, mosi)` | 同じ。同じく端子の組が決まっている |
| USB の `Serial`（CDC On Boot） | `Serial` はいつも UART。USB は `SerialUSB` |
| `Preferences`、`Ticker`、`Update`、`ArduinoOTA`、`HTTPUpdate` | 同じ名前。`ArduinoOTA` へ書くのは `espota.py` ではなく IDE か `ch32rv` |
| `ETH`、`Network`、`NetworkClient`、`NetworkClientSecure`、`WebServer`、`HTTPClient`、`DNSServer`、`MDNS` | 同じ名前。`WiFiClient` は `NetworkClient` に |
| `SD`、`SD_MMC`、`FS`、`File` | 同じ名前。LittleFS と SPIFFS は無い |
| `timerBegin()`、`touchRead()`、`analogReadMilliVolts()`、`analogContinuous()`、`rgbLedWrite()` | 同じ名前 |
| `ledcAttach()`、`ledcWrite()` | `analogWrite()`、`analogWriteFrequency()`、`analogWriteResolution()` |
| `dacWrite(pin, v)` | `analogWrite(CH32RV_DAC1_PIN, v)` |
| `ESP.restart()`、`esp_reset_reason()` | `CH32RV.restart()`、`CH32RV.getResetReason()` |
| `esp_light_sleep_start()`、`esp_deep_sleep_start()` | `CH32RV.lightSleep()`、`CH32RV.deepSleep()`（[休止と時刻](low-power-and-time.ja.md)） |
| `esp_task_wdt_*()` | `CH32RV.wdtEnable()`、`CH32RV.wdtFeed()` |
| `esp_random()` | `ch32rv_random()` |
| `IRAM_ATTR` | `CH32RV_RAMFUNC` |
| `xTaskCreate()`、キュー、セマフォ | [CH32RVTaskKit](../../libraries/CH32RVTaskKit/README.ja.md) と [CH32RVSyncKit](../../libraries/CH32RVSyncKit/README.ja.md)。CH32H41x は 2 つのコアも使える（[2 つのコアを使う](dual-core.ja.md)） |

RTOS が無いので、`loop()` の中で長く待つと、USB とネットワークも止まります。待つ処理の書き方は [スケッチの組み立て方](sketch-guide.ja.md) にあります。

## WCH 公式の Arduino コアから

両方を同時に入れておけます。ボードは、メニューの別のグループに出ます。

| WCH のコア | このコア |
|---|---|
| ボードは評価ボードの名前 | 系列の「Generic」を選び、Part Number で型番を選ぶ |
| `PA0`、`PA_0` | `PA0` だけ |
| `Serial` の次は `Serial2` | `Serial` の次は `Serial1`（番号は USART の番号ではなく順番） |
| 端子を渡して `HardwareSerial` を作る | 用意された `Serial1` などに `setPins(rx, tx)` |
| `ch32v20x.h` と `GPIO_Init()` などのライブラリ関数 | 含まない。Arduino の API か、同梱のライブラリを使う |
| 割り込みの関数 `TIM2_IRQHandler` | 同じ名前で書ける。C++ では `extern "C"` を付け、`CH32RV_INTERRUPT` を付ける |

```cpp
extern "C" CH32RV_INTERRUPT void TIM2_IRQHandler(void) { /* ... */ }
```

## ch32fun から

| ch32fun | このコア |
|---|---|
| `funDigitalWrite(PD4, 1)`、`funPinMode()` | `digitalWrite(PD4, HIGH)`、`pinMode()`。端子を定数で書けば数命令になる |
| `Delay_Ms()`、`Delay_Us()` | `delay()`、`delayMicroseconds()` |
| `printf()` がプローブへ出る | [SerialDMDATA](../../libraries/SerialDMDATA/README.ja.md) か [SerialDMSeq](../../libraries/SerialDMSeq/README.ja.md)（[デバッグ出力の選び方](debug-output.ja.md)） |
| `GPIOD->BSHR = ...` のレジスタの名前 | 含まない。コアの内部の名前はあるが、版で変わる（[逃げ道](../../libraries/CH32RV/README.ja.md#逃げ道)） |
| `funconfig.h` | ツールのメニュー（[ボードメニューの選び方](board-menus.ja.md)） |

大きさの差は、CH32V003 の Blink で約 370 バイトです（[比較](../dev/size-vs-ch32fun.ja.md)）。

## 書き換えの進め方

1. 空のスケッチが書き込めて、LED が点滅するところまで先に確かめる（[はじめに](getting-started.ja.md)）。
2. 端子の番号を名前に変える。
3. ビルドのエラーを、上の表で 1 つずつ置き換える。
4. 周辺を 1 つずつ動かす。I2C は I2CScanner、UART は折り返しで確かめる。

見つからない機能があれば、[系列ごとの対応と制約](../reference/support-status.ja.md) を見てください。
