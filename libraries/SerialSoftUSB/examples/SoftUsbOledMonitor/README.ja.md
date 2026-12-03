# SoftUsbOledMonitor

[English](README.md)

UIAPduino（CH32V003。V006 など V00x の板も同じ書き方で使える）を小さな USB の表示器にします。PC から SerialSoftUSB に送った行を SH1106（128x64 の OLED）に出し、数で始まる
行はその数を棒グラフに足します。表示は [TinyGFX](https://github.com/tanakamasayuki/TinyGFX) で、文字は `TinyGFXText`（5x8 の
フォント、画面のバッファなし）、グラフは下の 3 行だけを 128 バイトの帯で描きます。

## 必要なもの

- UIAPduino（今ある板は Pro Micro CH32V003 V1.4。ボードはその板、CPU Clock 48 MHz）。USB の端子を持たない V00x の板でも、
  スケッチの `setPins(PD3, PD4)` を自分の D+ / D- にすれば動きます（D- は 1.5 kΩ で 3.3 V へプルアップ）
- SH1106 の 128x64 の OLED モジュール（I2C、アドレス 0x3C。0x3D のものはスケッチの `OLED_ADDRESS` を変える）
- ライブラリ TinyGFX 0.3.0（ライブラリマネージャーで「TinyGFX」）

## 配線

OLED の SDA と SCL は、板の I2C の端子（`Wire` の既定）へつなぎます。UIAPduino Pro Micro CH32V003 V1.4 では次のとおりです。

| OLED | UIAPduino Pro Micro CH32V003 V1.4 |
|---|---|
| VCC | 3.3V |
| GND | GND |
| SDA | 3（PC1） |
| SCL | 4（PC2） |

多くのモジュールは SDA と SCL のプルアップ（4.7〜10 kΩ）を載せています。無ければ 3.3 V へ付けます。

## 操作

1. 書き込む。最初は板の HID のブートローダーで（IDE の port は `ch32rv-bootloader://WAIT_FOR_BOOT` を選んで書き込みを押し、RESET を押したまま USB をつないで、すぐ離す）。
   RESET なしで書くには、ブートローダーを CMD `B` で留まるものに更新します（例の
   [UIAPduinoBootloader](../../../CH32RV/examples/08.Boards/UIAPduinoBootloader/README.ja.md) で `image_softreboot`。
   [bootloaders/uiapduino](../../../../bootloaders/uiapduino/README.ja.md)）。更新すると、2 回目からは下の port のまま RESET なしで書けます。
2. 板は USB に HID シリアル（`1209:0001`）として現れ、IDE の port に `ch32rv-hid://<USB の位置>`「HID serial」が出ます。
3. その port でシリアルモニターを開き、行を送る。PC から直接なら `ch32rv monitor --source hid`。
   - `hello` → 中段に `HELLO` と出る（最後の 3 行。1 行 25 文字まで、長い分は切る。高さ 8 ドットの文字では小文字が読みにくいので、画面には大文字で出す）。
   - `42` や `75 cpu` のように数で始まる行 → 0〜100 に収めて下段の棒グラフに足し、`VALUE 42` と出る。
   - どの行にも `ok` が返る。

## 期待する結果

- 上段: `USB`（PC が問い合わせている間。いなければ `---`）、受けた行数（`LINES`）とバイト数。
- 中段: 最後の 3 行。下段の上: 最後の数。下段: 63 点の棒グラフ（新しいものが右）。

## うまくいかないとき

- 画面が何も出ない: 配線、3.3 V、アドレス（0x3C / 0x3D）を確かめる。画面が無くても USB の応答は続くので、`ok` が返るなら
  I2C の側です。
- port が出ない・開けない（Linux）: ch32rv の udev の規則を入れ直す（`ch32rv doctor --emit-udev | sudo tee
  /etc/udev/rules.d/60-ch32rv.rules` の後、`sudo udevadm control --reload-rules && sudo udevadm trigger`、挿し直す）。
- 書き込みで RESET を求められる: 板のブートローダーが出荷時のもので、CMD `B` で留まらない。RESET を押したまま USB をつなげば書けます。自動で書くにはブートローダーを `image_softreboot` に更新します（上の 1）。

## メモ

- SerialSoftUSB の RAM を減らす設定を、スケッチの `build_opt.h` に置いています（受け皿 1 つずつ、待ち行列 32 バイト。
  速さは約 7 KB/s で、表示器には十分）。V003 の 2 KB の RAM に合わせたもので、既定の設定のままでは入りません。V006 など
  RAM に余裕のある石では、`build_opt.h` を消すと既定（約 15 KB/s）になります。設定の意味はライブラリの README の
  「RAM と速さ」にあります。
- 文字（`TinyGFXText`）とグラフ（帯）は、パネルの別の行を使います。帯で描くのはグラフの 3 行だけなので、RAM は 128 バイトで
  済みます。
