# WeActCH32X035OledSH1106TinyGFX

[English](README.md)

WeAct CH32X035 Core Board の PC18（SDA）/ PC19（SCL）に SH1106（128×64 の OLED、I2C）をつなぎ、[TinyGFX](https://github.com/tanakamasayuki/TinyGFX)
のライブラリで文字・カウンタ・棒を描きます。U8g2 で描く版は [WeActCH32X035OledSH1106](../../WeActCH32X035/WeActCH32X035OledSH1106/README.ja.md) です。

## 必要なものと配線

| SH1106 のモジュール | WeAct CH32X035 |
|---|---|
| VCC | 3.3 V |
| GND | GND |
| SDA | PC18 |
| SCL | PC19 |

多くのモジュールはプルアップ（4.7〜10 kΩ）を載せています。無ければ SDA と SCL に付けます。アドレスは 0x3C（モジュールの
ジャンパーを変えると 0x3D、スケッチの `TinyGFXBusI2C bus(Wire, 0x3C)`）です。

TinyGFX はコアに同梱していません。ライブラリマネージャで「TinyGFX」を入れます（この例の版は 0.4.0。sketch.yaml のプロファイルで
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
- **期待する表示:** `HELLO, SH1106!`、`WEACT CH32X035`、`UPTIME <seconds> S` が出て、下の棒が 10 秒かけて伸びては、また始まります
  （フォントの Silkscreen は、どの文字も大文字の形で描きます）。

## API と処理の流れ

- **画面全体のバッファ:** この石は RAM が 20 KB あるので、画面全体（1 KB）を `framebuffer` に持ちます。`setup()` で変わらない文字と
  枠を描いて送り、`loop()` では変わる所（経過秒と棒）だけを描き直して `panel.display()` を呼びます。`display()` は、描いて
  変わったページだけを送ります。RAM 2 KB の石向けの、1 ページの帯で描く形は Wire の例
  [I2COledSH1106TinyGFX](../../../../../Wire/examples/I2COledSH1106TinyGFX/README.ja.md) です。
- **フォント:** TinyGFX 自体はフォントを持ちません。`font_silkscreen8.h` は、Google Fonts の Silkscreen（SIL Open Font License 1.1）
  を [LGFX Font Tool](https://github.com/tanakamasayuki/LGFXFontToolJs) で CellFont にしたもので、作り直すときのコマンドはファイルの頭に
  あります。ライセンスの注記は消さずに残してください。

## 改造するときの注意

- `SerialUSB.begin()` を消さないでください。USB のデバイスを動かさずにデバッグの端子を手放すと、次の書き込みの手段が無くなり、
  DOWNLOAD キーでしか書き直せません。
- SSD1306 のモジュールは `TinyGFX/panels/SSD1306_128x64.h` と `TinyGFXPanelSSD1306_128x64` にします。

## 関連資料

- [スケッチ](WeActCH32X035OledSH1106TinyGFX.ino)
- [WeActCH32X035OledSH1106](../../WeActCH32X035/WeActCH32X035OledSH1106/README.ja.md)：U8g2 で描く版
- [WeActCH32X035](../../WeActCH32X035/WeActCH32X035Basic/README.ja.md)：この基板の小さい出発点と端子の対応
- [デバッグの端子を使う（`releaseDebugPins()`）](../../../../README.ja.md)
