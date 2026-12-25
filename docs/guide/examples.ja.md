# サンプルスケッチ案内

[English](examples.md)

目的に合う小さな例から始め、配線と入出力を確認してから組み合わせるための案内です。
各スケッチの隣の `../README.ja.md` に、必要なもの・操作・期待する結果・API の使い方・改造時の注意を記載しています。

## 目的から選ぶ

| 用途 | ライブラリ・案内 | 最初に試す例 |
|---|---|---|
| 基本の入出力 | [CH32RV](../../libraries/CH32RV/examples/README.ja.md) | PinCapabilities → Blink / SerialEcho → Timing |
| ハードウェア I2C | [Wire](../../libraries/Wire/examples/I2CScanner/README.ja.md) | I2CScanner → I2CRegisterRead / I2CSlaveRegister → I2CTimeoutRecovery、I2COledSH1106 / I2COledSH1106U8g2 / I2COledSH1106TinyGFX（OLED の表示） |
| GPIO による I2C | [SoftWire](../../libraries/Wire/examples/SoftI2CScanner/README.ja.md) | SoftI2CScanner |
| ハードウェア SPI | [SPI](../../libraries/SPI/examples/SPILoopback/README.ja.md) | SPILoopback → SpiFlashId、SpiAsyncDisplay / SpiDisplayTinyGFX（ST7789 の表示器） |
| Ethernet、TCP / UDP、HTTP、mDNS、NTP | [Network](../../libraries/Network/README.ja.md) | EthernetStatus → EthernetDhcp → TcpEchoServer / UdpEcho → HttpGet → MdnsWebServer / NetworkTime |
| HTTPS（TLS、証明書を確かめる） | [NetworkClientSecure](../../libraries/NetworkClientSecure/examples/HttpsGet/README.ja.md) | HttpGet → HttpsGet |
| HTTP クライアントと Web サーバー（ESP32 の API） | [HTTPClient](../../libraries/HTTPClient/README.ja.md)、[WebServer](../../libraries/WebServer/README.ja.md) | BasicHttpClient、HelloServer |
| HTTP でスケッチを更新、DNS サーバー（ESP32 の API） | [HTTPUpdate](../../libraries/HTTPUpdate/README.ja.md)、[DNSServer](../../libraries/DNSServer/README.ja.md) | BasicHttpUpdate、CaptivePortal |
| ネットワーク越しに IDE から書き込む（ESP32 の API） | [ArduinoOTA](../../libraries/ArduinoOTA/README.ja.md) | BasicOTA |
| FAT 上のファイル（RAM ディスク、USB で PC と共有） | [FS](../../libraries/FS/README.ja.md) | RamDisk → MSCFileSystem（CH32RVUsbDevice） |
| SD カード（SPI、SDIO） | [SD](../../libraries/SD/README.ja.md)、[SD_MMC](../../libraries/SD_MMC/README.ja.md) | CardInfo |
| SPI のスレーブ | [CH32RVSPISlave](../../libraries/CH32RVSPISlave/README.ja.md) | SPISlaveSelfTest |
| GPIO による SPI | [SoftSPI](../../libraries/SPI/examples/SoftSPILoopback/README.ja.md) | SoftSPILoopback |
| GPIO による UART | [SoftwareSerial](../../libraries/SoftwareSerial/README.ja.md) | SoftwareSerialExample |
| サーボ | [Servo](../../libraries/Servo/examples/Sweep/README.ja.md) | Sweep |
| ISR とのデータ受け渡し | [CH32RVSyncKit](../../libraries/CH32RVSyncKit/examples/README.ja.md) | QueueFromInterrupt / DeadlinePeriod |
| 複数の仕事を組み合わせる | [CH32RVTaskKit](../../libraries/CH32RVTaskKit/examples/README.ja.md) | BasicWork → ButtonBlinkConsole |
| PC につなぐ USB 機器 | [CH32RVUsbDevice](../../libraries/CH32RVUsbDevice/examples/README.ja.md) | SerialUSBEcho → 目的のクラス |
| ボードへ USB 機器をつなぐ | [CH32RVUsbHost](../../libraries/CH32RVUsbHost/examples/README.ja.md) | DeviceInfo → 目的のクラス |
| USB-C 電源の交渉 | [CH32RVUsbPd](../../libraries/CH32RVUsbPd/examples/README.ja.md) | ListProfiles / CycleVoltages / WeActCH32X035OledTouch（OLED とタッチ） |
| ADC の連続取り込み、タイマー・端子の縁で | [CH32RVAdcStream](../../libraries/CH32RVAdcStream/README.ja.md) | AdcStreamStats → AdcTriggered → AdcFourTogether（X305 / X315） |
| 高速 ADC | [CH32RVHsAdc](../../libraries/CH32RVHsAdc/README.ja.md) | HsAdcRead → HsAdcStream |
| タイマーの入力（周期・パルス幅、エンコーダ、エッジの時刻） | [CH32RVTimerInput](../../libraries/CH32RVTimerInput/README.ja.md) | PulseMeasure / RotaryEncoder / EdgeTimes |
| タイマーの出力（相補 PWM・デッドタイム・ブレーキ、ワンパルス、出力比較） | [CH32RVTimerOutput](../../libraries/CH32RVTimerOutput/README.ja.md) | HalfBridge / OnePulse |
| I2S の音声の出し入れ | [I2S](../../libraries/I2S/README.ja.md) | SineWave |
| 低消費電力タイマー（休止中の計時・起床、パルスの数え） | [CH32RVLowPowerTimer](../../libraries/CH32RVLowPowerTimer/README.ja.md) | LowPowerTick |
| QSPI のフラッシュ | [CH32RVQspi](../../libraries/CH32RVQspi/README.ja.md) | QspiFlashInfo |
| LCD の RGB パネル | [CH32RVLtdc](../../libraries/CH32RVLtdc/README.ja.md) | LtdcColorBars(H417) |
| PDM マイク・ΣΔ 変調器 | [CH32RVDfsdm](../../libraries/CH32RVDfsdm/README.ja.md) | PdmLevel(H41x) |
| カメラのセンサー（DVP） | [CH32RVDvp](../../libraries/CH32RVDvp/README.ja.md) | DvpFrameInfo(V307 / V317・V4x7・H41x) |
| 周期・単発の呼び出し | [Ticker](../../libraries/Ticker/README.ja.md) | Blinker |
| 名前を付けた値を内蔵のフラッシュに残す | [Preferences](../../libraries/Preferences/README.ja.md) | BootCounter → SavedSettings |
| GPIO の取り込み | [CH32RVLogicCapture](../../libraries/CH32RVLogicCapture/README.ja.md) | LogicPulseDecode(全系列)/ LogicBurst → LogicStream(H41x) / LogicUhsif(H41x、UHSIF で 200 MS/s) |
| GPIO へのパターン出力 | [CH32RVLogicOutput](../../libraries/CH32RVLogicOutput/README.ja.md) | LogicOutputCounter(全系列、DMA でカウンターを出し、半分ずつ詰め直す) |
| UHSIF の状態機械 | [CH32RVUhsif](../../libraries/CH32RVUhsif/README.ja.md) | UhsifStates、UhsifTrigger(H41x) |
| デバッグ接続の文字出力 | [SerialSDI](../../libraries/SerialSDI/README.ja.md) | HelloSDI / PrintfToSDI |
| デバッグ接続の双方向端末 | [SerialDMDATA](../../libraries/SerialDMDATA/README.ja.md) | HelloDMDATA |
| デバッグ接続の双方向端末 | [SerialDMSeq](../../libraries/SerialDMSeq/README.ja.md) | HelloDMSeq |
| ソフトウェアの USB（シリアル・キーボード・マウス・ゲームパッド、実験的） | [CH32RVSoftUsbDevice](../../libraries/CH32RVSoftUsbDevice/README.ja.md) | SoftUsbEcho（V003・V00x・M007。UIAPduino はそのまま、ほかは setPins で D+ / D-）、SoftUsbOledMonitor（SH1106 の OLED に行と棒グラフ。TinyGFX）、SoftUsbKeyboard（端子を GND に落とすと 1 行打つ。LED に Caps Lock） |

USB を使う前に、Device・Host・PD の役割を分けて考えます。
Device は PC 等につなぐ機器、Host は接続された機器を制御する側、PD は電源の交渉です。
UART ログを見るための USB-UART アダプタも、MCU 自身の USB データ接続とは別です。

## UART・システム情報の次の例

`SerialEcho`の次は、固定長の[行受信](../../libraries/CH32RV/examples/04.Serial/SerialLineReceiver/README.ja.md)と[バイナリ受信](../../libraries/CH32RV/examples/04.Serial/SerialPacketReceiver/README.ja.md)で、入力待ちを分割する方法を試せます。
[SerialReceiveEvent](../../libraries/CH32RV/examples/04.Serial/SerialReceiveEvent/README.ja.md)は線が静かになったところでまとまりを受け取ります。UART のほかのモードは[SerialFlowControl](../../libraries/CH32RV/examples/04.Serial/SerialFlowControl/README.ja.md)（RTS / CTS）、[SerialRS485](../../libraries/CH32RV/examples/04.Serial/SerialRS485/README.ja.md)（トランシーバーの DE）、[SerialHalfDuplex](../../libraries/CH32RV/examples/04.Serial/SerialHalfDuplex/README.ja.md)（1 線）で試せます。[SerialDmaBuffers](../../libraries/CH32RV/examples/04.Serial/SerialDmaBuffers/README.ja.md)は DMA が運ぶ大きいバッファで 1 Mbaud の流れを受け取ります。
[SystemInfo](../../libraries/CH32RV/examples/06.System/SystemInfo/README.ja.md)・[ResetReason](../../libraries/CH32RV/examples/06.System/ResetReason/README.ja.md)・[WatchdogRecovery](../../libraries/CH32RV/examples/06.System/WatchdogRecovery/README.ja.md)はUARTだけで試せるシステムAPIの入口です。[WindowWatchdog](../../libraries/CH32RV/examples/06.System/WindowWatchdog/README.ja.md)（窓ウォッチドッグ）と[RtcAlarm](../../libraries/CH32RV/examples/06.System/RtcAlarm/README.ja.md)（RTCの暦とアラーム、アラームまでの休止、バックアップレジスタ）がその先です。
名前を付けた値を内蔵のフラッシュに残すのは、[Preferences](../../libraries/Preferences/README.ja.md)の[BootCounter](../../libraries/Preferences/examples/BootCounter/README.ja.md)と[SavedSettings](../../libraries/Preferences/examples/SavedSettings/README.ja.md)です（ESP32 と同じ API）。構造体をそのまま残す[FlashSettings](../../libraries/CH32RV/examples/06.System/FlashSettings/README.ja.md)・[FlashSettingsTwoBanks](../../libraries/CH32RV/examples/06.System/FlashSettingsTwoBanks/README.ja.md)は上級者向けです。制約と費用は[フラッシュへの保存](flash-store.ja.md)を読んでから使います。
`Fade`の次は[PwmFrequency](../../libraries/CH32RV/examples/03.Analog/PwmFrequency/README.ja.md)で、周波数とdutyの違いを観察します。

## 物理入力からUSB HIDへ

[ButtonDebounce](../../libraries/CH32RV/examples/01.Basics/ButtonDebounce/README.ja.md)で押下・解放を安定させてから、
[ButtonKeyboard](../../libraries/CH32RVUsbDevice/examples/ButtonKeyboard/README.ja.md)・[ButtonMouse](../../libraries/CH32RVUsbDevice/examples/ButtonMouse/README.ja.md)でホスト入力へ進みます。
[AnalogInputToPwm](../../libraries/CH32RV/examples/01.Basics/AnalogInputToPwm/README.ja.md)で数値範囲の変換を確認したら、
[AnalogGamepad](../../libraries/CH32RVUsbDevice/examples/AnalogGamepad/README.ja.md)で2軸の中央補正と中立帯を試せます。

## サンプルを動かす手順

1. 対象の `.ino` と個別 README を読み、正確な型番、電源、入力電圧、使う端子を確認します。
2. ボードと Part Number を選び、スケッチ冒頭の端子定数を自分の基板へ合わせます。
3. [書き込み経路](upload-routes.ja.md) に合う方法で書き込みます。
4. ログや操作先のアプリを開き、README の操作と期待する結果を照合します。
5. 一つずつ変更し、失敗時の戻り値・切断・入力なしの場合も確認します。

IDE では「ファイル → スケッチ例 → ライブラリ名」から開きます。
CLI でビルドする場合は、各共通ガイドのコマンドのボード指定とスケッチのパスを置き換えます。
profile はビルド条件であり実機動作の保証ではありません。詳細は [examples のビルド規則](../dev/examples-build-rules.ja.md) を参照します。

## 組み合わせる前の確認

| 確認するもの | 理由 |
|---|---|
| 端子・電源・周辺回路 | 同じ pad の兼用、I/O 電圧、モーター等の電源条件はソフトウェアだけでは解決しない |
| API の単位 | ms / µs、Hz、mV / mA、サンプル数 / バイト数を区別する |
| 戻り値 | 成功の `bool`、実際に処理した長さ、未受信の `-1` を区別する |
| オブジェクトと配列の寿命 | function、callback の参照先、DMA や直接転送のバッファを使用中に破棄・上書きしない |
| 処理を実行する場所 | ISR、`loop()`、通知 callback、応答を作る provider を区別する |
| 待ちと再試行 | 例の `delay()` や大量ログが、ほかの入力・転送の処理を遅らせることがある |

[スケッチの組み立て方](sketch-guide.ja.md) では、時刻比較、割り込みとの受け渡し、
`deliverEvents()` と短い仕事の組み合わせを説明しています。
対応系列や実装上の上限は、個別例に複製せず、各ライブラリ README と
[USB の対応表](usb.ja.md#対応状況)・[ペリフェラル対応](../reference/peripheral-support.ja.md) を参照してください。
