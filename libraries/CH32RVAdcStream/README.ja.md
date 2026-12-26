# CH32RVAdcStream

[English](README.md)

ADC を一定のレートで（自走、タイマーの刻み、端子の縁で）回し続け、結果を DMA で 2 面のバッファへ交互に入れるライブラリです。`analogRead()` を何度も呼ぶ代わりに、変換は止まらずに進み、スケッチは埋まった半分を受け取って処理します。API の形は H41x の高速 ADC 用の [CH32RVHsAdc](../CH32RVHsAdc/README.ja.md) と同じです。

```cpp
#include <CH32RVAdcStream.h>

CH32RVAdcStream adc;
static uint16_t buffer[2 * 512];

void setup() {
  adc.begin(A0, 100000);                  // 端子、1 秒あたりの変換の数（これ以下で一番速い段を選ぶ）
  adc.startContinuous(buffer, 512);       // DMA が前半、後半、前半 ... と埋める
}

void loop() {
  if (const uint16_t *full = adc.readBuffer()) {   // 埋まった半分。次の readBuffer() まで使ってよい
    // full[0] .. full[511]
  }
}
```

## 対象

ADC1 の DMA が DMA1 のチャネル 1 につながる系列です（ch32-device-data の dma.csv）。CH32V003 / V006、V103、V20x、V205、V30x、L103 / M103、M030、X033 / X035、X305 / X315。V407 / V467 は DMA1 のチャネル 12、H415 / H416 / H417 は DMAMUX で DMA1 のチャネル 1 につなぎ、使い方は同じです。X305 / X315 は 4 つの ADC それぞれで使えます（[4 つの ADC](#four)）。

## 考え方

- **`begin()`: ADC は自走します。** 連続変換モードで、変換が終わると次の変換が始まります。タイマーは使いません。
- **レートは段で決まります。** ADC のクロックとサンプル時間の 8 段の組み合わせで、変換の速さが決まります。段ごとの速さは系列で違い、表もないので、`begin()` が 8 段を一度ずつ実際に回して測り、頼んだレート以下で一番速い段を選びます。`sampleRate()` は、その測った値です。
- **一番速い段は、隣の端子の電圧が残ることがあります。** 端子が複数のとき、サンプル時間が一番短い段では、前の端子の電圧から移りきらない系列があります。0 V の端子の次に読む 3.3 V の端子は、CH32V003 で約 7 %、CH32H417 と CH32V103 で約 1 % 低くなります（次の段からは正しい値）。値の正しさが要るときは、最速より低いレートを頼みます。出力インピーダンスの高い信号では、もっと遅い段が要ります。
- **CH32L103 / M103 は、1 秒に 100 万回を超える段で ADC の高速モードを使います。** CPU Clock が 96 MHz なら 2,400,000・2,000,000・1,600,000・1,200,000・888,000 回から下の段です。切り替えは自動です。
- **一番遅い段より遅くはできません。** 例: CH32V307（96 MHz）で 1 秒あたり約 47,600 回、CH32X035 で約 250,000 回、CH32V407（200 MHz）で約 99,000 回、CH32H417 で約 198,000 回。それより遅いレートを頼むと、一番遅い段になります。ゆっくりした一定のレートは `beginTimer()` で。
- **`beginTimer()`: タイマーの刻みごとに 1 巡。** その系列の ADC を起動できるタイマー（F1 型の系列は TIM3 の TRGO、V00x / X035 は TIM2・TIM1 の TRGO、TRGO の無い M030 などはチャネルのコンペア。どれを取ったかは `triggerTimer()`）のうち空いたものを、`analogWrite()` や `timerBegin()` と同じタイマーの管理から取ります。空きが無ければ false です。レートはタイマーのクロックを整数で割った値で、割り切れれば正確、いくらでも遅くできます（自走の下限より下、1 Hz 未満も）。サンプル時間は、1 巡が刻みの 80 % に収まる一番長い段です（`beginTimer()` が段ごとに一度測る）。`sampleRate()` はタイマーのレートです。
- **`beginExternal()`: 端子の縁ごとに 1 巡**（`RISING`・`FALLING`・`CHANGE`）。端子はその系列の ADC のトリガの端子で、多くの系列はビット 11 のどの端子でも（PA11・PB11・PC11 …）、X305 / X315 はビット 12、V00x は PD3 か PC2、M030 は PA14 か PB6 です（`isExternalTriggerPin()`）。V00x の端子は `CHANGE` でもパルスごとに 1 巡しか起動しないので、`CHANGE` は受け付けません（`isExternalTriggerPin(pin, CHANGE)` が false）。縁は端子の EXTI の線をイベントとして通ります。同じ端子の `attachInterrupt()` も動き、縁の設定を共有します。`maxRate`（1 秒あたりに来る縁の数の上限）でタイマーと同じようにサンプル時間を選びます。省くと一番長い段。`sampleRate()` は 0 です。
- **`conversions()`** は `startContinuous()` からの巡の数です。n 番目の巡は `buffer[(n * pins) % (2 * samples)]`（pins は端子の数） にあるので、半分が埋まるのを待たずに、トリガの 1 巡ずつを見られます。
- **端子は 1〜6 本。** 複数のときは順番に変換し、バッファには端子 0、端子 1、…、端子 0、端子 1、… と並びます。`sampleRate()` は 1 巡を 1 と数えます。半分の長さは端子の数の倍数にします。
- **値は変換器のままです**（12 ビットの系列で 0〜4095、10 ビットで 0〜1023）。`analogRead()` の幅の換算はかけません（変換器の幅なら `analogRead()` と同じ値です。L103 / M103 のオフセットの補正は `analogReadCalibrated()` がかけます）。

## 部品

| 操作 | 意味 |
|---|---|
| `begin(pin, rate)` / `begin(pins, count, rate)` | 自走。ADC1 の端子でないものがあれば false。呼び直して端子やレートを変えられる |
| `beginTimer(pin, rate)` / `beginTimer(pins, count, rate)` | 1 秒に `rate` 回のタイマーの刻みごとに 1 巡。ADC1 の端子でない、トリガのタイマーに空きが無い、レートが 0 かタイマーの届かない値なら false |
| `beginExternal(pin, triggerPin, edge[, maxRate])` / `beginExternal(pins, count, triggerPin, edge[, maxRate])` | `triggerPin` の縁ごとに 1 巡。トリガの端子でなければ false |
| `isExternalTriggerPin(pin)` | その端子がこの石で `beginExternal()` のトリガになれるか |
| `setDiscontinuous(n)` | 1 回のトリガで、全部の端子でなく次の `n` 本を変換する（ADC の不連続モード）。0 で戻す。`beginTimer()` / `beginExternal()` の後、`startContinuous()` の前。休まず回す `begin()` と ADC2 の併用では false。バッファの並びは同じで、1 回分は端子の数 / `n`（切り上げ）回のトリガ。`sampleRate()` はトリガの数のまま |
| `follow(front, delay)` / `setScanOutput(lines)` | X305 / X315 だけ（[4 つの ADC](#four)） |
| `conversions()` / `triggerTimer()` | `startContinuous()` からの巡の数。`beginTimer()` が取ったタイマー（番号） |
| `startContinuous(buffer, samples)` | `buffer` は `samples` の 2 倍の長さ。前半と後半を交互に埋める |
| `startContinuous(buf0, buf1, samples)` | CH32RVHsAdc と同じ形。buf1 は buf0 の直後に続くこと（1 本の配列の前半と後半） |
| `readBuffer()` | 埋まった半分。無ければ nullptr。次の呼び出しまでスケッチのもの |
| `overruns()` | スケッチが受け取る前に、DMA がまた来て上書きした半分の数 |
| `buffersFilled()` / `sampleRate()` / `sampleTimeStep()` | 埋まった半分の数、選んだ段の速さ（測定値）、段（0 が最速） |
| `stop()` / `end()` | 止める。`end()` はタイマーかトリガの端子を返し、ADC を `analogRead()` 用の設定に戻す |

取り込みの間は、その ADC の端子に `analogRead()` を使わないでください。`end()` のあとは使えます。ADC1 は 1 つなので、このライブラリと arduino-esp32 の `analogContinuous()`（コアの Arduino.h）は同時には動きません。

## アナログウォッチドッグ

```cpp
adc.setWatchdog(0, 1000);          // 0〜1000 の外に出たら旗（-1: 全部の端子、0..: その端子だけ）
if (adc.watchdogTripped()) { ... } // 旗を読んで消す
adc.clearWatchdog();               // 見張りをやめる（旗も消す）
```

ADC のハードが変換のたびに比べるので、スケッチは何もしなくてよく、取りこぼしもありません。値は buffer と同じ
変換器の単位です。割り込みは使いません（旗を読む）。`setWatchdog()` を呼ぶスケッチだけにリンクされます。

## 移動平均（M030）

```cpp
void onOutside(bool above) { /* 3000 を超えた（above）か 1000 を下回った */ }

adc.begin(A0, 100000);
adc.startContinuous(buf, 64);
adc.setMovingAverage(256);                    // 32・64 … 1024 回。0 で切る
adc.onAverageOutside(1000, 3000, onOutside);  // ADC の割り込みから
uint16_t avg = adc.movingAverage();
```

M030 の ADC は、変換のたびにハードで平均を取ります。ストリームの端子は 1 本にしてください（端子を区別せず、全部の
変換をまとめて平均します）。直近 `window` 個の箱型の平均ではなく、`avg += (x - avg) / window` の 1 次の平均です。

- 有効にしたとき（窓を変えたときも）0 から始まります。段の変化は `window` 回の変換で約 37 % 残る速さで追います。
- 結果は 12 ビットで切り捨てなので、上がる入力は最大 `window - 1` 低いところで止まり（4095 は 4096 - window に落ち着く）、
  下がる入力はその値に届きます。
- `onAverageOutside()` は、平均がすでに外にあればすぐ呼びます（有効にした直後は 0）。外にいる間は同じ側を 1 回だけ呼び、
  反対側を呼んだ後でまた呼びます。
- `analogRead()` には掛かりません。ほかの系列では false です。

## 2 つの ADC を一緒に（デュアルモード）

```cpp
const pin_size_t v[] = {PA1}, i[] = {PA2};
adc.beginTimer(v, 1, 10000);       // ADC1: PA1 を 10 kHz で
adc.simultaneous(i, 1);            // ADC2: PA2 を同じ瞬間に
adc.startContinuous(buf, 256);     // buf: ADC1 の PA1, ADC2 の PA2, ADC1 の PA1, ...

adc.beginInterleaved(PA4);         // ADC2 と ADC1 が交互に PA4 を: 1 つの ADC の 2 倍の速さ
adc.beginInterleaved(PA4, CH32RVAdcStream::Slow);   // 1 つの ADC の最速で、1 回 13.5 クロックのサンプル
```

ADC2 のある系列（V30x、V4x7、X305 / X315、H41x、V203 の ADC が 2 つの部品。variant の `CH32RV_ADC_DUALMOD_SHIFT`）で使えます。V203 は部品によって ADC が 1 つなので、ボードのメニューで部品を選んだときだけ使えます（ANY では false）。
`simultaneous()` は `begin()`・`beginTimer()`・`beginExternal()` のあとに呼び、ADC2 が `pins2[i]` を ADC1 の i 番目の端子と
同じトリガで変換します。1 回分は「ADC1 の端子 0、ADC2 の端子 0、ADC1 の端子 1、…」で、`sampleRate()` は回数です。
同じチャネルを両方で同時に変換することはできません（RM の禁止）。X305 / X315 の ADC2 は自分の端子だけで、ほかのストリームが ADC2 を使っていれば false です。
`beginInterleaved()` は 1 本の端子を最短のサンプル時間で交互に変換し、`readBuffer()` の半分は時刻の順に並びます
（X305 / X315 は両方の ADC が届く端子が無いので false）。ウォッチドッグは ADC1 の値だけを見ます。
`beginInterleaved(pin, CH32RVAdcStream::Slow)` は 7 でなく 14 ADC クロックごとに 1 サンプル（1 つの ADC の最速）で、
サンプル時間は 1.5 でなく 13.5 クロックです。ADC をゆっくり充電する信号源向けです。`simultaneous()` / `beginInterleaved()` を呼ぶスケッチだけにリンクされます。

<a id="four"></a>

## 4 つの ADC（X305 / X315）

```cpp
CH32RVAdcStream a, b, c, d;                 // ADC ごとに 1 つ
a.begin(PA2, 0xFFFFFFFF);                   // ADC1 の端子。一番速い段
b.begin(PB6, 0xFFFFFFFF); b.follow(a);      // ADC2: a と同じ瞬間に
c.begin(PA8, 0xFFFFFFFF); c.follow(a);      // ADC3
d.begin(PA0, 0xFFFFFFFF); d.follow(a);      // ADC4
d.startContinuous(bufD, 256);               // 続く側を先に
c.startContinuous(bufC, 256);
b.startContinuous(bufB, 256);
a.startContinuous(bufA, 256);               // 先頭を最後に: 4 つとも始まる
```

X305 / X315 の 4 つの ADC は、それぞれ自分の端子を 12 本持ちます。`CH32RVAdcStream` は、渡した端子の ADC を使います。1 つのストリームの端子は、どれも同じ ADC のものにします。ADC ごとに 1 つずつ、別々のレートやトリガでも同時に動きます。

- **`follow(front, delay = 0)`**: このストリームの 1 巡を、`front`（別の ADC のストリーム）の 1 巡と一緒に始めます。`delay`（0〜63）は遅れで、単位は ADC のクロックです。
  - 順番は、続く側の `begin()`、`front` の `begin()` か `beginTimer()` か `beginExternal()`、`follow()`、続く側の `startContinuous()`、最後に `front` の `startContinuous()` です。
  - 端子の数は同じにします。サンプル時間と `sampleRate()` は `front` と同じになります。
  - `front` の `stop()` で、続く側も止まります。`front` を `begin()` し直すと、`follow()` もやり直します。
  - 結果は、それぞれのバッファに入ります。
- **4 倍の速さ**: 1 つの信号を 4 つの ADC の端子へつなぎ、`b.follow(a, 4)`、`c.follow(b, 4)`、`d.follow(c, 4)` とします。遅れは積み上がります。一番速い段の変換は 16 クロックなので、4 つで等間隔になり、CPU Clock が 240 MHz なら合わせて 1 秒に約 1500 万回です。
- 同じ `front` に続くストリームは、遅れも同じです。違う遅れを付けるときは、上のように 1 つ前に続けます。
- ADC2 は USART4、ADC3 と ADC4 は SPI3 と DMA のチャネルを共用します。`setRxBufferSize()` / `setTxBufferSize()` を使う USART4 や I2S が先に使っていれば、`begin()` は false です。

### 外付けのアナログスイッチで 8 倍の端子（setScanOutput）

```cpp
adc.beginTimer(PA2, 8000);
adc.setScanOutput(3);                       // PA10・PA11・PA12 をスイッチの A・B・C へ
adc.startContinuous(buf, 256);              // buf[n] はスイッチの n % 8 番の信号
```

ADC が巡の数を数え、下から `lines` 本（1〜3）のビットを PA10・PA11・PA12 に出します。`startContinuous()` で 0 から始まり、1 巡が終わるたびに 1 進みます。74HC4051 や CH448 のような 8:1 のアナログスイッチを端子の前に置くと、1 本の端子で 8 つの信号を読めます。`beginTimer()` か `beginExternal()` のあとに呼びます（次のトリガまでの間に、スイッチが切り替わって落ち着きます）。`samples` を 8 の倍数にすると、番号がバッファの中でいつも同じ位置に並びます。0 で端子を戻します（`end()` でも戻ります）。

## 注入変換（CH32RVAdcInjected）

```cpp
#include <CH32RVAdcInjected.h>

CH32RVAdcInjected inj;
const pin_size_t pins[] = {PA0, PA1};
inj.begin(pins, 2);                    // 1〜4 本、この順に 1 回の変換で
uint16_t v[2];
inj.convert(v);                        // 今 1 回（ソフトの開始）、待って値を返す
inj.onRound([](const uint16_t *v, uint8_t n) { /* ADC の割り込みから */ });
inj.startTimer(1000);                  // タイマーで 1 秒に 1000 回
```

ADC の注入グループです（ADC1。X305 / X315 では 4 つの ADC のどれでも）。`analogRead()` やストリームの通常の変換の合間に割り込んで、決めた瞬間に最大 4 本を
変換します（PWM の周期の決まった位置でモーターの電流を取る、など）。値は変換器の生の数（`bits()` ビット、
`analogReadResolution()` は効かない）。`startTimer()` のタイマーは、チップが注入グループを起動できる源
（variant の `CH32RV_ADC_JTRIGGERS`、device-data の adc_triggers.csv から生成: タイマーの TRGO か、チャネルの
比較の一致）のうち空いているもので、`rate()` が実際の回数を返します。V006 / V007 / M007 では、HCLK / 65536
（48 MHz で 732 Hz）以上の回数なら簡易タイマー（SLTM、TIM3）を先に使い、TIM1・TIM2 を PWM に残します。`value(i)`・`rounds()` で最後の値と回数。

`simultaneous(pins2, count)` を `begin()` のあとに呼ぶと、ADC2 の注入グループが `pins2[i]` を ADC1 の i 番目と同時に
変換します（デュアルの注入の同時変換）。1 回分の値は ADC1 の `count` 個、続いて ADC2 の `count` 個で、`convert()`・`value()`・
コールバック（`2 * count` 個）に並びます。デュアルの `CH32RVAdcStream` とは一緒に使えません（同じモードの欄を使うため）。
`alternate(pins2, count)` は代わりに、起動を 2 つで交互に受けます（交互トリガ）。1 回目の起動（`convert()` やタイマーの
1 回）で ADC1 の 1 回分、次で ADC2 の 1 回分なので、`hz` のタイマーではそれぞれ `hz / 2` 回です。`value()` と `convert()`
（2 回起動します）は上と同じく両方を持ち、コールバックはいま終わった 1 回分（ADC1 か ADC2 の `count` 個）を受けます。

X305 / X315 では、4 つの ADC に 1 つずつグループを作れます。渡した端子の ADC を使い、値・`rounds()`・`onRound()` はグループごとです。

- `b.follow(a, delay = 0)`: `a` の起動のたびに `b` も 1 回分を変換します。`delay`（0〜63）は ADC のクロックの遅れです。4 つ続けると、4 本を同じ瞬間に読めます。`a.convert()` は続くグループも終わるまで待つので、すぐ `b.value(0)` を読めます。
- `b.alternate(a)`、`c.alternate(a)`、`d.alternate(a)`: `a` の起動を順番に受けます。1 回目は `a`、2 回目は `b`、… と回るので、`a.startTimer(hz)` ではそれぞれ `hz` をグループの数で割った回数です。`a.convert()` は、全部のグループに 1 回分ずつ変換させます。
- どちらも、両方の `begin()` のあと、`startTimer()` の前に呼びます。続く側の `convert()` と `startTimer()` は断ります。

`setAutoInjection(true)` を `begin()` のあとに呼ぶと、代わりに通常の変換（`analogRead()` の 1 回ずつ、ストリームの
1 サンプルずつ）のすぐ後に 1 回分を変換します。自分の起動は要らず、通常の端子と注入の端子が続けてサンプルされます。
その間 `convert()` と `startTimer()` は断ります。休まず回るストリームの後ろでは、1 サンプルごとに 1 回分（と `onRound()`）が
続きます。`rounds()` と `onRound()` は 1 回分の割り込みで数えるので、割り込みの処理より短い間隔の回（X035 の 48 MHz で
10 µs ほど）は 1 回として数え、呼ばれます。注入グループは、後から始めた `CH32RVAdcStream` が動いている間も、その `end()` の後も動きます。

## サンプル

- [AdcStreamStats](examples/AdcStreamStats/README.ja.md): 1 本の端子を取り込み、1 秒ごとに数、最小・最大・平均、取りこぼしを表示します。
- [AdcTriggered](examples/AdcTriggered/README.ja.md): 端子をタイマーの刻みで、次に別の端子の立ち上がりで変換します。
- [AdcWatchdog](examples/AdcWatchdog/README.ja.md): 電圧が範囲から出ていないかを ADC に見張らせます（配線なしで動きます）。
- [AdcTimedRounds](examples/AdcTimedRounds/README.ja.md): スケッチが `analogRead()` を呼ぶ合間に、2 本の端子をタイマーの刻みでまとめて変換します（注入グループ。配線なしで動きます）。
- [AdcFourTogether](examples/AdcFourTogether/README.ja.md): X305 / X315 の 4 つの ADC で 4 本を同じ瞬間に変換します。または 1 つの信号を 4 倍の速さで取り込みます。
