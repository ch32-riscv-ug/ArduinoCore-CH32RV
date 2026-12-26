# はじめかた

[English](getting-started.md)

CH32 の石やボードを初めて使う人が、LED を点滅させ、`Serial` の文字を PC で見るところまでの手順です。

1. [用意するもの](#1-用意するもの)
2. [インストールする](#2-インストールする)
3. [配線する](#3-配線する)
4. [ボードとポートを選ぶ](#4-ボードとポートを選ぶ)
5. [LED を点滅させる](#5-led-を点滅させる)
6. [Serial の出力を見る](#6-serial-の出力を見る)
7. [次に読むもの](#7-次に読むもの)

## 1. 用意するもの

- CH32 の RISC-V の石が載ったボード。石の型番（`CH32V203C8T6` など）を控えておきます
- 書き込みの手段。次のどちらか

| 手段 | 使える石 | 特徴 |
|---|---|---|
| **デバッグプローブ**（WCH-LinkE を推奨） | 全部 | 動かなくなったスケッチも書き直せる。書き込み、シリアル、デバッガが 1 本で済む |
| **USB ケーブルだけ** | USB で書けるボード（下の表） | 部品が要らない。スケッチの作りによっては、次に書くときにボードのボタン操作が要る |

石を単体で使うときや、どれを買うか迷うときは WCH-LinkE を用意してください。初代の WCH-Link（E の付かないもの）は、CH32V002 / V003 / V004 に書けません。

USB だけで始められるボード:

| ボード | 最初の書き込み |
|---|---|
| UIAPduino Pro Micro CH32V003 V1.4 | RESET を押しながら USB につなぎ、つないだらすぐ離す（[手順](uiapduino-hid-upload.ja.md)） |
| Seeed Studio XIAO CH32X035 | B（BOOT）を押しながら USB につなぐ |
| BOOT（DOWNLOAD）キーのある CH32X035 のボード（WeAct など） | キーを押しながら USB につなぐ |
| BOOT0 のジャンパかキーのある CH32V103 / V20x / V30x / L103 のボード | BOOT0 を High にして USB につなぐ |

WeAct の CH32V003 / V006 CoreBoard は、USB 用のブートローダーを一度プローブで入れると、次から USB で書けます（[書き込み経路](upload-routes.ja.md)）。

## 2. インストールする

### Arduino IDE

1. ファイル > 基本設定 > 追加のボードマネージャの URL に、次の 1 行を足します。

   ```text
   https://ch32-riscv-ug.github.io/ArduinoCore-CH32RV/package_ch32-riscv-ug_index.json
   ```

2. ツール > ボード > ボードマネージャ で「CH32 RISC-V」を探し、インストールします。コンパイラと書き込みツールも一緒に入ります。

### arduino-cli

```sh
arduino-cli config add board_manager.additional_urls https://ch32-riscv-ug.github.io/ArduinoCore-CH32RV/package_ch32-riscv-ug_index.json
arduino-cli core update-index
arduino-cli core install ch32-riscv-ug:ch32rv
```

`arduino-cli core update-index` と `arduino-cli core upgrade` で、新しい版に上がります。

`sketch.yaml` のプロファイルだけでコアを使うと、`wchlink://` や `oep://` のポートが一覧に出ません（arduino-cli が、プロファイルで入れたコアのポートの検出を動かさないため）。上のとおりにインストールするか、`-p wchlink://<serial> -l wchlink` のように指定してください。

### Linux の権限

Linux では、プローブやブートローダーを一般の利用者が開けるように、最初に一度だけ udev のルールを入れます。`<版>` は入った `ch32rv` の版です。

```sh
~/.arduino15/packages/ch32-riscv-ug/tools/ch32rv/<版>/ch32rv doctor --emit-udev | sudo tee /etc/udev/rules.d/60-ch32rv.rules
sudo udevadm control --reload-rules && sudo udevadm trigger
```

終わったら、プローブやボードを抜き差しします。

## 3. 配線する

USB だけで書くボードは、この節を飛ばして [4](#4-ボードとポートを選ぶ) へ進みます。

WCH-LinkE とボードを、次の 3〜6 本でつなぎます。

| WCH-LinkE | ボード | 用途 |
|---|---|---|
| GND | GND | 必ずつなぐ |
| 3V3 | 3V3 | ボードに電源を送るとき。ボードに別の電源があるなら、つながない |
| SWDIO | 下の表の SWDIO | 書き込みとデバッグ |
| SWCLK | 下の表の SWCLK（1 線の石では要らない） | 同上 |
| RX | 石の TX（下の表） | `Serial` の出力を PC へ |
| TX | 石の RX（下の表） | PC から `Serial` へ。送らないなら要らない |

| 系列 | SWDIO | SWCLK | `Serial` の TX / RX |
|---|---|---|---|
| CH32V002 / V003 / V004 | PD1 | 要らない | PD5 / PD6 |
| CH32V005 / V006 / V007 / M007 | PD1 | 要らない | PD5 / PD6 |
| CH32V103、V203、V208、V303、V305、V307、V317 | PA13 | PA14 | PA9 / PA10 |
| CH32V205 | PA13 | PA14 | PB6 / PB7 |
| CH32V407 / V467 | PA13 | PA14 | PA9 / PA10 |
| CH32X033 | PC18 | PC19 | PA10 / PA11 |
| CH32X035 | PC18 | PC19 | PB10 / PB11 |
| CH32X305 / X315 | PA13 | PA14 | PD4 / PD5 |
| CH32L103 | PA13 | PA14 | PA9 / PA10 |
| CH32M103 | PA13 | PA14 | PB6 / PB7 |
| CH32M030 | PA3 | PA2 | PC1 / PC2 |
| CH32H415 / H417 | PB9 | PB8 | PB14 / PB15 |
| CH32H416 | PB9 | PB8 | PB6 / PB7 |

端子の少ない型番では、`Serial` の端子が表と違います。

| 型番 | `Serial` の TX / RX |
|---|---|
| CH32V208GBU6、CH32V305FBP6 / GBU6、CH32L103F8P6 | PB6 / PB7 |
| CH32M030C8U3 / G8R7 / K8U7 | PB6 / PB5 |
| CH32H417MEU6 | PA9 / PA10 |
| CH32H417WEU6 | PD13 / PD12 |
| CH32V002D4U6、CH32V005D6U6、CH32V006D8U7 | 既定の端子が無い。`Serial.setPins(rx, tx)` で選ぶ |

ほかの端子に変えることもできます（[端子と周辺の基本](pins-and-peripherals.ja.md)）。

- **電圧:** WCH-LinkE の信号は 3.3 V です。CH32H41x では、一部の端子が起動時に 1.2 V で動くので、3.3 V の信号をつなぐ前に [VIO18 Supply](board-menus.ja.md#vio18-supplyvio18) を読んでください。
- 電源の配線を確かめてから、USB を挿します。

## 4. ボードとポートを選ぶ

1. ツール > ボード > CH32 RISC-V から、自分のボードを選びます。製品名が無ければ、石の系列の Generic を選びます（CH32V203C8T6 なら **Generic CH32V203**）。
2. ツール > Part Number で型番を選びます。分からなければ `ANY` のままで動きます。
3. ツール > ポート で、書き込みの相手を選びます。

| 手段 | 選ぶポート |
|---|---|
| WCH-Link / WCH-LinkE | `wchlink://...` |
| OEP プローブ | `oep://...` |
| USB だけ（最初の書き込み） | `ch32rv-bootloader://WAIT_FOR_BOOT`（書き込みを押した後で、ボードをブートローダーに入れる） |
| USB だけ（2 回目から） | ボードの名前の付いた `ch32rv-app://...` かシリアルポート |

ほかのメニューは既定のままで構いません。

## 5. LED を点滅させる

1. ファイル > スケッチ例 > CH32RV > 01.Basics > Blink を開きます。
2. Generic のボードを選んだときは、スケッチの先頭に、LED のつながった端子を書きます。製品名のボードでは要りません。

   ```cpp
   #define LED_BUILTIN PA1   // ボードの回路図で LED の端子を確かめる
   ```

   LED の無いボードでは、端子 → 抵抗（330 Ω〜1 kΩ）→ LED の長い足、LED の短い足 → GND とつなぎます。
3. 「書き込み」を押します。

`WAIT_FOR_BOOT` を選んだときは、書き込みを押してから 60 秒のうちに、[1](#1-用意するもの) の操作でボードをブートローダーに入れます。

LED が 0.5 秒ごとに点滅すれば成功です。LED の端子が分からないときは、例の `CH32RV > 02.GPIO > PinCapabilities` が、その石にある端子の一覧を `Serial` に出します。

## 6. Serial の出力を見る

次のスケッチを書き込みます。

```cpp
void setup() {
  Serial.begin(115200);
}

void loop() {
  Serial.print("millis = ");
  Serial.println(millis());
  delay(1000);
}
```

書き込んだときと同じ `wchlink://...` のポートのまま、シリアルモニタを 115200 bps で開きます。1 秒ごとに行が増えれば成功です。

`Serial` は石の UART（上の表の TX / RX の端子）に出ます。UART の線をつながないとき、USB だけで書くときは、別の出し方を使います。

| つなぎ方 | スケッチで使うもの |
|---|---|
| UART の線をつないだ | `Serial` |
| デバッグ線だけ | `SerialDMSeq`（`#include <SerialDMSeq.h>`。使い方は `Serial` と同じ） |
| 石の USB を PC につないだ | `SerialUSB`（`#include <CH32RVUsbDevice.h>`） |

どれも `wchlink://...` やボードのポートのシリアルモニタで読めます。違いは [デバッグ出力](debug-output.ja.md) にあります。

USB だけで書くボードでは、`SerialUSB.begin()` を入れたスケッチを書いておくと、次からボタンを押さずに書き込めます。

## うまくいかないとき

| 症状 | 確かめること |
|---|---|
| ポートの一覧にプローブが出ない | Linux なら [udev のルール](#linux-の権限)。プローブを抜き差しする |
| 書き込みで接続できない | GND、SWDIO、SWCLK の配線。石に電源が来ているか |
| `error[target-protected]` | 石に読み出し保護が掛かっている。[困ったとき](troubleshooting.ja.md) |
| 石の系列が違うと断られる（exit 23） | ツール > ボード と実物の石が違う |
| `no LED_BUILTIN on this board` | スケッチの先頭に `#define LED_BUILTIN` を書く |
| スケッチが大きすぎる | Part Number を実際の型番にする。[スケッチを小さくする](small-sketch.ja.md) |
| シリアルモニタに何も出ない | TX と RX が逆になっていないか。Generic の既定の端子と、ボードの配線が合っているか |

ほかの症状は [困ったとき](troubleshooting.ja.md) にあります。

## 7. 次に読むもの

| したいこと | 文書 |
|---|---|
| 端子の名前、PWM、アナログ入力、I2C、SPI | [端子と周辺の基本](pins-and-peripherals.ja.md) |
| `delay()` に頼らないスケッチを書く | [スケッチの組み立て方](sketch-guide.ja.md) |
| 目的に近い例を探す | [サンプルスケッチ案内](examples.ja.md) |
| 別の石を選ぶ | [石の選び方](choosing-a-chip.ja.md) |
| ほかの Arduino から移る | [ほかの環境から移るとき](moving-from-other-cores.ja.md) |
| メニューの意味 | [ボードメニュー](board-menus.ja.md) |
