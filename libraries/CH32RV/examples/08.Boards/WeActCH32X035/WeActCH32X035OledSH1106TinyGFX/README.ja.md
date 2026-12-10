# WeActCH32X035OledSH1106TinyGFX

[English](README.md)

WeAct CH32X035 Core Board の PC18（SDA）/ PC19（SCL）に SH1106（128×64 の OLED、I2C）をつなぎ、[TinyGFX](https://github.com/tanakamasayuki/TinyGFX)
のライブラリで、文字とカウンタを内蔵の文字のフォントで、棒を図形で描きます。U8g2 で描く版は [WeActCH32X035OledSH1106](../../WeActCH32X035/WeActCH32X035OledSH1106/README.ja.md) です。

## 必要なものと配線

| SH1106 のモジュール | WeAct CH32X035 |
|---|---|
| VCC | 3.3 V |
| GND | GND |
| SDA | PC18 |
| SCL | PC19 |

多くのモジュールはプルアップ（4.7〜10 kΩ）を載せています。無ければ SDA と SCL に付けます。アドレスは 0x3C（モジュールの
ジャンパーを変えると 0x3D、スケッチの `TinyGFXBusI2C bus(Wire, 0x3C)`）です。

TinyGFX はコアに同梱していません。ライブラリマネージャで「TinyGFX」を入れます（この例の版は 1.0.0。sketch.yaml のプロファイルで
ビルドすると、この版が自動で入ります）。

## 書き込みと操作

この基板の I2C は、デバッグの端子 PC18 / PC19（か USB の端子 PC16 / PC17）にしか出ていません。スケッチは
`CH32RV.releaseDebugPins()` で PC18 / PC19 を普通の端子にするので、次のリセットまで WCH-Link や OEP の probe から接続できません。

- **最初の 1 回（手で入れる）:** [WeActCH32X035](../../WeActCH32X035/WeActCH32X035Basic/README.ja.md) と同じく、port に
  `ch32rv-bootloader://WAIT_FOR_BOOT` を選んで「書き込み」を押し、待ちに入ってから、DOWNLOAD キーを押したまま USB を
  つなぎます。
- **2 回目から（自動）:** スケッチは USB のデバイス（`SerialUSB`）を動かすので、port の一覧に出る `ch32rv-app://...` か、その
  USB のシリアルポートを選んで「書き込み」を押すだけで、DOWNLOAD キーなしで書けます。デバッグの端子は手放しているので、
  このスケッチが動いている間はプローブから書けません。
- **USB を動かさないスケッチを書いた後:** 次の書き込みは、また最初の手順（DOWNLOAD キー）になります。自動で書き続けるには、
  スケッチで `CH32RVUsbDevice` の USB（`SerialUSB.begin()` など）を動かしておきます。
- **期待する表示:** `Hello, SH1106!`、`WeAct CH32X035`、`uptime` と大きな字の経過秒（後ろに `S`）が出て、下の棒が 10 秒かけて伸びては、
  また始まります。

## API と処理の流れ

- **文字と描画を 1 つの画面に:** 文字は TinyGFX の文字のクラス（例 OledText・OledText16）で書きます。`TinyGFXText`（5x8、
  25 文字×8 行）と `TinyGFXText16`（7x14、1 行で 2 行分の高さ。`TINYGFX_TEXT16_FIRST` / `_LAST` で数字だけに絞る）です。
  フォントは内蔵で、1 文字ずつパネルへ直接送ります。棒は普通の TinyGFX の描画（`drawRect`・`fillRect`）で、パネルのバッファを
  通します。2 つはページ（8 ドットの行）で画面を分けます。文字は 0〜5 行目、棒は 6〜7 ページ（y 48〜63）です。`display()` は
  描いたページだけを送るので、文字は残ります。文字と図形を同じページに置かないでください（そのページを送ると、中の文字が
  消えます）。
- **ちらつかない:** 何も消しません。経過秒は桁が増えるだけで、増えた桁が前の数の後ろの `S` を上書きするので、同じ場所に
  書き直すだけで済みます。
- **描画用の画面全体のバッファ:** この石は RAM が 20 KB あるので、画面全体（1 KB）を `framebuffer` に持ちます。`setup()` で棒の
  枠を描いて `display()` を 1 回呼ぶと、バッファ全体が送られ、画面も消えます。そのあとで文字を書き、`loop()` では棒の中だけを
  描き直すので、`display()` が送るのは 6〜7 ページだけです。RAM 2 KB の石向けの、1 ページの帯で描く形は Wire の例
  [I2COledSH1106TinyGFX](../../../../../Wire/examples/I2COledSH1106TinyGFX/README.ja.md) です。

## 改造するときの注意

- `SerialUSB.begin()` を消さないでください。USB のデバイスを動かさずにデバッグの端子を手放すと、次の書き込みの手段が無くなり、
  DOWNLOAD キーでしか書き直せません。
- SSD1306 のモジュールは `TinyGFX/panels/SSD1306_128x64.h` と `TinyGFXPanelSSD1306_128x64` にします（`TINYGFX_PANEL` は自動で変わります）。
- ほかのフォントや大きさの文字は、[LGFX Font Tool](https://github.com/tanakamasayuki/LGFXFontToolJs) で作ったフォントを TinyGFX の
  普通の描画で使います（TinyGFX の docs/FONTS.ja.md）。

## 関連資料

- [スケッチ](WeActCH32X035OledSH1106TinyGFX.ino)
- [WeActCH32X035OledSH1106](../../WeActCH32X035/WeActCH32X035OledSH1106/README.ja.md)：U8g2 で描く版
- [WeActCH32X035](../../WeActCH32X035/WeActCH32X035Basic/README.ja.md)：この基板の小さい出発点と端子の対応
- [デバッグの端子を使う（`releaseDebugPins()`）](../../../../README.ja.md)
