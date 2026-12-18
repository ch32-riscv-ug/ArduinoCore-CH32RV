# SpiDisplayTinyGFX

[English](README.md)

ST7789（240×240、16 bit カラー）の表示器に、[TinyGFX](https://github.com/tanakamasayuki/TinyGFX) のライブラリで文字・
経過秒・色の帯を描きます。1 秒ごとに数と帯を描き直し、かかった時間を `Serial` に出します。表示のライブラリを使わずに
DMA で送る例は [SpiAsyncDisplay](../SpiAsyncDisplay/README.ja.md) です。

## 配線と準備

[SpiAsyncDisplay](../SpiAsyncDisplay/README.ja.md) と同じです。表示器の SCK・MOSI を SPI1 の既定の端子に、CS を `PA4`、
DC を `PA3`、RST を `PA2` につなぎ、電源と GND を共通にします（MISO は使いません）。端子はスケッチの先頭の定数で
変えられます。表示器の電圧（多くは 3.3 V）と、バックライトのつなぎ方は、その基板の資料で確かめてください。

TinyGFX はコアに同梱していません。ライブラリマネージャで「TinyGFX」を入れます（この例の版は 1.0.0。sketch.yaml のプロファイルで
ビルドすると、この版が自動で入ります）。

## 期待する結果

上に `CH32RV + TINYGFX`、その下に `UPTIME` と大きな経過秒、下に 8 色の帯が出ます。帯は 1 秒ごとに 1 つずつ動きます。
`Serial`（115200 baud・8N1）に、1 回の描き直しにかかった時間（`draw us:`）が出ます。

## API と処理の流れ

- **バス:** SPI はスケッチのものです。`SPI.begin()` をスケッチが呼び、TinyGFX は DC・CS・RST だけを動かします。
  同じ SPI に SD カードなどを並べても、互いに `beginTransaction()` / `endTransaction()` で分け合えます。
- **フレームバッファなし:** 表示器へ直接描くので、RAM はわずかです（V203 で flash 8.1 KB・RAM 376 B）。`startWrite()` /
  `endWrite()` で囲んだ間は CS が LOW のままで、図形ごとのトランザクションの出入りを省きます。
- **書き換え:** 経過秒は背景色付きの文字で上書きし、右に残った前の数を黒で塗るので、消してから描くちらつきがありません。
- **フォント:** TinyGFX 自体はフォントを持ちません。`font_silkscreen8.h` は、Google Fonts の Silkscreen（SIL Open Font License 1.1）
  を [LGFX Font Tool](https://github.com/tanakamasayuki/LGFXFontToolJs) で CellFont にしたもので、`setTextSize()` で拡大して
  描きます。作り直すときのコマンドはファイルの頭にあります。ライセンスの注記は消さずに残してください。

## 改造するときの注意

- 色が反転して見えたら `lcd.begin()` の後に `panel.invertDisplay(false)`、赤と青が入れ替わるなら `lcd.begin()` の前に
  `panel.setRgbOrder(true)` を足します（スケッチにコメントで置いてあります）。
- 別の大きさの ST7789 は `TinyGFX/panels/` の別のパネル（`ST7789_240x320.h`、`ST7789_135x240.h` など）にします。
- 24 MHz を頼んでも、SPI の分周で実際の速さは下がることがあります（[SPI](../../README.ja.md)の「知っておくとよいこと」）。

## 実行前の準備

ボードと正確な Part Number を選び、スケッチの端子を回路図と照合します。生成された `sketch.yaml` にビルド profile があります。
ビルド成功は配線や実機動作の確認とは別です。[ビルド規則](../../../../docs/dev/examples-build-rules.ja.md)と
[書き込み経路](../../../../docs/guide/upload-routes.ja.md)も参照してください。

## 関連資料

- [スケッチ](SpiDisplayTinyGFX.ino)
- [SpiAsyncDisplay](../SpiAsyncDisplay/README.ja.md)：表示のライブラリを使わず、DMA で送る間に描く版
- [ライブラリの API](../../README.ja.md)
