# ArduinoCore-CH32RV

[English](README.md)

WCH の CH32 RISC-V マイコンを Arduino で使うためのコアです。RAM が 2 KB の CH32V003 から、400 MHz の 2 コアと 5 Gbit/s の
USB を持つ CH32H417 まで、同じ書き方のスケッチで動かせます。

コミュニティが作っているもので、WCH の公式プロジェクトではありません。

- **Arduino の関数とライブラリ:** `Serial`、`Wire`、`SPI`、`Servo`、`SoftwareSerial`、割り込み、PWM、アナログ入力
- **ESP32 と同じ形の API:** `Serial.setPins()`、`timerBegin()`、`Preferences`、`Network`、`WebServer`、`HTTPClient`、`SD`、`ArduinoOTA` など
- **USB:** キーボード、マウス、シリアル、MIDI、ドライブ、音声、カメラになる。USB の機器をつなぐホストにもなる
- **石の機能:** DMA での取り込みと出力、モーター用の PWM、オペアンプ、CAN、I2S、カメラ、液晶、2 つ目のコア
- **小さい:** 何もしないスケッチは 1 KB 未満、`Serial` に文字を出すスケッチは約 2 KB（CH32V003）
- **道具が 1 回のインストールでそろう:** コンパイラ、書き込み、シリアルモニター、デバッガ。Linux（x86_64、arm64）、macOS（Apple Silicon）、64 ビットの Windows の、Arduino IDE 2 と arduino-cli で使える

## 使える石とボード

| 系列 | 主な特徴 |
|---|---|
| CH32V002 / V003 / V004 / V005 / V006 / V007、M007 | 48 MHz、小さくて安い。5 V でも動く |
| CH32X033 / X035 | 48 MHz、USB、5 V でも動く。X035 は USB PD |
| CH32V103、L103 / M103、M030 | 72〜96 MHz、USB。L103 は低消費電力、M030 はモーター向け |
| CH32V203 / V205 / V208 | 144〜160 MHz、USB、CAN。V208 は Ethernet、V205 は High Speed の USB |
| CH32V303 / V305 / V307 / V317 | 144 MHz、FPU。V307 / V317 は Ethernet |
| CH32V407 / V467 | 200 MHz、RAM 200 KB、High Speed の USB、Ethernet、ベクトル演算 |
| CH32X305 / X315 | 240 MHz、High Speed の USB。X315 は SuperSpeed も |
| CH32H415 / H416 / H417 | 400 MHz + 100 MHz の 2 コア、RAM 896 KB、High Speed・SuperSpeed の USB、カメラ、液晶 |

どの系列にも、石を載せたボードなら何にでも使える `Generic <系列>` のボードがあります。ほかに、次の製品のボードがあります。

- UIAPduino Pro Micro CH32V003 V1.4
- WeAct CH32V003F4U6 CoreBoard、WeAct CH32V006F8U6 CoreBoard
- Seeed Studio XIAO CH32X035
- WeAct Logic Analyzer V2

flash・RAM・電源の一覧と選び方は [石の選び方](docs/guide/choosing-a-chip.ja.md)、系列ごとの制約は
[系列ごとの対応と制約](docs/reference/support-status.ja.md) にあります。Arm の CH32F と、無線の CH57x / CH58x / CH59x は扱いません。

## インストール

Arduino IDE の「ファイル → 基本設定 → 追加のボードマネージャの URL」に次を追加し、ボードマネージャから「CH32 RISC-V」をインストールします。

```text
https://ch32-riscv-ug.github.io/ArduinoCore-CH32RV/package_ch32-riscv-ug_index.json
```

arduino-cli では次のとおりです。

```sh
arduino-cli config add board_manager.additional_urls https://ch32-riscv-ug.github.io/ArduinoCore-CH32RV/package_ch32-riscv-ug_index.json
arduino-cli core update-index
arduino-cli core install ch32-riscv-ug:ch32rv
```

**Linux では、最初に一度だけ udev のルールを入れます**（[手順](docs/guide/getting-started.ja.md#linux-の権限)）。入れないと、プローブのポートが一覧に出ません。

## 最初の書き込み

書き込みには WCH-LinkE などのデバッグプローブを使います。USB だけで書き込めるボードもあります。

配線、ボードの選び方、LED の点滅、`Serial` の出力を見るまでを [はじめかた](docs/guide/getting-started.ja.md) に書きました。
うまくいかないときは [困ったとき](docs/guide/troubleshooting.ja.md) を見てください。

## ドキュメント

| 知りたいこと | 文書 |
|---|---|
| 初めて使う | [はじめかた](docs/guide/getting-started.ja.md) |
| どの石を使うか | [石の選び方](docs/guide/choosing-a-chip.ja.md) |
| AVR や ESP32、ほかの CH32 のコアから移る | [ほかの環境から移るとき](docs/guide/moving-from-other-cores.ja.md) |
| 端子の名前、PWM、I2C、SPI | [端子と周辺の基本](docs/guide/pins-and-peripherals.ja.md) |
| 目的に近い例 | [例の案内](docs/guide/examples.ja.md) |
| 使えるライブラリ | [同梱ライブラリ](docs/reference/libraries.ja.md) |
| ツール メニューの意味 | [ボードメニュー](docs/guide/board-menus.ja.md) |
| USB、ネットワーク、SD、低消費電力、2 つのコア | [ドキュメント一覧](docs/README.ja.md) |

## 版と互換

いまは 0.x です。版を上げると、API やメニューが変わることがあります。変わった所は [CHANGELOG](CHANGELOG.md) に書きます。
版をまたいで保つつもりのものは [公開する API](docs/reference/public-api.ja.md) にあります。

不具合や要望は [Issue](https://github.com/ch32-riscv-ug/ArduinoCore-CH32RV/issues) へお願いします。石の型番、ボードのメニューの設定、コアの版、
短いスケッチがあると、早く調べられます。

コアを直したい人は [ドキュメント一覧の「開発者向け」](docs/README.ja.md#4-開発者向け) から読んでください。

## ライセンス

本プロジェクトが作成したコードと文書は [MIT License](LICENSE) です。
第三者成果物には各成果物のライセンスが適用されます。

| path | 由来 | ライセンス |
|---|---|---|
| `cores/arduino/api/` | ArduinoCore-API 1.5.2 | LGPL-2.1-or-later |
| `libraries/FS/src/fatfs/` | FatFs R0.16 と作者の patch 1・2 | FatFs の license（1 条項の BSD 相当） |
| `libraries/Network/src/lwip-src/`、`lwip/`、`netif/`（そのヘッダー） | lwIP 2.2.1 | BSD-3-Clause |
| `libraries/NetworkClientSecure/src/mbedtls-src/`、`mbedtls/`、`psa/`、`tf-psa-crypto/`（そのヘッダー）、`extras/mbedtls-config-check/` | Mbed TLS 4.1.1 | Apache-2.0 または GPL-2.0-or-later |
| `libraries/CH32RVUsbHost/src/CH32RVUsbHostCdc.cpp` の USB シリアルチップの手順 | TinyUSB の cdc_host.c（Linux のドライバ由来）を書き直したもの | MIT |
| `bootloaders/uiapduino/`（UIAPduino のブートローダーの像 3 つとパッチ） | UIAP の rv003usb のフォーク（YuukiUmeta-UIAP/rv003usb 7ae2940）: 出荷時の V1.41、変更版、それにパッチを当てた softreboot | MIT（`LICENSE.rv003usb`） |
| `bootloaders/rv003usb/`（rv003usb のブートローダーの像 3 つとパッチ） | rv003usb 7f78d7b5 の bootloader / bootloader_v006（ch32fun a8242046） | MIT（`LICENSE.rv003usb`） |

固定 revision とファイル hash は `vendor/*.lock.toml` に記録し、検証ツールで一致を確認します。
