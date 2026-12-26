# 例の案内

[English](examples.md)

例は、IDE の「ファイル → スケッチ例」から開きます。ここでは、どれから試すかを目的別に並べます。
それぞれの例のフォルダーに README があり、必要なもの、配線、操作、期待する表示、変えるときの注意が書いてあります。

## 動かし方

1. 例の README を読み、対応する型番、電源、使う端子を確かめる。
2. ボードと Part Number を選び、スケッチの先頭の端子の定数を、自分の基板に合わせる。
3. 書き込んで、[シリアルモニター](debug-output.ja.md)で表示を確かめる。
4. README の期待する結果と見比べてから、1 か所ずつ変えてみる。

初めてのボードなら、次の順がおすすめです。

1. [PinCapabilities](../../libraries/CH32RV/examples/02.GPIO/PinCapabilities/README.ja.md): その石にどの端子があり、何に使えるかを表示する
2. [Blink](../../libraries/CH32RV/examples/01.Basics/Blink/README.ja.md) と [SerialEcho](../../libraries/CH32RV/examples/04.Serial/SerialEcho/README.ja.md): LED とシリアル
3. [Timing](../../libraries/CH32RV/examples/01.Basics/Timing/README.ja.md): `delay()` で止めずに、いくつかのことを同時に進める
4. 目的の例

## 基本の入出力

| したいこと | 例 |
|---|---|
| ボタンを確実に読む | [ButtonDebounce](../../libraries/CH32RV/examples/01.Basics/ButtonDebounce/README.ja.md) |
| 端子の変化を割り込みで受ける、パルスの長さを測る | [PinInterrupt](../../libraries/CH32RV/examples/02.GPIO/PinInterrupt/README.ja.md)、[PulseIn](../../libraries/CH32RV/examples/02.GPIO/PulseIn/README.ja.md) |
| 電圧を読む、分解能を変える | [AnalogRead](../../libraries/CH32RV/examples/03.Analog/AnalogRead/README.ja.md)、[AnalogResolution](../../libraries/CH32RV/examples/03.Analog/AnalogResolution/README.ja.md) |
| 電源の電圧や石の温度を読む | [InternalAnalogRead](../../libraries/CH32RV/examples/03.Analog/InternalAnalogRead/README.ja.md) |
| 小さな電圧を内蔵のオペアンプで大きくして読む | [OpampGain](../../libraries/CH32RVOpamp/examples/OpampGain/README.ja.md) |
| 2 つの電圧のどちらが高いかを、割り込みで知る | [ComparatorEdges](../../libraries/CH32RVComparator/examples/ComparatorEdges/README.ja.md) |
| 明るさや速さを変える（PWM）、周波数を変える | [Fade](../../libraries/CH32RV/examples/01.Basics/Fade/README.ja.md)、[PwmFrequency](../../libraries/CH32RV/examples/03.Analog/PwmFrequency/README.ja.md) |
| 音を鳴らす | [ToneMelody](../../libraries/CH32RV/examples/01.Basics/ToneMelody/README.ja.md) |
| WS2812 などの色の LED | [RgbLed](../../libraries/CH32RV/examples/02.GPIO/RgbLed/README.ja.md) |
| 触ったことを読む | [TouchRead](../../libraries/CH32RV/examples/02.GPIO/TouchRead/README.ja.md) |
| サーボを動かす | [Sweep](../../libraries/Servo/examples/Sweep/README.ja.md) |

## シリアル、I2C、SPI、CAN

| したいこと | 例 |
|---|---|
| 1 行ずつ受け取る、決まった形のデータを受け取る | [SerialLineReceiver](../../libraries/CH32RV/examples/04.Serial/SerialLineReceiver/README.ja.md)、[SerialPacketReceiver](../../libraries/CH32RV/examples/04.Serial/SerialPacketReceiver/README.ja.md) |
| 線が静かになったら受け取る | [SerialReceiveEvent](../../libraries/CH32RV/examples/04.Serial/SerialReceiveEvent/README.ja.md) |
| RS-485、1 線、RTS / CTS | [SerialRS485](../../libraries/CH32RV/examples/04.Serial/SerialRS485/README.ja.md)、[SerialHalfDuplex](../../libraries/CH32RV/examples/04.Serial/SerialHalfDuplex/README.ja.md)、[SerialFlowControl](../../libraries/CH32RV/examples/04.Serial/SerialFlowControl/README.ja.md) |
| 速いデータを取りこぼさずに受ける（DMA） | [SerialDmaBuffers](../../libraries/CH32RV/examples/04.Serial/SerialDmaBuffers/README.ja.md) |
| UART を増やす | [SoftwareSerialExample](../../libraries/SoftwareSerial/examples/SoftwareSerialExample/README.ja.md) |
| I2C の機器を探す、読む | [I2CScanner](../../libraries/Wire/examples/I2CScanner/README.ja.md)、[I2CRegisterRead](../../libraries/Wire/examples/I2CRegisterRead/README.ja.md)。どの端子でも使う [SoftI2CScanner](../../libraries/Wire/examples/SoftI2CScanner/README.ja.md) |
| I2C の線が固まったときに戻す | [I2CTimeoutRecovery](../../libraries/Wire/examples/I2CTimeoutRecovery/README.ja.md) |
| I2C のターゲットになる | [I2CSlaveRegister](../../libraries/Wire/examples/I2CSlaveRegister/README.ja.md) |
| SPI を確かめる、フラッシュの ID を読む | [SPILoopback](../../libraries/SPI/examples/SPILoopback/README.ja.md)、[SpiFlashId](../../libraries/SPI/examples/SpiFlashId/README.ja.md) |
| 2 つの SPI の機器を 1 組の線につなぐ | [SpiSharedBus](../../libraries/SPI/examples/SpiSharedBus/README.ja.md) |
| SPI のペリフェラルになる | [SPISlaveSelfTest](../../libraries/CH32RVSPISlave/examples/SPISlaveSelfTest/README.ja.md) |
| CAN | [CANLoopback](../../libraries/Arduino_CAN/examples/CANLoopback/README.ja.md) |

## 表示器

| 表示器 | 例 |
|---|---|
| SH1106 の OLED（I2C） | [I2COledSH1106](../../libraries/Wire/examples/I2COledSH1106/README.ja.md)（ライブラリなし）、[I2COledSH1106TinyGFX](../../libraries/Wire/examples/I2COledSH1106TinyGFX/README.ja.md)、[I2COledSH1106U8g2](../../libraries/Wire/examples/I2COledSH1106U8g2/README.ja.md) |
| ST7789 の液晶（SPI） | [SpiDisplayTinyGFX](../../libraries/SPI/examples/SpiDisplayTinyGFX/README.ja.md)、DMA で送りながら計算する [SpiAsyncDisplay](../../libraries/SPI/examples/SpiAsyncDisplay/README.ja.md) |
| RGB の液晶パネル | [LtdcColorBars](../../libraries/CH32RVLtdc/examples/LtdcColorBars/README.ja.md) |

## 値やファイルを残す

| したいこと | 例 |
|---|---|
| 設定を石の中に残す | [BootCounter](../../libraries/Preferences/examples/BootCounter/README.ja.md) → [SavedSettings](../../libraries/Preferences/examples/SavedSettings/README.ja.md) |
| 構造体をそのまま残す（上級） | [FlashSettings](../../libraries/CH32RV/examples/06.System/FlashSettings/README.ja.md)。先に [フラッシュへの保存](flash-store.ja.md) を読む |
| I2C の EEPROM | [I2CEeprom](../../libraries/Wire/examples/I2CEeprom/README.ja.md) |
| SD カード | [SdLogger](../../libraries/SD/examples/SdLogger/README.ja.md) → [CardInfo](../../libraries/SD/examples/CardInfo/README.ja.md)（SPI）、[CardInfo](../../libraries/SD_MMC/examples/CardInfo/README.ja.md)（SDIO） |
| PC とファイルを受け渡す | [MSCFileSystem](../../libraries/CH32RVUsbDevice/examples/MSCFileSystem/README.ja.md) |

[保存のガイド](storage.ja.md)に、どれを選ぶかの説明があります。

## 時刻、低消費電力、見張り

| したいこと | 例 |
|---|---|
| `deepSleep()` の間も値を RAM に残す | [DeepSleepRecord](../../libraries/CH32RV/examples/06.System/DeepSleepRecord/README.ja.md) |
| 眠りながら、決まった間隔で測って残す | [SleepLogger](../../libraries/CH32RV/examples/06.System/SleepLogger/README.ja.md) |
| 時計とアラーム | [RtcAlarm](../../libraries/CH32RV/examples/06.System/RtcAlarm/README.ja.md) |
| 一定の間隔で関数を呼ぶ | [Blinker](../../libraries/Ticker/examples/Blinker/README.ja.md)、[TimerAlarm](../../libraries/CH32RV/examples/05.Timer/TimerAlarm/README.ja.md) |
| 固まったら再起動する | [WatchdogRecovery](../../libraries/CH32RV/examples/06.System/WatchdogRecovery/README.ja.md) |
| 再起動した理由を知る | [ResetReason](../../libraries/CH32RV/examples/06.System/ResetReason/README.ja.md) |
| 電圧が下がったことを知る | [LowVoltageDetect](../../libraries/CH32RV/examples/06.System/LowVoltageDetect/README.ja.md) |

## USB

| したいこと | 例 |
|---|---|
| USB のシリアルポートになる | [SerialUSBEcho](../../libraries/CH32RVUsbDevice/examples/SerialUSBEcho/README.ja.md) |
| ボタンでキー入力やマウス操作をする | [ButtonKeyboard](../../libraries/CH32RVUsbDevice/examples/ButtonKeyboard/README.ja.md)、[ButtonMouse](../../libraries/CH32RVUsbDevice/examples/ButtonMouse/README.ja.md)、[AnalogGamepad](../../libraries/CH32RVUsbDevice/examples/AnalogGamepad/README.ja.md) |
| ほかの USB 機器（MIDI、ドライブ、オーディオ、カメラ） | [USB デバイスの例の一覧](../../libraries/CH32RVUsbDevice/examples/README.ja.md) |
| ボードに USB の機器をつなぐ | [DeviceInfo](../../libraries/CH32RVUsbHost/examples/DeviceInfo/README.ja.md) → [USB ホストの例の一覧](../../libraries/CH32RVUsbHost/examples/README.ja.md) |
| USB-C の充電器から電圧をもらう | [ListProfiles](../../libraries/CH32RVUsbPd/examples/ListProfiles/README.ja.md) → [CycleVoltages](../../libraries/CH32RVUsbPd/examples/CycleVoltages/README.ja.md) |
| USB の無い石で USB の機器になる（実験的） | [SoftUsbEcho](../../libraries/CH32RVSoftUsbDevice/examples/SoftUsbEcho/README.ja.md)、[SoftUsbKeyboard](../../libraries/CH32RVSoftUsbDevice/examples/SoftUsbKeyboard/README.ja.md) |

キーボードやマウスの例は、つないだ PC に本当に入力します。先に README を読んでください。
どの石のどの端子で使えるかは [USB の使い方](usb.ja.md#系列ごとの口) にあります。

## ネットワーク

| したいこと | 例 |
|---|---|
| Ethernet につながるかを確かめる | [EthernetStatus](../../libraries/Network/examples/EthernetStatus/README.ja.md) → [EthernetDhcp](../../libraries/Network/examples/EthernetDhcp/README.ja.md) |
| 1 本の USB ケーブルで PC と通信する | [UsbNcmNetwork](../../libraries/Network/examples/UsbNcmNetwork/README.ja.md) |
| TCP と UDP | [TcpEchoServer](../../libraries/Network/examples/TcpEchoServer/README.ja.md)、[UdpEcho](../../libraries/Network/examples/UdpEcho/README.ja.md) |
| Web のページを出す | [HelloServer](../../libraries/WebServer/examples/HelloServer/README.ja.md)、名前で開けるようにする [MdnsWebServer](../../libraries/Network/examples/MdnsWebServer/README.ja.md) |
| Web から取ってくる | [BasicHttpClient](../../libraries/HTTPClient/examples/BasicHttpClient/README.ja.md)、[HttpsGet](../../libraries/NetworkClientSecure/examples/HttpsGet/README.ja.md)（HTTPS） |
| 時刻を合わせる | [NetworkTime](../../libraries/Network/examples/NetworkTime/README.ja.md) |
| SD カードやシリアルから更新する | [SdUpdate](../../libraries/Update/examples/SdUpdate/README.ja.md)、[SerialUpdate](../../libraries/Update/examples/SerialUpdate/README.ja.md) |
| 離れた所から書き込む | [BasicOTA](../../libraries/ArduinoOTA/examples/BasicOTA/README.ja.md)、[BasicHttpUpdate](../../libraries/HTTPUpdate/examples/BasicHttpUpdate/README.ja.md) |

始め方は [ネットワークの使い方](networking.ja.md) にあります。

## タイマー、モーター、信号の測定

| したいこと | 例 |
|---|---|
| 周期、パルスの幅、エンコーダーを読む | [PulseMeasure](../../libraries/CH32RVTimerInput/examples/PulseMeasure/README.ja.md)、[RotaryEncoder](../../libraries/CH32RVTimerInput/examples/RotaryEncoder/README.ja.md)、[EdgeTimes](../../libraries/CH32RVTimerInput/examples/EdgeTimes/README.ja.md) |
| 上下の対の PWM とデッドタイム | [HalfBridge](../../libraries/CH32RVTimerOutput/examples/HalfBridge/README.ja.md) |
| 1 回だけのパルス | [OnePulse](../../libraries/CH32RVTimerOutput/examples/OnePulse/README.ja.md) |
| ADC を続けて取り込む | [AdcStreamStats](../../libraries/CH32RVAdcStream/examples/AdcStreamStats/README.ja.md) → [AdcTriggered](../../libraries/CH32RVAdcStream/examples/AdcTriggered/README.ja.md) |
| 電圧が範囲から出たことを逃さない | [AdcWatchdog](../../libraries/CH32RVAdcStream/examples/AdcWatchdog/README.ja.md) |
| 決まった瞬間に端子を測る（スケッチは別の仕事） | [AdcTimedRounds](../../libraries/CH32RVAdcStream/examples/AdcTimedRounds/README.ja.md) |
| 高速 ADC（H41x） | [HsAdcRead](../../libraries/CH32RVHsAdc/examples/HsAdcRead/README.ja.md) → [HsAdcStream](../../libraries/CH32RVHsAdc/examples/HsAdcStream/README.ja.md) |
| 端子の波形を取り込む、出す | [LogicPulseDecode](../../libraries/CH32RVLogicCapture/examples/LogicPulseDecode/README.ja.md)、[LogicOutputCounter](../../libraries/CH32RVLogicOutput/examples/LogicOutputCounter/README.ja.md) |
| 波形の電圧を出す（DAC） | [DacWaves](../../libraries/CH32RVDac/examples/DacWaves/README.ja.md) |
| 音を出す（I2S） | [SineWave](../../libraries/I2S/examples/SineWave/README.ja.md) |

## 組み立て方と、石の機能

| したいこと | 例 |
|---|---|
| 割り込みから `loop()` へデータを渡す | [QueueFromInterrupt](../../libraries/CH32RVSyncKit/examples/QueueFromInterrupt/README.ja.md) |
| いくつもの仕事を分けて書く | [BasicWork](../../libraries/CH32RVTaskKit/examples/BasicWork/README.ja.md) → [ButtonBlinkConsole](../../libraries/CH32RVTaskKit/examples/ButtonBlinkConsole/README.ja.md) |
| 2 つのコアを使う（H417） | [DualCoreV3F](../../libraries/CH32RV/examples/07.Chips/CH32H417/DualCoreV3F/README.ja.md)、[DualCoreMessages](../../libraries/CH32RV/examples/07.Chips/CH32H417/DualCoreMessages/README.ja.md) |
| 小さな I/O プロセッサを使う（X03x、V205、H41x） | [PiocWs2812](../../libraries/CH32RVPioc/examples/PiocWs2812/README.ja.md)、[ほかの PIOC の例](../../libraries/CH32RVPioc/README.ja.md) |
| メモリのコピーを DMA に任せる | [DmaCopy](../../libraries/CH32RVDma/examples/DmaCopy/README.ja.md) |
| 関数を RAM で動かして速くする | [RunFromRam](../../libraries/CH32RV/examples/06.System/RunFromRam/README.ja.md) |
| チップのクロックを端子に出す | [ClockOutput](../../libraries/CH32RV/examples/06.System/ClockOutput/README.ja.md) |
| 暗号（H41x） | [EcdcAes](../../libraries/CH32RVEcdc/examples/EcdcAes/README.ja.md) |
| カメラ、PDM マイク | [DvpFrameInfo](../../libraries/CH32RVDvp/examples/DvpFrameInfo/README.ja.md)、[PdmLevel](../../libraries/CH32RVDfsdm/examples/PdmLevel/README.ja.md) |

ここに無いものは [同梱ライブラリ](../reference/libraries.ja.md) から探せます。

## 組み合わせる前に

例を 2 つつなぎ合わせるときは、次を確かめます。

- **端子が重なっていないか。** 同じ番号の端子の割り込み（`PA3` と `PB3`）も重なります。
- **`delay()` で止まっていないか。** 片方が待っている間、もう片方も止まります。[スケッチの組み立て方](sketch-guide.ja.md) に、止めない書き方があります。
- **戻り値を見ているか。** 通信の関数は、失敗したことを戻り値で知らせます。
- **送っている間のバッファを書き換えていないか。** DMA や直接の転送では、終わったという知らせが来るまで残しておきます。
- **RAM が足りるか。** [メモリと容量](memory.ja.md) を見てください。
