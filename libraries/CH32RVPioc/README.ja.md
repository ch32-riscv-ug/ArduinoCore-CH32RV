# CH32RVPioc

[English](README.md)

PIOC（WCH の RISC8B、X035 / X033・V205・H41x の I/O プロセッサ）を使います。PIOC は 4 KiB の自分のプログラム SRAM と
2 本の端子（IO0、IO1）を持つ 8 bit のコアで、端子をサイクル単位で動かします。プログラムはスケッチ（かライブラリ）の
`.S` にコアのマクロ（`<ch32rv_pioc.inc>`）で書き、スケッチと同じ clang で組みます。ほかのアセンブラは要りません。

X035 / X033 と V205 では、PIOC のプログラム用 SRAM が普通の RAM の 4 KiB です（X035 は上端で、スタックがその下に移る。
V205 は下端で、`.data` などがその上に移る）。PIOC を使うスケッチでだけリンカが空け、使わないスケッチは RAM を全部使えます。
X035 の端子は PCFR1 の remap で選びます（IO0 / IO1 が PC18 / PC19、または IO0 が PC7）。PC18 / PC19 は SWD と兼用です。
H417・X035・V205 のベンチ（PA0・PC7・PB10）で試験が通っています（2026-11-19）。

## 使い道と限界

PIOC は「端子 2 本つきの、クロック単位で正確に動く小さな 8 bit のコア」です。メインのコアの代わりに、決まった 1 つの
仕事（多くは端子の波形）を受け持ちます。何でも動かせるわけではありません。

PIOC で得をする場面は、思うより少なめです。WS2812・1-Wire・赤外線の送受信は例（[例](#examples)）にありますが、どれも周辺の
部品でも作れます（下の「代わりの手」）。選ぶ前に、周辺の部品で足りないかを先に見てください。

**向いているもの**（周辺の部品では作りにくいもの）
- 双方向の 1 本の線で、こちらが出したパルスの中や直後の決まった窓で相手の返事を読むもの。WCH の SWIO のような 1 線の
  デバッグ線がこれで、EVT の PIOC_Single_Wire はこの形です。USART の 1 線半二重は、自分の送信の途中や直後の決まった時刻に
  読むことができません。
- SPI・USART・タイマーの端子が使えないか、ほかの用途でふさがっているとき。PIOC の端子は少ないので（X035 は IO0 が PC18 か
  PC7、IO1 が PC19）、その端子が空いているときに限ります。
- X033 / X035 で開放ドレインの 1 線（1-Wire など）。この系列の USART には開放ドレインが無く、1 線半二重はプッシュプルのまま
  です（docs/peripheral-support.ja.md の「USART 1線半二重」）。PIOC の端子は開放ドレインにできます（`setOpenDrain()`。例の
  PiocOneWire は X035 でも通っている）。
- メインのコアが割り込みで忙しい作りで、長い列を途切れず送りたいとき。SPI + DMA の分割送り（下）は、割り込みが間に合わないと
  列が切れます。PIOC は自分の SRAM から送るので切れません。

**向いていないもの**
- ハードウェアの周辺（USART、I2C、SPI、タイマーの PWM・捕捉）でできること。そちらのほうが速く、端子も自由です。
- 3 本以上の線（SPI の 4 線、パラレルバス）。PIOC の端子は IO0 と IO1 の 2 本で、選べる端子も少数です
  （X035 は IO0 が PC18 か PC7、IO1 が PC19。PC18 / PC19 は SWD と兼用）。
- 大量のデータの流し込み。DMA も FIFO も無く、メインのコアとは 32 バイトの共有レジスタとコマンドの 1 バイトで
  やりとりします。長いデータは PIOC の 4 KiB の SRAM（プログラムと共用）に置きます。
- 計算の多い仕事。8 bit で、乗算も無く、スタックは 6 段です。
- 同時にいくつも。動くプログラムは 1 つで、別の仕事に替えるには読み込み直します。

**代わりの手**（PIOC を選ぶ前に）
- 1 線の送信の多くは SPI + DMA で作れます（`SPI.transferAsync()`、MOSI だけを使う）。WS2812 なら 1 ビットを SPI の 3〜4 ビットで
  表します（並べ替えはスケッチで）。V4x7 の PA15、X3x5 の PA15 / PD3 / PD4 では、`rgbLedWrite()` が WS2812 用のブロック
  （ARGB）と DMA で送り、割り込みを止めません。
- 1-Wire は USART の 1 線半二重で作れます（`setPins(p, p)`。リセットのパルスを 9600 bps、ビットを 115200 bps で）。開放ドレインが
  要るので、X033 / X035 では使えません（上）。
- パルスの幅・周期は、タイマーの捕捉で測れます（`CH32RVPulseCapture`、CH32RVTimerInput）。パルスの列を全部取るには
  タイマーの捕捉を DMA で読む形になります（今のライブラリにその API はありません）。
- 受信の波形は、SPI の MISO で速くサンプルして、あとでソフトで読む手もあります。

**RAM の損得**（X035 / X033・V205）: PIOC は普通の RAM の 4 KiB を、使い方によらず取ります。WS2812 を SPI でまとめて送るなら、
1 個 9 バイト（1 ビットを 3 ビット: 48 MHz ÷ 16 = 3 MHz で T0H 333 ns・T1H 667 ns・1 ビット 1.0 µs）か 12 バイト（4 ビット）
なので、分かれ目は約 455 個か約 340 個です。SPI の DMA を半分の割り込みで分けて送れば、バッファは 100 バイトほどで済み、
RAM では PIOC は得をしません（割り込みが間に合わないと列が切れる。そこが PIOC の利点）。これは計算だけで、測っていません。

**系列ごとの見立て**
- H41x: コアが 2 つ（V5F と V3F）あり、周辺の部品も多いので、PIOC を使う理由はほぼありません。時間に厳しい端子の仕事は
  V3F に任せられます（`setup1()` / `loop1()`）。
- V205: メインのコアも 160 MHz で、ビットバンギングで間に合うものが多いです。
- V4x7 / X3x5（PIOC は無い）: WS2812 は ARGB のブロックを使います。
- X035 / X033: `rgbLedWrite()` は ARGB が無いので、割り込みを止めてソフトで送ります（LED 1 個 約 30 µs、100 個で約 3 ms）。
  長い列で割り込みを止めたくないときが、PIOC か SPI + DMA の出番です。開放ドレインの 1 線も PIOC の出番です（上）。

**時間の目安**: PIOC は HCLK で動きます（測定: H417 約 100 MHz、X035 48 MHz、V205 160 MHz）。命令は 1〜3 サイクル
（分岐の成立・CALL・RET は 2、RDCODE は 3）なので、X035 では 1 命令 約 21 ns、端子を High / Low にするループは数サイクルが下限です。
待ち時間を命令の数で作るので、クロックが違えば速さも変わります（系列ごとに数え直す）。

**Raspberry Pi Pico の PIO と比べると**: PIO は 1 命令 1 クロックの小さな状態機械が 4 つずつあり、どの GPIO でも
複数本をまとめて扱え、FIFO と DMA で高速に流せます。代わりに 1 ブロック 32 命令で、計算や判断はほとんどできません。
PIOC は逆に、1 つだけで端子も 2 本、FIFO も DMA もありませんが、比較・加減算・条件分岐・サブルーチン（6 段）といった
汎用の命令があり、判断の入る処理が書けます。プログラムは 4 KiB の SRAM（最大 2048 語。長いデータを置けばその分減る）です。PIO のプログラムはそのままでは移せず、PIO の感覚で「速く・広く・流し込む」用途に使うと合いません。
「判断の入る遅めのプロトコルを、1〜2 本の線で、メインのコアの代わりに正確にこなす」のが PIOC の居場所です。

**ESP32 の ULP と比べると**: どちらも「メインのコアとは別に動き、終わったら知らせる小さなコア」という点は似ています。
ただし ULP の主な目的はメインのコアが深く眠っている間の見張り（低消費電力）です。PIOC は HCLK で動くので、
クロックが止まる眠りでは止まります（2026-11-19 に X035・V205・H417 で測定）。

| メインのコアの状態 | PIOC |
|---|---|
| 素の WFI（Sleep、HCLK は動いている） | 動き続ける。PIOC の割込み（`onDone()`）でメインのコアが起きる |
| `CH32RV.lightSleep()` の Stop の部分 | 止まる。起きると続きから動く（途中のパルスは延びる）。PIOC の割込みでは起きない |
| `CH32RV.deepSleep()`（Standby、再起動） | 止まり、プログラムも失われる（起きた後に `begin()` からやり直す） |

`lightSleep()` は、RTC の系列（V205、H417 など）では 1 秒未満の眠りを素の WFI で過ごすので、その間は PIOC が動きます。
X035 は AWU の Stop で眠るので、短くても止まります。PIOC の割込みを `lightSleep()` の起床の理由にする API はまだありません。
つまり省電力の見張り役ではなく、「メインのコアが動いているか WFI で待っている間に、時間に厳しい端子の仕事を肩代わりする」
使い方が中心です。

## プログラムを書く

```c
// pulses.S
#include <ch32rv_pioc.inc>

PIOC_BEGIN pulses
        DW     0x0000                   // 0 番地は予約（実行されない）
START:  BC     SFR_PORT_IO, SB_PORT_OUT0
        MOVA1F 0x01                     // IO0 を出力に
WAIT:   WAITB  WB_DATA_MW_SR_1          // ホストが cmd.in に書くのを待つ
        MOV    SFR_CTRL_WR, A
        ...
PIOC_END pulses
```

- 命令・別名・`f,d` の書き方（d は A / 0 で A へ、F / 1 / 省略でレジスタへ）・SFR とビットの名前は WCH のもの
  （RISC8B の命令セットのマニュアル、EVT の `PIOC_INC.ASM`）です。EVT の ASM は行ごとに移せます。
- 違うのは次の点です。コメントは `//` か `/* */`（C のプリプロセッサを通るため。`;` は文の区切り、`#` はディレクティブ）。
  定数は `.equ NAME, value`（か `#define`）。プログラムは `PIOC_BEGIN name` と `PIOC_END name` の間に書きます。
  `ORG`・`DW`・`DB`（RETL）もマクロで、`ORG` は前にしか進めず、間を NOP で埋めます。
- 組むときに検査します。即値・レジスタ・ビットの幅、JMP / CALL の飛び先が 2048 語の中か、条件ジャンプ
  （JNZ / JZ / JNC / JC）の飛び先の bit 10 が次の語と同じか（コアは下位 10 bit だけを置き換える）、CMPZ の飛び先の
  bit 10:8 が同じか（下位 8 bit だけ）、イメージが 4096 バイト以下か。前方参照も含めて `PIOC_END` でまとめて調べ、
  外れていれば `.error` で止めます。
- このファイルには PIOC のコードだけを書きます。マクロ（NOP、AND、RET、CALL など）が、同じ名前の RISC-V の命令の
  代わりになるためです。
- 出力が正しいことは、X035・V205・H417 の EVT の 15 本を `.S` に移し、ベンダーの `.BIN` とバイト単位で一致させて確かめました
  （2026-11-19）。突き合わせはリポジトリの外で行い、ベンダーのバイナリはここに置いていません。

## スケッチから使う

```cpp
#include <CH32RVPioc.h>

PIOC_IMAGE(pulses);                       // .S の PIOC_BEGIN pulses
CH32RVPioc pioc;

void setup() {
    pioc.begin(PIOC_IMAGE_OF(pulses), PA0);  // IO0 を PA0 に、IO1 は使わない
}

void loop() {
    pioc.command(3);                      // cmd.in（SFR_CTRL_WR）
    int status = pioc.waitDone(100);      // cmd.out（SFR_CTRL_RD）、時間切れは -1
}
```

| API | 動き |
|---|---|
| `begin(image, io0, io1)` | PIOC を止め、イメージを SRAM に写し、端子を PIOC に渡して 1 番地から走らせる。端子は -1 で使わない。PIOC の無い石、空か 4 KiB を超えるイメージ、PIOC の届かない端子では false |
| `end()` | 止めて（リセットのまま、クロックを切る）端子を戻す |
| `setOpenDrain(io, on)` | `begin()` のあと、IO0（io 0）か IO1（1）の端子を開放ドレインにする。出力の 0 で Low に引き、1 で放す（プルアップのあるバス: 1-Wire、共有の線）。`begin()` は端子をプッシュプルにし、GPIO の AF を通る端子には PIOC の `SFR_PORT_DIR` が届かないので、プログラムは入力にするのではなく 1 を書いて線を放す（2026-11-20 に V205・H417 で確認）。`begin()` の前や、渡していない端子では false |
| `command(v)` | cmd.in に書く。プログラムは `WAITB WB_DATA_MW_SR_1` で待ち、`MOV SFR_CTRL_WR, A` で読む |
| `done()` | プログラムが `SB_INT_REQ` を立てた |
| `waitDone(ms)` | `done()` まで待って cmd.out を読み、要求を下ろす。時間切れは -1 |
| `result()` | 今の cmd.out。要求も下ろす（`SB_INT_REQ` はホストが cmd.out に書くと消え、読むだけでは消えない。2026-11-19 に X035 で確認） |
| `onDone(cb)` | 要求を割込みで受ける。割込みが cmd.out を読んで要求を下ろし、`cb(cmd.out)` を呼ぶ（割込みの中なので短く）。`nullptr` で `waitDone()` に戻る |
| `writeData(i, p, n)` / `readData(i, p, n)` / `write(i, v)` / `read(i)` | 共有のレジスタ d0〜d31（`SFR_DATA_REG0` + i） |
| `loadSram(offset, p, n)` | プログラム SRAM のイメージより後ろ（`offset` バイト目から）にデータを写す。プログラムは `RDCODE` で語（`offset / 2`）ごとに読む。PIOC が走っている間 SRAM は PIOC 専用なので、リセットして写し、最初から走らせ直す（d0〜d31 も消えるので、そのあとで書く）。リセットの間は端子が浮くので、アイドルを High に保つ線（UART など）には向かない。イメージと重なる・4 KiB を超えるときは false |
| `clockHz()` | PIOC のクロック（HCLK。H41x ではメインのコアより遅い）。プログラムの時間はこのサイクルで数える |

PIOC の届く端子は variant の `CH32RV_PIOC_PADS` です（H417 は IO0 が PA0・PB8・PC1・PE3・PF12、IO1 が PB9・PC0・PC2・PE4・
PF13・PF14。PB8 / PB9 は SWD と兼用）。

<a id="examples"></a>

## 例

- [PiocPulses](examples/PiocPulses/README.ja.md): コマンド n ごとに IO0 に n 個のパルスを出す。
- [PiocWs2812](examples/PiocWs2812/README.ja.md): WS2812（NeoPixel）を PIOC で光らせる。色のデータは `loadSram()` で SRAM に置き、待ちの回数は `clockHz()` から計算する。H417・X035・V205 で WireSkein の `rgb_led` が通っています（2026-11-19）。
- [PiocSpiTx](examples/PiocSpiTx/README.ja.md): SPI の送信をもう 1 つ（IO0 に SCK、IO1 に MOSI、モード 0、MSB から。CS は GPIO）。H417・V205 で 100 kHz・1 MHz の送信が WireSkein の `spi` で通っています（2026-11-20）。
- [PiocUartTx](examples/PiocUartTx/README.ja.md): シリアルの送信をもう 1 つ（IO0、8N1）。データは共有レジスタで 24 バイトずつ渡す。H417・X035・V205 で 9600〜1M bps の送信が WireSkein の `uart` で通っています（2026-11-19）。
- [PiocIrNec](examples/PiocIrNec/README.ja.md): NEC 方式の赤外線リモコンのフレームを 38 kHz の搬送波で送る。H417・X035・V205 で WireSkein の `ir` が通っています（2026-11-19）。
- [PiocIrNecRx](examples/PiocIrNecRx/README.ja.md): NEC 方式の赤外線リモコンのフレームを受ける（受光モジュールの出力を IO0 に、1 フレームを PIOC が 32 ビットに読み解く）。H417・X035・V205 で、プローブが出した通常・拡張のアドレスと繰り返しの符号を受けています（2026-11-20）。
- [PiocOneWire](examples/PiocOneWire/README.ja.md): 1-Wire のマスター（DS18B20 の温度）。リセット・書き込み・読み出しのスロットを PIOC がマイクロ秒の時間で作る。端子は `setOpenDrain()` で開放ドレイン。H417・X035・V205 で、相手の無い線で WireSkein の `onewire` が通っています（2026-11-20）。
- [PiocDmx](examples/PiocDmx/README.ja.md): DMX512 のコントローラー（32 チャネルを 1 秒に 40 回、RS-485 のドライバー経由）。ブレーク、その後のマーク、スロットを 250 kbit/s・8N2 で PIOC が出す。H417・X035・V205 で、WireSkein の `dmx512` が送ったとおりのパケットを読みます（2026-11-23）。
- [PiocPulseIn](examples/PiocPulseIn/README.ja.md): 割込みに揺らされない `pulseIn()`。IO0 の 1 周期の High と Low を 8 サイクル刻みで数える。H417・X035・V205 でプローブの PWM を 0.5 % 以内で測れています（2026-11-19）。
- [PiocUartRx](examples/PiocUartRx/README.ja.md): シリアルの受信をもう 1 つ（IO0、8N1、最大 24 バイトずつ）。H417・X035・V205 でプローブの UART から 9600〜1M bps で受けています（2026-11-19）。
