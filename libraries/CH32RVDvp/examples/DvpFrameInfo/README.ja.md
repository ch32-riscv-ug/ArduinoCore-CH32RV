# DvpFrameInfo

[English](README.md)

DVP につないだカメラのセンサーからのフレームです。8 本のデータ線で RGB565 の 160 x 60 画素（1 行 320 PCLK）。1 秒ごとに 1 フレームを取り、そろって来たか・行数・チェックサム・最初の行の先頭 16 バイトを表示します。

## 必要なもの

- DVP の端子が出ている CH32V307 / V317・V407 / V467・CH32H41x のボード
- パラレル出力のカメラのセンサー（OV7670 など）。クロックを与え、160 x 60 の RGB565 に設定するのは別のコードです（XCLK と SCCB / I2C でのレジスタ設定はこのスケッチにありません）

## 配線

| センサー | ボード |
|---|---|
| PCLK・HREF（HSYNC）・VSYNC | DVP の PCLK・HSYNC・VSYNC の端子 |
| D0〜D7 | DVP の D0〜D7 の端子 |
| GND | GND |

端子は variant の `CH32RV_DVP_PADS` のうち、前の信号が使っていない各信号の最初のものです。ほかを使うときは `begin()` の前に `dvp.setPins()` を呼びます。V307 / V317 / V407 / V467 では D0 / D1 が `Serial` の PA9 / PA10 です。USART1 の端子のメニューで `Serial` を移すか、ほかの端子を名指してください。

## 手順と期待する結果

`320 x 60, 320 bytes a row` と表示し、1 秒ごとに `ok rows 60 sum ...` と 16 バイトを出します。sum は画像で変わります。

## うまくいかないとき

- `begin() failed`: このボードに DVP が無いか、端子が DVP のものではありません。
- `-- rows 0`: 1 秒の間に VSYNC が来ていません（センサーが動いていない、つながっていない）。
- `--` でほかの行数: センサーのフレームが 320 PCLK x 60 行でないか、HSYNC / VSYNC の極性が逆です（`begin()` の前に `dvp.setPolarity()`）。

## 実行前の準備

出力はハードウェア `Serial` の 115200 baud・8N1 です。生成された `sketch.yaml` にビルド profile があります。[ビルド規則](../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../docs/guide/upload-routes.ja.md)も参照してください。
