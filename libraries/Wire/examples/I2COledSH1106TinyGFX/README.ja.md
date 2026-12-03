# I2COledSH1106TinyGFX

[English](README.md)

SH1106（128×64 の OLED、I2C）に、[TinyGFX](https://github.com/tanakamasayuki/TinyGFX) のライブラリで文字・カウンタ・棒を描きます。
フォントと図形が使え、RAM 2 KB の石にも入ります。同じ絵を U8g2 で描く版は [I2COledSH1106U8g2](../I2COledSH1106U8g2/README.ja.md)、
表示のライブラリを使わない版は [I2COledSH1106](../I2COledSH1106/README.ja.md) です。

## 必要なものと配線

SH1106 の I2C のモジュールを、VCC を 3.3 V、GND、SDA と SCL をスケッチの端子へつなぎます（プルアップとアドレスは
[I2COledSH1106](../I2COledSH1106/README.ja.md) と同じ）。

TinyGFX はコアに同梱していません。ライブラリマネージャで「TinyGFX」を入れます。この例の sketch.yaml には、確かめた版（0.4.0）を
書いてあるので、プロファイルでビルドすると、その版が自動で入ります。

## 操作と期待する結果

`HELLO, SH1106!`、`CH32RV + TINYGFX`、`UPTIME <seconds> S` が出て、下の棒が 10 秒かけて満ちてはまた始まります（フォントの
Silkscreen は、どの文字も大文字の形で描きます）。

## API と処理の流れ

- **バスはスケッチのもの**: TinyGFX は `Wire.begin()` を呼びません。スケッチが `Wire.setPins()` と `Wire.begin()` で開いてから
  `lcd.begin()` を呼びます。
- **1 ページの帯で描く**: パネルに 128 バイト（1 ページ = 128 × 8 ドット）のバッファを渡し、`panel.render(lcd, scene)` が
  ページごとに「消す → `scene()` で描く → 送る」をくり返します。`scene()` は画面全体の座標で描き、ページの外に描いた分は
  捨てられます。V003（RAM 2 KB）で flash 約 7.9 KB・RAM 392 B です（U8g2 版は 13.2 KB・464 B）。
- **フォント**: TinyGFX 自体はフォントを持ちません。`font_silkscreen8.h` は、Google Fonts の Silkscreen（SIL Open Font
  License 1.1）を [LGFX Font Tool](https://github.com/tanakamasayuki/LGFXFontToolJs) で CellFont にしたものです。作り直すときの
  コマンドはファイルの頭にあります（`npx lgfx-font-tool@3.0.0 build --google Silkscreen --em 8 ...`）。ファイルの頭のライセンスの
  注記は、消さずに残してください。
- **数を出す**: `TinyGFXPrint` は Print を継いでいるので、`lcd.print(seconds)` のように数をそのまま出せます。

## 改造するときの注意

- RAM に余裕がある石では、バッファを画面全体（`TinyGFXPanelSH1106_128x64::kBufferBytes`、1 KB）にすると、`render()` の代わりに
  描いてから `panel.display()` で変わったページだけを送れます。
- SSD1306 のモジュールは `TinyGFX/panels/SSD1306_128x64.h` と `TinyGFXPanelSSD1306_128x64` にします。
- ほかのフォントは LGFX Font Tool で作れます（`--google <family> --em <px>` など）。大きいフォントほど flash を使います。
- **WeAct CH32X035（F8U6）**で PC18 / PC19 を使うときは、コメントの端子に切り替えて `USE_DEBUG_PADS` を 1 にします（USB の
  デバイスを動かすので、次の書き込みも USB でできます）。

## 関連資料

- [スケッチ](I2COledSH1106TinyGFX.ino)
- [I2COledSH1106U8g2](../I2COledSH1106U8g2/README.ja.md)：U8g2 で描く版
- [I2COledSH1106](../I2COledSH1106/README.ja.md)：表示のライブラリを使わない版
- [I2CScanner](../I2CScanner/README.ja.md)：モジュールのアドレスを調べる
- [ライブラリの API](../../README.ja.md)
