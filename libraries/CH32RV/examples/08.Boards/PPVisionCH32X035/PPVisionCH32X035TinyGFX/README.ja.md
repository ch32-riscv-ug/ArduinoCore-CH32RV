# PPVisionCH32X035TinyGFX

[English](README.md)

[ppvision/CH32X035](https://github.com/ppvision/CH32X035) の基板（CH32X035G8U6、0.96 インチ 160×80 の ST7735 の液晶、
ボタン 2 つ、LED 4 つ）で、液晶を [TinyGFX](https://github.com/tanakamasayuki/TinyGFX) のライブラリで描きます。ボタンを
押した回数を数えて表示し、LED を順に光らせます。Adafruit のライブラリで描く版は [PPVisionCH32X035](../../PPVisionCH32X035/PPVisionCH32X035Basic/README.ja.md)
です（端子の表と出どころもそちら）。

## 端子と準備

端子は [PPVisionCH32X035](../../PPVisionCH32X035/PPVisionCH32X035Basic/README.ja.md) と同じです：液晶は SPI1（SCK PA5 / MOSI PA7）、CS PB4 / DC PB1 /
RST PB0、ボタン UP / DOWN は PB8 / PB6、LED は PA0、PA1、PC0、PC3。

液晶は 160×80 の「plugin」のパネル（オフセット 26 / 1、BGR、反転）で、TinyGFX の `TinyGFX/panels/ST7735_80x160.h` が同じ設定です。

TinyGFX はコアに同梱していません。ライブラリマネージャで「TinyGFX」を入れます（この例の版は 0.4.0。sketch.yaml のプロファイルで
ビルドすると、この版が自動で入ります）。

## 書き込みと操作

- **ボードメニュー:** CH32X035、Part Number は CH32X035G8U6。
- **書き込み:** [PPVisionCH32X035](../../PPVisionCH32X035/PPVisionCH32X035Basic/README.ja.md) と同じです（最初は BOOT キーで USB のブートローダーへ。
  スケッチが `SerialUSB` を動かすので、次からはキーなしで書けます。読み出し保護の外し方もそちら）。
- **期待する表示:** 上に `CH32X035 + TINYGFX`、中央に数、右に UP / DOWN の枠が出て、ボタンを押している間は枠が塗られます。
  UP で 1 増え、DOWN で 1 減り、変わるたびに USB のシリアルポートへ出します。4 つの LED が 200 ms ごとに順に光ります。

## API と処理の流れ

- **バス:** SPI はスケッチのものです。`SPI.begin()` をスケッチが呼び、TinyGFX は DC と CS だけを動かします。
- **書き換え:** フレームバッファを持たず、液晶へ直接描きます。数は背景色付きの文字で上書きし、右に残った前の数を黒で塗るので、
  消してから描くちらつきがありません（フォントは文字ごとに幅が違うので、前の数が長いと右に残ります）。
- **フォント:** TinyGFX 自体はフォントを持ちません。`font_silkscreen8.h` は、Google Fonts の Silkscreen（SIL Open Font License 1.1）
  を [LGFX Font Tool](https://github.com/tanakamasayuki/LGFXFontToolJs) で CellFont にしたもので、`setTextSize(3)` で 3 倍に
  拡大して数を描きます。作り直すときのコマンドはファイルの頭にあります。ライセンスの注記は消さずに残してください。
- **大きさ:** flash 20.0 KB・RAM 2.8 KB（USB のデバイスを含む）。

## 改造するときの注意

- 向きは `lcd.setRotation(1)` で、Adafruit 版の `setRotation(3)` と同じ向きです。3 で上下が逆、0 / 2 は縦（80×160）です。
- 別のパネルで色が反転して見えたら `lcd.begin()` の後に `panel.invertDisplay(false)` を、赤と青が入れ替わるなら
  `lcd.setRotation()` の前に `panel.setRgbOrder(false)` を足します（色の順は向きを決めるときに送られます）。絵が数ドットずれるなら `TinyGFX/panels/ST7735_80x160_Offset24.h` と
  `TinyGFXPanelST7735_80x160_Offset24` にします。

## 関連資料

- [スケッチ](PPVisionCH32X035TinyGFX.ino)
- [PPVisionCH32X035](../../PPVisionCH32X035/PPVisionCH32X035Basic/README.ja.md)：Adafruit のライブラリで描く版、端子の出どころ
- [ppvision/CH32X035](https://github.com/ppvision/CH32X035)：基板のソースと写真
