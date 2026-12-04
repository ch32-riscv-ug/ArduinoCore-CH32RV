# CH32RVLogicOutput

[English](README.md)

GPIO のポート 1 つの端子に、DMA でパターンを出すライブラリです。タイマーの周期で 1 サンプルずつ、ポートのセット / リセットの
レジスター（BSHR）に書きます。[CH32RVLogicCapture](../CH32RVLogicCapture/README.ja.md)（取り込み）の出す側で、同じタイマーと
DMA のチャネルを使います（同時にはどちらか 1 つ）。全系列で使えます。

```cpp
#include <CH32RVLogicOutput.h>

CH32RVLogicOutput out;
static uint32_t buf[64];
out.begin(CH32RVLogicPort::C, 100000, 0x00FF);   // ポート、1 秒あたりのサンプル数、動かす端子（bit n = PCn）
for (int i = 0; i < 64; i++) buf[i] = out.sample(i);
out.play(buf, 64);                     // 1 回だけ。busy() / wait()
out.startContinuous(buf, 64);          // ぐるぐる回す。出ていった半分を writeBuffer() で詰め直す
uint32_t rate = out.playBurst(buf, 64);   // 1 回だけ、DMA の最速で
```

## API

| 関数 | 内容 |
|---|---|
| `begin(port, sampleRate, pins)` / `end()` | `pins`（bit n = Pxn）をプッシュプルの出力にし、タイマーと DMA のチャネルを取る。速さは `maxRate()`（F_CPU ÷ 11）までで、タイマーが出せる値に丸める（`sampleRate()`）。ポートや端子が無い、タイマー・チャネル・その割り込みをほかが持っているときは false |
| `sample(value)` | 値（bit n = Pxn）を出す語。`pins` の外のビットは無視する |
| `play(samples, count)` / `busy()` / `wait()` | 1 回だけ、タイマーの周期で出す（1〜65535 サンプル）。すぐ戻る。端子は最後のサンプルのまま |
| `startContinuous(buffer, count)` / `writeBuffer()` | ぐるぐる回す（偶数、2〜65534）。`writeBuffer()` は出ていったばかりの半分（count / 2 語）を渡す。DMA が戻ってくる前に詰め直す。無ければ nullptr |
| `underruns()` / `halvesSent()` | 詰める前にまた出た半分の数（古いサンプルがもう一度出た）、出た半分の数 |
| `playBurst(samples, count)` | タイマーなしで、DMA の最速で 1 回出す。その間は割り込みを止める。出せた速さ（サンプル / 秒）を返す。0 は失敗 |
| `stop()` / `timer()` | 止める（端子はそのとき出ていた値のまま）、使うタイマーの番号 |

- サンプルは BSHR の語なので、`begin()` で渡した端子だけが動きます。同じポートのほかの出力・入力のプルアップやプルダウン・
  周辺の端子は変わりません（ポートの出力レジスターに丸ごと書く形と違うところ）。1 サンプル 4 バイトです。
- タイマーと DMA のチャネルは CH32RVLogicCapture と同じです（コアの `internal/ch32rv_logic_dma.h`）。

| 系列 | タイマー | DMA |
|---|---|---|
| CH32H415〜H417 | TIM6 | DMA2 チャネル 8(DMAMUX の要求 122) |
| CH32V303 / V305 / V307 / V317、V407 / V467 | TIM6 | DMA2 チャネル 3 |
| CH32V103、V203 / V208、V205、L103 / M103、X305 / X315 | TIM4 | DMA1 チャネル 7 |
| CH32V002〜V007、M007、V003、X033 / X035 | TIM2 | DMA1 チャネル 2 |
| CH32M030 | TIM3 | DMA1 チャネル 3 |

- タイマーはコアのタイマー管理（`CH32RVTimer.h`）を通して借ります。TIM2 で PWM や `tone()` も動かす小さな系列では、それらが
  TIM2 を使っている間は `begin()` が失敗します。
- チャネルの割り込みは実行時に付けます（`ch32rv_irq_attach()`）。CH32RVLogicCapture をリンクしたスケッチでは、そちらが同じ割り込みを
  持つので `begin()` が失敗します。
- バッファーは RAM（グローバル変数や static）に置いてください。

## 速さ（ベンチの試験 logicout、2026-12-04）

DMA が実際に送った数（半分の数から）を 200 ms 数えた値です。

| 台 | 上限（`maxRate()`） | 実際 | `playBurst()` |
|---|---|---|---|
| CH32V003F4P6（48 MHz） | 4.36 MS/s | 4.34 MS/s | 約 5.3 MS/s |
| CH32V006K8U6 | 4.36 MS/s | 4.35 MS/s | 約 4.9 MS/s |
| CH32X035C8T6 | 4.36 MS/s | 4.36 MS/s | 約 4.9 MS/s |
| CH32V203C8T6 | 9.0 MS/s | 8.98 MS/s | 約 12.8 MS/s |
| CH32H417 | 9.09 MS/s | 9.09 MS/s | 約 12.8 MS/s |

`playBurst()` の値は 64 サンプルを `micros()` で測った粗い値です。速く詰め直すときは CPU の時間が足りるかも見てください
（V003 で 10 kS/s・半分 32 サンプルなら、詰め直しが遅れたことは 0 回）。

## 試験

`tests/instrumented/logicout`: ポートの 4 本に 10 kS/s のカウンターを出し、プローブが取り込んで WireSkein が各線の周波数（10000 ÷
2^(k+1) Hz）とデューティを判定します。ぐるぐる回す形、半分を詰め直す形、止めた後（Low）。上の速さもここで数えます。

## 例

| 例 | 内容 |
|---|---|
| [LogicOutputCounter](examples/LogicOutputCounter/README.ja.md) | PC0〜PC3 に 4 ビットのカウンターを出し、出ていった半分を詰め直す |
