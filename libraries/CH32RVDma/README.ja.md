# CH32RVDma

[English](README.md)

DMA のチャネルで、メモリからメモリへの写し（copy）と塗りつぶし（fill）をします。終わるまで待つ形と、裏で動かして
CPU はほかの仕事を続け、終わったらコールバックを呼ぶ形があります。また、周辺の要求（タイマーの更新、USART の受信など）
ごとに、そのレジスタと RAM のバッファの間を 1 回だけ、または回り続けて動かします。全系列で使えます。

```cpp
#include <CH32RVDma.h>
CH32RVDma dma;
dma.begin();                          // 空いているチャネルを 1 つ取る
dma.copy(dst, src, n);                // 写し終わるまで待つ
dma.onDone(done);                     // 裏の仕事が終わるたびに done()（チャネルの割り込みの中）
dma.copyAsync(dst, src, n);           // すぐ戻る。busy() / wait()
dma.fill(dst, 0, n);                  // n バイトを 1 つの値で
```

## API

| 関数 | 内容 |
|---|---|
| `begin()` / `end()` / `isAttached()` | チャネルを取る・返す。取れるのは、ほかが持っていない（`ch32rv_dma_claim()`）うえに、割り込みのハンドラーがリンクされていないチャネル。最後のチャネルから探す（先頭のチャネルは周辺の決まった要求: Serial の DMA バッファ、CH32RVAdcStream、SD_MMC）。無ければ false |
| `dma()` / `channel()` | 取った DMA とチャネルの番号（取る前は 0） |
| `copy(dst, src, bytes)` / `fill(dst, value, bytes)` | 終わるまで待つ。`begin()` の前、仕事の途中、0 バイトは false で何もしない |
| `copyAsync(dst, src, bytes)` / `fillAsync(dst, value, bytes)` | 始めてすぐ戻る。その間 CPU は自由 |
| `onDone(cb)` | 裏の仕事が終わったら、チャネルの割り込みの中で `cb()`。関数か、小さくキャプチャするラムダ（`[&buf]` など。CH32RVCallback）。`nullptr` で無し。待つ形（`copy()` / `fill()`）では呼ばない |
| `busy()` / `wait()` / `abort()` | 動いているか、終わるまで待つ（割り込みを止めた中からでも進める）、止める（動かした分はそのまま） |

### 周辺の要求で動かす

```cpp
static uint16_t ring[64];
dma.beginRequest(CH32RV_TIM2_DMA_UP);           // TIM2 の更新の要求が届くチャネル
CH32RV_REG16(tim2 + 0x0C) |= 1 << 8;            // UDE: 更新ごとにタイマーが要求する（スケッチが立てる）
dma.onHalf(firstHalfFull);                      // ring[0..31] が埋まった
dma.onDone(secondHalfFull);                     // ring[32..63]。続けて ring[0] から
dma.startCircular(ring, &CH32RV_REG16(other + 0x24), 64, 2);   // 要求ごとに半語 1 つ
```

| 関数 | 内容 |
|---|---|
| `beginRequest(line)` | 要求が届くチャネルを取る。line はバリアントが名前を付けた線 `CH32RV_<周辺>_DMA_<要求>`（`CH32RV_TIM2_DMA_UP`、`CH32RV_SPI1_DMA_RX`、`CH32RV_SERIAL1_DMA_TX`、CH32V006 / V007 / M007 の TIM3 の比較 3・4 は `CH32RV_TIM3_DMA_CC3` / `_CC4` など。CH32H41x では DMAMUX でチャネルに要求をつなぐ）。そのチャネルをほかが持っている、または割り込みのハンドラーがリンクされていれば false |
| `startCircular(dst, src, count, width)` / `startOnce(...)` | `width` バイト（1・2・4）を `count` 個（1〜65535）、周辺が要求するたびに 1 つ動かす。`abort()` までバッファを回り続けるか、1 回だけ通る。向きはアドレスで決まり、周辺の空間（`0x40000000` から）にある方が周辺の側。`beginRequest()` の前、転送の途中、引数の誤りは false |
| `onHalf(cb)` / `onDone(cb)` | 転送がバッファの中ほど／終わりに来るたびに、チャネルの割り込みの中で `cb()` |
| `halvesFilled()` | 始めてから埋めた（または空けた）半分の数。読む側はまだ見ていない半分を取る |

- 周辺が要求するのは、周辺自身の DMA の許可を立ててからです（タイマーの UDE や CCxDE、USART の DMAR / DMAT、SPI の
  RXDMAEN / TXDMAEN）。立てるのも戻すのもスケッチです。
- `beginRequest()` のチャネルでは `copy()` / `fill()` は断ります。`wait()` は `startOnce()` の終わりまで待ち、
  `startCircular()` ではすぐ戻ります。
- タイマーの DMA バーストは、DMAADR への `startOnce()` です。DMACFGR（DBA に最初のレジスタ、DBL に数）を立てると、
  更新ごとにその数のレジスタを続けて書きます。3 つ組の表から CH1CVR〜CH3CVR へ、PWM の 3 つのデューティを一度に。
- 要求から数サイクルで動きます。10 kHz の更新で自走するタイマーの値を写すと、刻みは毎回同じです（V203・X035・H417・V006）。

### 注意

- アドレス 2 つと長さがどれも 4 の倍数なら語（32 bit）、2 の倍数なら半語、それ以外はバイトで動かします。
- 長い転送は 65535 単位（CNTR の 16 bit）ずつに分け、次の分を割り込みから始めます。
- 速さ: CPU の `memcpy()` の方が速い石があります（4 KiB の写し: X035 は memcpy 218 µs・DMA 140 µs、V203 は
  24・44 µs、H417 は 28・53 µs）。DMA の写しが得になるのは、その間 CPU に別の仕事があるときです。
- スケッチが自分で WFI（`__asm__("wfi")`）を使って待つと、V003・V203・X035 では眠っている間 DMA が止まります（V006・L103 は
  進む）。`wait()` は WFI を使いません。
- 割り込みは `ch32rv_irq_attach()`（[ch32rv_priority.h](../../cores/arduino/ch32rv_priority.h)）で実行時に付けます。

## 例

| 例 | 内容 |
|---|---|
| [DmaCopy](examples/DmaCopy/README.ja.md) | 写しの間に CPU が数え続け、終わりをコールバックで知る。塗りつぶしも確かめる |

試験: selfapi の `test_dma`（ずれたバイトの写し、語の写し、塗りつぶし、裏の写しとコールバック、65535 を超える分割）と
`test_dma_request`（タイマーの更新の要求で `startOnce()`、続けて `startCircular()` を 50 ms。半分の数と、輪の刻みが
どれも更新の周期であること。更新ごとに CH1CVR〜CH3CVR を書くバースト）。
