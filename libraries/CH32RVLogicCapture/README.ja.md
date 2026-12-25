# CH32RVLogicCapture

[English](README.md)

GPIO のポート 1 つ(16 本の入力)を、DMA でまとめて RAM に取り込むライブラリです。ロジックアナライザの入口に使えます。
全系列で使えます。

| 系列 | タイマー | DMA |
|---|---|---|
| CH32H415〜H417 | TIM6 | DMA2 チャネル 8(DMAMUX の要求 122) |
| CH32V303 / V305 / V307 / V317、V407 / V467 | TIM6 | DMA2 チャネル 3 |
| CH32V103、V203 / V208、V205、L103 / M103、X305 / X315 | TIM4 | DMA1 チャネル 7 |
| CH32V002〜V005、V003、X033 / X035 | TIM2 | DMA1 チャネル 2 |
| CH32V006、V007、M007 | TIM3（733 Hz 未満か、TIM3 が使われているときは TIM2） | DMA1 チャネル 4（TIM2 ならチャネル 2） |
| CH32M030 | TIM3 | DMA1 チャネル 3 |

- 24 本のポート(X033 / X035、X305 / X315)は、下の 16 本だけを取り込みます。
- TIM2 で PWM や `tone()` も動かす小さな系列では、それらが TIM2 を使っている間は `begin()` が失敗します。CH32V006 / V007 / M007 は端子の無い TIM3 を先に使うので、TIM2 の PWM と同時に動き、CH32RVLogicOutput とも同時に動きます（もう 1 つのほうが TIM2）。
- 速さの上限(`maxContinuousRate()`)は F_CPU / 11 です。

```cpp
#include <CH32RVLogicCapture.h>

CH32RVLogicCapture logic;
static uint16_t buf[32768];
logic.begin(CH32RVLogicPort::E, 10000000);              // ポートと、1 秒あたりのサンプル数
logic.startContinuous(buf, 32768);          // 16384 ずつの半分を交互に埋める
if (const uint16_t *half = logic.readBuffer()) { ... }   // loop() から

uint32_t rate = logic.captureBurst(buf, 32768);   // 1 回だけ、速く
```

各サンプルは、そのポートの入力レジスタの値です(bit n が Pxn)。端子のモードに関係なく読めます。

## 2 つの方式(CH32H417、HCLK 100 MHz)

| | 連続(`startContinuous()`) | 1 回取り(`captureBurst()`) |
|---|---|---|
| 仕組み | TIM6 の更新で DMA2 のチャネル 8 が読む | タイマーなしで DMA が続けて読む |
| 速さ | F_CPU ÷ 11 = 9.09 MS/s まで | 1 サンプル 5 クロック = 20 MS/s |
| 時間の正確さ | タイマーで決まり、正確 | DMA の速さで決まる。バスの取り合いで揺れる |
| 長さ | 循環バッファで、いつまでも | 65535 サンプルまで |

**連続の方式**
- ポートからの DMA の転送は 1 回に HCLK の 8 クロックかかり、その最中に来た要求は捨てられます。そのため 1 本では
  12.5 MS/s（F_CPU ÷ 8）が上限です。
- USB で同時に流していると、バッファが USB の転送と同じ 128 KB の SRAM のバンクにあるとき、それより遅くても抜けます
  （バッファを 1 つのバンクに置いた 9.09 MS/s で 151 ppm）。`begin()` は当面 F_CPU ÷ 11 で止めます。バッファの置き方と、
  2 本の DMA で 20 MS/s を出す形を検討中です（測った結果は docs/dev/h417-capture.ja.md）。

**1 回取りの方式**
- 間隔はタイマーではなく DMA の速さで決まります。CPU や別の DMA が同時にバスを使うと、サンプルが 1 クロック遅れることがあります。
  16 ビットで約 320 周期を取ったうち、6 か所が数サンプルずれました。
- 実行中は割り込みを止めます。

## UHSIF のデータ線で速く取る(CH32H415 / H416 / H417)

H41x では、ポートの代わりに UHSIF のデータ線 16 本を指定すると、CPU とタイマーを使わずに最大 200 MS/s で連続して取り込めます。中では [CH32RVUhsif](../CH32RVUhsif/README.ja.md) を使っています。

```cpp
static uint16_t buf[32768] __attribute__((aligned(32)));
logic.begin(CH32RVLogicUhsif::Data, 200000000);         // 200、160、133、120、100 … 6.25 MS/s
logic.startContinuous(buf, 32768);          // 16384 ずつの半分を交互に埋める
if (const uint16_t *half = logic.readBuffer()) { ... }
```

| データ線 | 端子 |
|---|---|
| DATA0〜5 | PD10〜PD15 |
| DATA6〜8 | PF0〜PF2 |
| DATA9〜12 | PC6〜PC9 |
| DATA13〜15 | PA13〜PA15 |

- 各サンプルの bit n は DATAn です。端子のモードに関係なく読めます。
- 速さは SYSCLK（400 MHz）÷ n か、USBHS の PLL（480 MHz）÷ n です。`begin()` は近い値を選びます（`sampleRate()` で分かります）。`maxUhsifRate()` は 200 MS/s です。
  - USBHS の PLL は水晶から作るので、時間は正確です。SYSCLK は内蔵の発振器から作るので、1% ほどずれることがあります（同じ PWM を両方で取ると、周期の比が 1% 違いました）。
- サンプルは抜けません。前半と後半を 2 つのスレッドが交互に書くので、片方が次へ移る間も、もう片方が書いています。
- `startContinuous()` のサンプル数は 64〜65472 で、64 の倍数です。バッファーは 32 バイト境界に置きます。
- 半分は 20 µs 以上の長さにしてください（200 MS/s なら 8000 サンプル以上）。半分ごとに割り込みが入るので、短いと CPU が割り込みだけで手一杯になります。
- 割り込みを半分 1 つより長く止めると（`noInterrupts()` やほかの長い割り込み）、その間のサンプルは失われます。取り込みは次の `readBuffer()` で先頭から始め直し、失った半分の数（見積もり）を `overruns()` に足します。渡された半分の中が途切れていることはありません。
- `captureBurst()` は使えません（0 を返します）。

### PC へ流す

2 つの半分では、送っている間に次が埋まってしまいます。塊の多いリング（`startRing()`）を使い、埋まった順に送ります。

```cpp
static uint16_t ring[8 * 16384] CH32RV_DMA_MEM __attribute__((aligned(32)));   // 8 塊 × 32 KB
logic.begin(CH32RVLogicUhsif::Data, 200000000);
logic.startRing(ring, 8 * 16384, 8);
// loop() で。sending は onDirectTxComplete() で false に戻す
if (!sending) {
    if (const uint16_t *block = logic.readBlock()) {
        sending = (bool)stream.writeDirect(block, logic.blockSamples() * 2);
    }
}
```

- 塊の数は 2〜16 の偶数、1 つは 32 の倍数で 32736 サンプルまで、20 µs 以上です。USB へ流すなら 512 サンプル（1024 バイト）の倍数にしてください。端数があると、塊ごとに短いパケットで転送が切れて遅くなります。
- USB SuperSpeed で、200 MS/s（400 MB/s）まで流せます。PC がリングの長さ（上の例で 0.57 ms）より長く受け取らないと、その分の塊が飛び、`blockOverruns()` に数えます。PC の側は、受信をいくつも先に出しておきます（1 MB × 15 個で 38 ms 分）。

## そのほか

- 同じタイマーと DMA のチャネルで、ポートに出す側は [CH32RVLogicOutput](../CH32RVLogicOutput/README.ja.md) です（同時にはどちらか 1 つ）。
- タイマーは、コアのタイマー管理(`CH32RVTimer.h`)を通して借ります。`analogWrite()` / `tone()` / Servo と取り合いません。
- 連続の方式で `readBuffer()` が返した半分は、次の `readBuffer()` まで使えます。DMA がそこへ戻ってくるまでに処理を済ませてください。
  時間は「半分のサンプル数 ÷ 速さ」です。スケッチが受け取る前に次の回が来た半分は `overruns()` に数え、そのデータは失われます。`halvesFilled()` は埋まった半分の数です。
- 流すための深いリング: `startRing(buf, samples, blocks)` はバッファを 2〜16 個の塊に分け（1 つの塊のサンプル数は `blockSamples()`）、`readBlock()` が埋まった塊を順に
  渡します（無ければ nullptr）。塊は、取り込みがそこへ戻ってくるまでそのままです。読み手がリング 1 周ぶん遅れると、まだ
  そろっているいちばん古い塊まで飛ばし、飛ばした数を `blockOverruns()` が数えます。`samplesWritten()` は取り込みがどこまで
  進んだか（2^32 で 0 に戻りますが、リングはそのまま続きます）。GPIO のポートと UHSIF のデータ線の両方で使えます。
- バッファは、DMA が届く RAM(グローバル変数や static)に置いてください。
- USB の SuperSpeed で流す例は `LogicStream` です(H417)。9.09 MS/s × 2 バイト = 18 MB/s で送ります。
- 入力の電圧は、そのポートの電源の電圧までです。PE7〜PE15 などは VIO18 の端子です(CH32RVHsAdc の README の
  「入力の範囲」を参照)。

## サンプルの詳しい使い方

- [LogicBurst](examples/LogicBurst/README.ja.md)：配線・操作・API の使い方と改造時の注意。
- [LogicStream](examples/LogicStream/README.ja.md)：配線・操作・API の使い方と改造時の注意。
- [LogicUhsif](examples/LogicUhsif/README.ja.md)：UHSIF のデータ線を 200 MS/s で取り込み、PWM の周波数とデューティ比を測る(H41x)。
- [LogicPulseDecode](examples/LogicPulseDecode/README.ja.md)：信号の周波数とデューティ比を測る。全系列(配線なしで自分の PWM を測れる)。
