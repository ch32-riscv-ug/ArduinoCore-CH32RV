# 同梱ライブラリ

[English](libraries.md)

コアに入っているライブラリを、やりたいこと別に並べます。どれもインストールは要らず、`#include` するだけで使えます。
名前のリンク先が各ライブラリの説明（API、端子、制約）で、例は IDE の File → Examples、一覧は [例の案内](../guide/examples.ja.md) にあります。

- 「対応する系列」に無い系列でも、`#include` してビルドはできます。その場合は `begin()` が false を返すか、理由の書かれたビルドエラーになります。
- 系列の書き方: V00x = V002〜V007、V20x = V203 / V208、V30x = V303 / V305 / V307 / V317、V4x7 = V407 / V467、X03x = X033 / X035、H41x = H415 / H416 / H417。
- 端子の数やメモリーの量で使えない型番もあります。石の選び方は [石の選び方](../guide/choosing-a-chip.ja.md)、系列ごとの制約は [系列ごとの対応と制約](support-status.ja.md) を見てください。
- `Serial`・`analogWrite()`・`tone()` のようにライブラリを `#include` しなくても使える機能は、[公開する API](public-api.ja.md) にあります。

## 基本の通信

| ライブラリ | できること | 対応する系列 |
|---|---|---|
| [Wire](../../libraries/Wire/README.ja.md) | I2C のコントローラーとターゲット。`SoftWire` はどの端子でも | 全系列 |
| [SPI](../../libraries/SPI/README.ja.md) | SPI のコントローラー。DMA での転送、`SoftSPI` | 全系列 |
| [SoftwareSerial](../../libraries/SoftwareSerial/README.ja.md) | どの端子でも使える UART | 全系列 |
| [CH32RVSPISlave](../../libraries/CH32RVSPISlave/README.ja.md) | SPI のペリフェラル（スレーブ） | 全系列 |
| [Arduino_CAN](../../libraries/Arduino_CAN/README.ja.md) | CAN 2.0B | V20x、V205、V30x、V4x7、L103 / M103、H41x |
| [I2S](../../libraries/I2S/README.ja.md) | I2S の音声の入出力、TDM、PDM マイク | V30x、V4x7、H41x |
| [CH32RVQspi](../../libraries/CH32RVQspi/README.ja.md) | シリアルフラッシュを 1・2・4 本の線で | V205、H416 / H417 |

## PC やプローブへの出力

| ライブラリ | できること | 対応する系列 |
|---|---|---|
| [SerialDMSeq](../../libraries/SerialDMSeq/README.ja.md) | デバッグ線の上の双方向シリアル（番号と CRC つき） | 全系列 |
| [SerialDMDATA](../../libraries/SerialDMDATA/README.ja.md) | デバッグ線の上の双方向シリアル（minichlink の形式） | 全系列 |
| [SerialSDI](../../libraries/SerialSDI/README.ja.md) | デバッグ線の上の出力（WCH-Link の SDI） | 全系列 |

## USB

| ライブラリ | できること | 対応する系列 |
|---|---|---|
| [CH32RVUsbDevice](../../libraries/CH32RVUsbDevice/README.ja.md) | PC につなぐ機器になる: シリアル、キーボード、マウス、MIDI、ドライブ、音声、カメラ、ネットワーク、DFU | USB のある系列 |
| [CH32RVUsbHost](../../libraries/CH32RVUsbHost/README.ja.md) | USB の機器をつなぐ: キーボード、マウス、USB メモリ、シリアル変換器、MIDI、ハブ | USB ホストのある系列 |
| [CH32RVUsbPd](../../libraries/CH32RVUsbPd/README.ja.md) | USB PD の充電器に電圧を頼む、または電源になる | X035、L103 / M103、V205、X305 / X315、M030、H41x |
| [CH32RVSoftUsbDevice](../../libraries/CH32RVSoftUsbDevice/README.ja.md) | USB の回路の無い石で、低速の USB 機器になる（実験的） | V003、V00x、M007 |

## ネットワーク

| ライブラリ | できること | 対応する系列 |
|---|---|---|
| [Network](../../libraries/Network/README.ja.md) | Ethernet と USB の上の TCP / UDP、DHCP、DNS、mDNS、SNTP | Ethernet か USB のある系列 |
| [NetworkClientSecure](../../libraries/NetworkClientSecure/README.ja.md) | TLS（HTTPS など） | V307 / V317、V4x7、H41x |
| [WebServer](../../libraries/WebServer/README.ja.md) | HTTP のサーバー | Network と同じ |
| [HTTPClient](../../libraries/HTTPClient/README.ja.md) | HTTP / HTTPS のクライアント | Network と同じ |
| [DNSServer](../../libraries/DNSServer/README.ja.md) | 小さな DNS サーバー（キャプティブポータル用） | Network と同じ |

## 保存とファイル

| ライブラリ | できること | 対応する系列 |
|---|---|---|
| [Preferences](../../libraries/Preferences/README.ja.md) | 名前を付けた値を内蔵フラッシュに残す | 全系列 |
| [SD](../../libraries/SD/README.ja.md) | SPI でつなぐ SD カード | flash が 32 KB 以上の型番 |
| [SD_MMC](../../libraries/SD_MMC/README.ja.md) | SDIO でつなぐ SD カード（速い） | V30x（SDIO のある型番）、V4x7、H415 / H417 |
| [FS](../../libraries/FS/README.ja.md) | `File` の API と FAT のファイルシステム。RAM ディスクも | SD と同じ |

## スケッチの更新

| ライブラリ | できること | 対応する系列 |
|---|---|---|
| [ArduinoOTA](../../libraries/ArduinoOTA/README.ja.md) | IDE や `ch32rv` からネットワーク越しに書き込む | Network と同じ |
| [HTTPUpdate](../../libraries/HTTPUpdate/README.ja.md) | HTTP サーバーから新しいスケッチを取ってくる | Network と同じ |
| [Update](../../libraries/Update/README.ja.md) | 受け取ったイメージでスケッチを入れ替える（経路は自由） | 全系列 |

## 石の機能

| ライブラリ | できること | 対応する系列 |
|---|---|---|
| [CH32RV](../../libraries/CH32RV/README.ja.md) | `CH32RV` オブジェクト: リセット、休止、ウォッチドッグ、RTC、2 つのコアなど。基本の例もここ | 全系列 |
| [CH32RVDma](../../libraries/CH32RVDma/README.ja.md) | メモリの間のコピーと塗りつぶしを DMA で | 全系列 |
| [CH32RVEcdc](../../libraries/CH32RVEcdc/README.ja.md) | AES と SM4 の暗号化の回路 | H41x |
| [CH32RVLowPowerTimer](../../libraries/CH32RVLowPowerTimer/README.ja.md) | 休止の間も数えるタイマー | L103 / M103、H41x |
| [CH32RVPioc](../../libraries/CH32RVPioc/README.ja.md) | 小さな I/O プロセッサ（PIOC）に自分のプログラムを載せる | X033 / X035、V205、H41x |

## タイマーとモーター

| ライブラリ | できること | 対応する系列 |
|---|---|---|
| [Servo](../../libraries/Servo/README.ja.md) | RC サーボ | 全系列 |
| [Ticker](../../libraries/Ticker/README.ja.md) | 一定の間隔で関数を呼ぶ | 全系列 |
| [SoftPWM](../../libraries/SoftPWM/README.ja.md) | どの端子でも PWM | 全系列 |
| [CH32RVTimerOutput](../../libraries/CH32RVTimerOutput/README.ja.md) | 相補 PWM とデッドタイム、ブレーキ入力、1 発だけのパルス | 全系列 |
| [CH32RVTimerInput](../../libraries/CH32RVTimerInput/README.ja.md) | 周期とパルス幅の測定、ロータリーエンコーダー | 全系列 |

## アナログ

| ライブラリ | できること | 対応する系列 |
|---|---|---|
| [CH32RVAdcStream](../../libraries/CH32RVAdcStream/README.ja.md) | ADC の値を一定の速さで取り込み続ける | 全系列 |
| [CH32RVHsAdc](../../libraries/CH32RVHsAdc/README.ja.md) | 高速 ADC（10 ビット、20 Msps まで） | H41x |
| [CH32RVDac](../../libraries/CH32RVDac/README.ja.md) | DAC で波形を出す | V30x、V4x7、H41x |
| [CH32RVOpamp](../../libraries/CH32RVOpamp/README.ja.md) | 内蔵のオペアンプ | V003、V005〜V007 / M007、V20x、V30x、V205、V4x7、L103 / M103、X03x、H41x |
| [CH32RVComparator](../../libraries/CH32RVComparator/README.ja.md) | 内蔵のコンパレータ | V007 / M007、V205、L103 / M103、X03x、H41x |
| [CH32RVDfsdm](../../libraries/CH32RVDfsdm/README.ja.md) | PDM マイクと ΣΔ 変調器の受信 | H41x |

## 並列の入出力と画像

| ライブラリ | できること | 対応する系列 |
|---|---|---|
| [CH32RVLogicCapture](../../libraries/CH32RVLogicCapture/README.ja.md) | ポート全体を一定の速さで RAM に取り込む（ロジックアナライザー） | 全系列 |
| [CH32RVLogicOutput](../../libraries/CH32RVLogicOutput/README.ja.md) | ポート全体に波形のパターンを出す | 全系列 |
| [CH32RVUhsif](../../libraries/CH32RVUhsif/README.ja.md) | クロック付きの 16 ビット並列バス | H41x |
| [CH32RVDvp](../../libraries/CH32RVDvp/README.ja.md) | カメラの入力（DVP） | V307 / V317、V4x7、H41x |
| [CH32RVLtdc](../../libraries/CH32RVLtdc/README.ja.md) | RGB の液晶パネル | V4x7、H41x |
| [CH32RVGpha](../../libraries/CH32RVGpha/README.ja.md) | 矩形の塗りつぶし、画素の変換、重ね合わせ | H41x |

## スケッチの組み立て

| ライブラリ | できること | 対応する系列 |
|---|---|---|
| [CH32RVSyncKit](../../libraries/CH32RVSyncKit/README.ja.md) | キュー、通知、バッファ、期限と周期（RTOS なし） | 全系列 |
| [CH32RVTaskKit](../../libraries/CH32RVTaskKit/README.ja.md) | 仕事を「起動条件つきの関数」に分ける（RTOS なし） | 全系列 |
