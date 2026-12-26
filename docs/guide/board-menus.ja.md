# ボードメニュー

[English](board-menus.md)

ツール メニューに出る設定の説明です。**既定のままで書き込めます。** クロック、大きさ、端子の決め方などを変えたくなったときに読んでください。

ボードによって、出るメニューは違います。その石に関係のないメニューは出ません。かっこの中の `part` などは、arduino-cli の FQBN と
`sketch.yaml` で使う名前です。

```sh
arduino-cli compile --fqbn ch32-riscv-ug:ch32rv:CH32V203:part=CH32V203C8T6,clock=96,opt=os MySketch
```

## まず変えることがあるもの

| したいこと | メニュー |
|---|---|
| スケッチが大きすぎてビルドが止まる | [Part Number](#part-numberpart) を実際の型番にする。[スケッチを小さくする](small-sketch.ja.md) |
| 電力を減らす、USB や Ethernet を使う | [CPU Clock](#cpu-clockclock) |
| UART の速度や時計のずれを減らす | [Clock Source](#clock-sourceclocksrc)、[RTC Clock](#rtc-clockrtcclock) |
| 処理を速くする | [Optimize](#optimizeopt) |
| `printf("%f")`、double の精度 | [Floating Point](#floating-pointfloat) |
| 使わない UART や I2C の分を減らす、端子を固定する | [USARTn / I2Cn / SPIn](#usartn--i2cn--spinpin_usart1-など) |
| `error[target-protected]` で書き込めない | [Remove Read Protection](#remove-read-protection-before-sketch-uploadunprotect) |
| ネットワークや USB から更新したい | [Remote Update](#remote-updateupdate) |
| 原因の分からない誤動作を調べる | [Core Debug Level](#core-debug-leveldebuglevel)、[Stack Check](#stack-checkstackcheck) |

## 石とクロック

### Part Number（`part`）

既定は `ANY` です。`ANY` は、その系列でいちばん小さい flash と RAM としてビルドするので、同じ系列のどの型番にも載せられます。

- 実際の型番を選ぶと、その石の flash と RAM を全部使えます。たとえば CH32V006 の `ANY` は 16 KB + 4 KB ですが、CH32V006K8U6 を選ぶと 62 KB + 8 KB になります。
- 端子の数が違うので、端子の名前（`PA0` など）も型番に合わせて増減します。無い端子を書くとビルドが止まります。
- `CH32RV_FLASH_STORE` や Preferences で内蔵フラッシュに保存しているときは、型番を変えると保存の場所が変わります（[フラッシュへの保存](flash-store.ja.md)）。

### CPU Clock（`clock`）

システムクロックです。項目の名前に、その周波数で使えるもの（USB、Ethernet）が書いてあります。

| 系列 | 既定 | 選べる周波数 (MHz) |
|---|---|---|
| V00x / M007 | 48 | 48、24、8 |
| V103 | 72 | 72、48、8 |
| V203 / V208 | 144 | 144、120、96、72、60、48、8 |
| V205 | 160 | 160、120、80、40、8 |
| V303 / V305 / V307 / V317 | 144 | 144、96、72、48、8 |
| V407 / V467 | 200 | 200、120、60、20 |
| X033 / X035 | 48 | 48、24、12、8 |
| X305 / X315 | 240 | 240、20 |
| L103 / M103 | 96 | 96、72、48、8 |
| M030 | 72 | 72、48、24、8 |
| H415 / H416 / H417 | V5F 400、V3F 100 | 1 通り |

- `F_CPU` は選んだ周波数になります。`Serial`、`SPI`、`Wire`、タイマーは、それぞれのバスのクロックから計算し直すので、スケッチを変える必要はありません。
- **USB:** 項目名に「no USB」とあるクロックでは、USB のデバイスもホストも動きません。
- **V208 と V203RB の Ethernet:** 120 MHz か 60 MHz だけで動き、その 2 つでは USB を使えません。ほかのクロックで `ETH.begin()` を呼ぶと、ビルドが止まります。
- **X033 / X035 の 8 MHz:** ADC の下限（3 MHz）に届かないので、`analogRead()` などを呼ぶとビルドが止まります。
- **H41x:** 2 つのコアの周波数の組です。どちらが `F_CPU` になるかは [CPU Core](#cpu-corecore) で決まります。
- 今のクロックは `getCpuFrequencyMhz()` と `getApbFrequency()` で読めます。実行中に変える関数はありません。

### Clock Source（`clocksrc`）

CPU Clock の周波数を、何から作るかです。

| 項目 | 中身 |
|---|---|
| `internal` | 石の中の発振器（HSI）。部品が要らない。1 % ほどずれる |
| `crystal` | 外付けの水晶（HSE）。正確 |

既定は `internal` です。V208 と H41x は `crystal` です（V208 の Ethernet は水晶の精度が要り、H41x のボードは USB のために水晶を持つため）。

- 水晶の周波数は決まっています: V00x / M007 は 24 MHz、V103・V20x・V205・V30x・L103・M030 は 8 MHz、V208 は 32 MHz、X305 / X315 は 20 MHz、V407 / V467 と H41x は 25 MHz。違う周波数の水晶が付いた基板では `internal` を選びます。
- 水晶が立たないとき（約 10 ms 待つ）は、止まらずに HSI で同じ周波数を作ります。どちらで動いているかは `CH32RV.getClockSource()` で分かります。
- V208 の 8 MHz の項目と、V407 / V467 の 20 MHz の項目は、`crystal` を選んでも HSI で動きます。
- X033 / X035 には水晶の入力が無いので、このメニューはありません。

### RTC Clock（`rtcclock`）

`time()` を刻む時計のクロックです。RTC のある系列（V103、V20x、V205、V30x、V4x7、L103 / M103、H41x）にあります。

| 項目 | 中身 |
|---|---|
| `internal`（既定） | 石の中の低速の発振器（LSI）。起動時に測って合わせるが、1 日に数分ずれることがある |
| `crystal` | PC14 / PC15 の 32.768 kHz の水晶（LSE）。1 日に数秒以内 |

- 水晶が立たないとき（2 秒待つ）は LSI で動きます。`CH32RV.getRtcClock()` で分かります。
- メニューを変えると、RTC の時刻とバックアップの語は消えます。

[休止と時刻](low-power-and-time.ja.md) も見てください。

### Flash / RAM Split（`ramsplit`）

内蔵の SRAM を、「待ちなしで実行できる flash」と「RAM」に分ける割合です。V303・V307・V317 の大きい型番、V203RB、V208、V407 / V467 にあります。

| 系列 | 選べる割合（flash + RAM。先頭が出荷時） |
|---|---|
| V303 / V307 / V317（RC、VC、WC） | 256 + 64、224 + 96、192 + 128、288 + 32、128 + 192 KB（128 + 192 は新しいロットだけ） |
| V203RB、V208 | 128 + 64、144 + 48、160 + 32 KB |
| V407 / V467（RE、VE、WE） | 512 + 200、576 + 136 KB |

- スケッチの大きさと RAM の上限は、選んだ割合に従います。
- 割合は石のオプションバイトに書かれています。違っていれば、起動時にコアが 1 回だけ書き換えてリセットします。
- 読み出し保護が掛かっている石や、選んだ割合に対応していないロットでは、書き換えずに `setup()` の前で止まります。

## 大きさと速さ

### Optimize（`opt`）

| 項目 | 中身 |
|---|---|
| `oz`（既定） | いちばん小さくする設定（`-Oz` と LTO） |
| `oz_saverestore` | さらに 4〜5 % 小さい。関数呼び出しの多い処理が 7〜9 % 遅くなる |
| `os` | `oz` より約 8 % 大きく、速い |
| `o2`、`o3` | 速さを優先する |
| `oz_nolto` | LTO なし。map や逆アセンブルを、ソースの関数ごとに読みたいとき |

`oz` の LTO は flash を 9〜24 % 減らし、速さは変わりません。デバッガで追うときは、このメニューではなく「デバッグ用に最適化」を使います（[GDB デバッガ](debugger.ja.md)）。

### Floating Point（`float`）

小数を 32 ビット（float）で計算するか 64 ビット（double）で計算するか、`printf` の `%f` を使えるようにするか、を選びます。

| 選び方 | 項目 |
|---|---|
| ふつうはこのまま | `float_printf`（既定）。AVR の Arduino と同じ精度（7 桁ほど）で、`%f` も出る |
| 小数を使わずに `printf` を使う。1 KB でも減らしたい | `float` |
| 緯度経度など、15 桁の精度が要る | `double` か `double_printf` |
| `%e`、`%g`、`sscanf("%f")` が要る | `libc` の付く項目（5〜11 KB 増える） |

小数も `printf` も使わないスケッチは、どれを選んでも同じ大きさです。既定の理由、測った大きさ、C の `printf` との違いは [printf と浮動小数](printf-float.ja.md) にあります。

### parseFloat（`parsefloat`）

`Serial.parseFloat()` の計算の仕方です。既定の `auto` は Floating Point に合わせます。`int` は 11 桁まで正確で小さく、`float` はいちばん小さい代わりに最後の 1 ビットがずれることがあり、`double` はいつも正確です。

### Stack Size（`stack`）

RAM の上の端に確保するスタックの大きさです。既定は RAM の 1/16（512 B〜4 KB、H41x は 16 KB）です。

- 深い再帰や大きなローカル配列があり、`malloc()` や `String` も多く使うスケッチでは、大きくします。確保より深いスタックは、ヒープの中身を黙って壊すためです。
- 大きくした分だけ、ヒープの上限が下がります。RAM が 4 KB 以下の石では、小さくして（384 B）グローバル変数に回せます。
- 足りているかは [Stack Check](#stack-checkstackcheck) で確かめます。

仕組みは [スケッチの組み立て方](sketch-guide.ja.md#6-スタックとヒープの境目) にあります。

## 端子

### USARTn / I2Cn / SPIn（`pin_usart1` など）

シリアル・I2C・SPI ごとに、端子の決め方を選びます。

| 項目 | 中身 |
|---|---|
| Auto（既定） | スケッチで決める。何もしなければ既定の端子、`setPins()` を呼べばその端子 |
| 端子の名前（`TX:PA9, RX:PA10` など） | ビルドで端子を決める。`setPins()` を書かずに端子を変えられ、`setPins()` より小さい（Serial で 0.5〜1 KB、Wire で 28〜100 B） |
| Off | その周辺を使わない。リンクもしない |
| Software（I2C と SPI） | 既定の端子で、ソフトウェアの I2C / SPI（SoftWire、SoftSPI）を使う。小さいが遅い |

- `Serial`、`Serial1`、… は、有効な USART を番号の順に並べた名前です。USART1 を Off にすると、`Serial` は USART2 になります。`Wire` と `SPI` も同じです。
- 項目名に `[debug/strap pin]` とある端子は、書き込みの線や起動の設定に使われています。
- 使わない周辺の分は、同じ種類を 1 つも使わなければ 0 です。1 つでも使うと、ほかの Auto のものが端子の表として残ります（種類ごとに flash 約 200〜300 B）。減らしたいときは Off にします。

端子の選び方は [端子と周辺の基本](pins-and-peripherals.ja.md) にあります。

### Reset Pin（`resetpin`）

リセット端子を、リセットと普通の GPIO のどちらに使うかです。石の設定（オプションバイト）で決まる系列（V00x、M007、X033 / X035、M030、X305 / X315）にあります。

- `keep`（既定）は何もしません。出荷時は、V002〜V006 がリセット、ほかは GPIO です。
- `reset` と `gpio` は、起動時に石の設定と比べ、違えば 1 回だけ書き換えてリセットします。設定は電源を切っても残るので、戻すときは反対の項目で作ったスケッチを書きます。

## 書き込み

### Erase All Flash Before Sketch Upload（`erase`）

- **Disabled（既定）:** スケッチの入る所だけを書き換えます。`CH32RV_FLASH_STORE` や Preferences で保存した内容は残ります。
- **Enabled:** 先に石の flash を全部消します。保存した内容も消えます。H41x の DFU と HID のブートローダーでは使えません（書き込みが断られます）。

### Remove Read Protection Before Sketch Upload（`unprotect`）

- **Disabled（既定）:** 読み出し保護の掛かった石には書かず、`error[target-protected]` で止まります。
- **Enabled:** 保護が掛かっていれば外してから書きます。**外すと flash の中身は全部消えます。** 掛かっていなければ何もしません。

出荷時に保護の掛かった基板があります。最初の書き込みがこのエラーで止まったら Enabled にします（[困ったとき](troubleshooting.ja.md)）。

### Remote Update（`update`）

ネットワークや USB から送られた新しいスケッチに、自分で入れ替わるときの方式です。V20x、V30x、V4x7、H41x にあります。

| 項目 | 使える大きさ | 途中で電源が切れたとき | 前のスケッチ |
|---|---|---|---|
| Off（既定） | flash の全部。ただし更新できるのは、残りに新しいスケッチが入る大きさまで | スケッチが書きかけになる。書き込み直しが要る | 残らない |
| On | 項目名に出る上限まで（受け取り用と前のスケッチの場所も取るため） | 次の起動で続きからやり直す | 残る。新しいスケッチが起動に失敗すると戻る |

更新を受けないスケッチは Off のままにします。離れた場所に置く機器を更新するなら On を選びます。[ネットワークの使い方](networking.ja.md) と [Update](../../libraries/Update/README.ja.md) に使い方があります。

## 調べる・守る

### Core Debug Level（`debuglevel`）

コアと同梱のライブラリが、失敗の理由を `Serial` に出すようにします。既定は None で、大きさは増えません。Error 以上にすると約 2.6〜2.8 KB 増えます。[ログ出力](logging.ja.md) にあります。

### Stack Check（`stackcheck`）

`on` にすると、スタックが確保した範囲の下端に届いたときに、石をリセットします。次の起動で `CH32RV.getResetReason()` が `CH32RVResetReason::Panic` を返すので、原因がスタックだと分かります。`CH32RV.getMinFreeStack()` で残りも読めます。flash を約 80 B、RAM を 4 B 使います。

### Watchdog Auto Start（`wdtautostart`）

ウォッチドッグ（IWDG）を、電源を入れたときから動かすかどうかです。設定は石のオプションバイトに残ります。

- `keep`（既定）は石の設定を変えません。出荷時は「スケッチが `CH32RV.wdtEnable()` を呼んだら動く」です。
- `on` にしたスケッチは、`setup()` の早いうちに `CH32RV.wdtEnable()` で周期を決め、`loop()` で `CH32RV.wdtFeed()` を呼びます。呼ばないと、短い周期（V003 で約 128 ms）でリセットを繰り返します。
- 戻すときは `off` で作ったスケッチを書きます。

M030 にはこのウォッチドッグがありません。

## CH32H415 / H416 / H417 だけのもの

### CPU Core（`core`）

スケッチを動かすコアです。

- **V5F（既定）:** 400 MHz。もう 1 つのコア（V3F、100 MHz）は、`setup1()` と `loop1()` を書くと 2 つ目として動きます。
- **V3F:** 100 MHz。V5F は眠ったままです。

周辺の回路とタイマーは、どちらを選んでも 100 MHz（`CH32RV_HCLK_HZ`）で動きます。[CH32H41x の 2 つのコアを使う](dual-core.ja.md) に使い方があります。

### V5F Branch Erratum（`v5ferratum`）

V5F には、命令の並びによって違う番地へ飛んでしまうエラッタがあります。それを避ける方法を選びます。

| 項目 | 中身 |
|---|---|
| `noc`（既定） | 圧縮命令を使わずにビルドする。コードは約 3 割大きく、速さは約 5 % 落ちる |
| `nlpoff` | 圧縮命令を使い、石の分岐予測の 1 つを止める。速さは約 21 % 落ちる |
| `none` | 避けない。どのスケッチで起きるかは分からないので、ふだんは選ばない |

### VIO18 Supply（`vio18`）

高速な端子の電源（VIO18）の電圧です。既定の `strap` は、基板の XO 端子の配線で決まる電圧のままです。

**この電圧より高い信号をつなぐと、石を傷めます。** 評価ボードでは起動時に 1.2 V なので、対象の端子に 3.3 V の部品をつなぐ前に、このメニューを 3.3 V にします。逆に、VIO18 に 1.8 V の部品をつないだ基板では上げないでください。対象の端子は [系列ごとの対応と制約](../reference/support-status.ja.md#高速な端子の電源vio18) にあります。

## 製品ボードだけのもの

### App Start（`appstart`、WeAct Logic Analyzer V2）

スケッチを置く場所です。このボードには出荷時のファームウェアが入っていて、書き込みもそのブートローダー（IAP）を使います。

- **Slot 2（既定）:** 利用者用の場所です。ロジックアナライザーと USB シリアルは残ります。
- **Slot 0、Slot 1:** それぞれ、出荷時のロジックアナライザー、USB シリアルを上書きします。
- **0x08000000:** 出荷時のブートローダーごと上書きします。このボードでは選びません。
