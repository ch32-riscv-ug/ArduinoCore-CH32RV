# I2COledSH1106TinyGFX

[English](README.md)

SH1106（128×64 の OLED、I2C）に、[TinyGFX](https://github.com/tanakamasayuki/TinyGFX) のライブラリで、文字とカウンタを内蔵の文字の
フォントで、棒を図形で描きます。RAM 2 KB の石にも入ります。U8g2 で描く版は [I2COledSH1106U8g2](../I2COledSH1106U8g2/README.ja.md)、
表示のライブラリを使わない版は [I2COledSH1106](../I2COledSH1106/README.ja.md) です。

## 必要なものと配線

SH1106 の I2C のモジュールを、VCC を 3.3 V、GND、SDA と SCL をスケッチの端子へつなぎます（プルアップとアドレスは
[I2COledSH1106](../I2COledSH1106/README.ja.md) と同じ）。

TinyGFX はコアに同梱していません。ライブラリマネージャで「TinyGFX」を入れます。この例の sketch.yaml には、この例の版（1.0.0）を
書いてあるので、プロファイルでビルドすると、その版が自動で入ります。

## 操作と期待する結果

`Hello, SH1106!`、`CH32RV + TinyGFX`、`uptime` と大きな字の経過秒（後ろに `S`）が出て、下の棒が 10 秒かけて満ちてはまた始まります。

## API と処理の流れ

- **バスはスケッチのもの**: TinyGFX は `Wire.begin()` を呼びません。スケッチが `Wire.setPins()` と `Wire.begin()` で開いてから
  `lcd.begin()` を呼び、`text.clear()` で画面全体を消します。
- **文字と描画を 1 つの画面に:** 文字は TinyGFX の文字のクラス（例 OledText・OledText16）で書きます。`TinyGFXText`（5x8、
  25 文字×8 行）と `TinyGFXText16`（7x14、1 行で 2 行分の高さ。`TINYGFX_TEXT16_FIRST` / `_LAST` で数字だけに絞る）です。
  フォントは内蔵で、1 文字ずつパネルへ直接送ります。棒は普通の TinyGFX の描画（`drawRect`・`fillRect`）で、パネルのバッファを
  通します。2 つはページ（8 ドットの行）で画面を分けます。文字は 0〜5 行目、棒は 6〜7 ページ（y 48〜63）です。`display()` は
  描いたページだけを送るので、文字は残ります。文字と図形を同じページに置かないでください（そのページを送ると、中の文字が
  消えます）。
- **ちらつかない:** 何も消しません。経過秒は桁が増えるだけで、増えた桁が前の数の後ろの `S` を上書きするので、同じ場所に
  書き直すだけで済みます。
- **棒は 1 ページずつ**: パネルに 128 バイト（1 ページ = 128 × 8 ドット）のバッファを渡します。
  `panel.render(lcd, draw, 6, 2)`（TinyGFX 1.0.0）が、6 と 7 のページごとに、バッファを消して `draw` で棒を描き、送ります。
  ほかのページは送りません。バッファは 1 ページ専用で、ほかのバッファでは何もせず false を返します。`draw` はラムダで渡します
  （関数名をそのまま渡すより小さくなります）。V003（RAM 2 KB）で
  flash 約 7.2 KB・RAM 388 B です（U8g2 版は 13.2 KB・464 B）。
- **数を出す**: 文字のクラスは Print を継いでいるので、`big.print(seconds)` のように数をそのまま出せます。

## 改造するときの注意

- RAM に余裕がある石では、バッファを画面全体（`TinyGFXPanelSH1106_128x64::kBufferBytes`、1 KB）にすると帯は要りません。
  描いてから `panel.display()` で変わったページだけを送れます（CH32RV の例
  [WeActCH32X035OledSH1106TinyGFX](../../../CH32RV/examples/08.Boards/WeActCH32X035/WeActCH32X035OledSH1106TinyGFX/README.ja.md)）。
- SSD1306 のモジュールは `TinyGFX/panels/SSD1306_128x64.h` と `TinyGFXPanelSSD1306_128x64` にします（`TINYGFX_PANEL` は自動で変わります）。
- ほかのフォントや大きさの文字は、[LGFX Font Tool](https://github.com/tanakamasayuki/LGFXFontToolJs) で作ったフォントを TinyGFX の
  普通の描画で使います（TinyGFX の docs/FONTS.ja.md）。大きいフォントほど flash を使います。
- **WeAct CH32X035（F8U6）**で PC18 / PC19 を使うときは、コメントの端子に切り替えて `USE_DEBUG_PADS` を 1 にします（USB の
  デバイスを動かすので、次の書き込みも USB でできます）。

## 関連資料

- [スケッチ](I2COledSH1106TinyGFX.ino)
- [I2COledSH1106U8g2](../I2COledSH1106U8g2/README.ja.md)：U8g2 で描く版
- [I2COledSH1106](../I2COledSH1106/README.ja.md)：表示のライブラリを使わない版
- [I2CScanner](../I2CScanner/README.ja.md)：モジュールのアドレスを調べる
- [ライブラリの API](../../README.ja.md)
