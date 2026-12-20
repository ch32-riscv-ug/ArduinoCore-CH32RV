# CH32RVDvp

[English](README.md)

CH32V307 / V317・V407 / V467・CH32H41x のデジタルビデオポート（DVP）です。カメラのセンサーのフレームを PCLK で取り込み、HSYNC と VSYNC で区切って、DVP 自身の DMA で RAM に書きます。受信側だけで、センサーのクロックとレジスタの設定（SCCB / I2C）はスケッチが行います。Arduino・arduino-esp32 に対応するものはありません（arduino-esp32 のカメラは別のコンポーネント esp32-camera です）。

```cpp
#include <CH32RVDvp.h>

CH32RVDvp dvp;
alignas(32) static uint8_t frame[320 * 60];       // dvp.frameBytes()

void setup() {
  dvp.begin(160 * 2, 60);                          // 1 行の PCLK の数（8 本で RGB565 は 1 画素 2）、行数
}

void loop() {
  if (dvp.captureFrame(frame)) {                   // 次の 1 フレーム全体
    // frame[row * dvp.rowStride() + column]
  }
}
```

| 関数 | 意味 |
|---|---|
| `setPins(pclk, hsync, vsync, data, count)` | `begin()` の前に: 端子。`data` は D0 から `count`（8・10・12）個の配列。その信号の端子でないもの、同じ端子を 2 度名指したときは false |
| `setPolarity(hsyncHigh, vsyncHigh, pclkRising)` | `begin()` の前に: データを示す HSYNC / VSYNC のレベルと、取り込む PCLK のエッジ（既定は HSYNC High・VSYNC High・立ち上がり） |
| `begin(width, height, bits = 8)` | `width` は 1 行のデータの PCLK の数、`height` は行数、`bits` はデータ線の本数（8・10・12）。それ以外の値や DVP の無い系列では false |
| `rowStride()` / `frameBytes()` | ある行の先頭から次の行の先頭までのバイト数／1 フレームに要るバッファ |
| `captureFrame(buf, timeoutMs = 1000)` | 次の 1 フレーム全体を `buf` に。時間切れや受信側がデータを失った（FIFO があふれた）ときは false |
| `captureAsync(buf)` / `busy()` | 待たない版。フレームが入るまで `busy()` が true |
| `onFrame(callback)` | フレームが入ると DVP の割り込みから `callback(bool ok)`（ok が false ならそろっていない） |
| `rowsReceived()` | 直前のフレームでバッファに入った行数 |
| `end()` | DVP を止める |

- バッファは 32 バイト境界で `frameBytes()` の長さです。各行は前の行から `rowStride()` バイト後に始まります（1 行のバイト数を 32 に切り上げたもの。DMA は 32 バイト単位で書きます）。データ線が 10・12 本のときは 1 サンプル 16 ビットです。
- 取り込みは次の VSYNC から 1 フレームです（DVP のスナップショットモード）。次のフレームはもう一度 `captureFrame()` を呼びます。
- 端子: `setPins()` が無いときは、各信号が variant の `CH32RV_DVP_PADS` のうち前の信号が使っていない最初の端子を使います。コンソールやデバッグの端子に当たることがあります（V307 / V317 / V407 / V467 は D0 / D1 が `Serial` の PA9 / PA10、H41x は D6 / D7 が SWD の PB8 / PB9）。ボードにほかの端子があれば `setPins()` で名指してください。V307 / V317 / V407 / V467 では全部の端子が 1 つの経路にそろっている必要があります（どれかは variant の表にあります）。
- 対象外: JPEG モード、切り出し（DVP の窓のレジスタ）、2 つのフレームバッファへの連続の取り込み。

## 例

- [DvpFrameInfo](examples/DvpFrameInfo/README.ja.md): 1 秒に 1 フレーム。そろって来たか、チェックサム、先頭のバイト。
