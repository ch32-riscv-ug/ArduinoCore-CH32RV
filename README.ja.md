# ArduinoCore-CH32RV

[English](README.md)

WCH CH32 RISC-V マイコン向けの、コミュニティ管理による Arduino コアです。
WCH の公式プロジェクトではありません。

## インストール

Arduino IDE の「ファイル → 基本設定 → 追加のボードマネージャの URL」に次を追加し、
ボードマネージャから「CH32 RISC-V」をインストールします。

```text
https://ch32-riscv-ug.github.io/ArduinoCore-CH32RV/package_ch32-riscv-ug_index.json
```

arduino-cli では、URL を設定に登録してからインストールします。登録しておくと、あとで `arduino-cli core update-index` と
`arduino-cli core upgrade` で新しい版に上がります（`core install --additional-urls ...` だとその 1 回だけ効くので、上がりません）。

```sh
arduino-cli config add board_manager.additional_urls https://ch32-riscv-ug.github.io/ArduinoCore-CH32RV/package_ch32-riscv-ug_index.json
arduino-cli core update-index
arduino-cli core install ch32-riscv-ug:ch32rv
```

toolchain（ch32-riscv-ug/ch32rv-toolchain：clang と lld、picolibc、compiler-rt、libc++、GDB）と書き込みツール `ch32rv` も一緒にインストールされます。書き込み時は IDE の port で
WCH-Link、OEP probe、または対応ボードのブートローダを選び、「書き込み」を実行します。

**Linux では、最初に一度 udev のルールを入れます。** 入れないと、WCH-Link や OEP probe を開く権限が無く、port の一覧に
出なかったり、書き込みやモニターが `permission denied` で失敗したりします。ボードマネージャでのインストールの出力と、
権限で失敗したときの `ch32rv` のエラーに、打つ手順（その環境の絶対パス入り）がそのまま出ます。手で打つときは次のとおりです
（`<version>` は入った `ch32rv` の版）。

```sh
~/.arduino15/packages/ch32-riscv-ug/tools/ch32rv/<version>/ch32rv doctor --emit-udev | sudo tee /etc/udev/rules.d/60-ch32rv.rules
sudo udevadm control --reload-rules && sudo udevadm trigger
```

そのあと probe を抜き差しします。

**sketch.yaml の profile だけで使う場合（ボードマネージャで入れない場合）:** ビルド、書き込み、モニターは動きますが、
arduino-cli は profile で入れた platform の port の検出を起動しないので、`wchlink://`・`oep://` の port が一覧に出ません
（`-p wchlink://<serial> -l wchlink` のように port と protocol を指定すれば使えます）。udev の案内も出ません。
Arduino IDE で使うときや、port を一覧から選ぶときは、ボードマネージャでインストールしてください。

系列ごとのビルド、書き込みの実装範囲は
[系列ごとの実装範囲](docs/reference/support-status.ja.md) を参照してください。

## 最初の書き込み

1. **ボードを選ぶ。** ツール > ボード > CH32 RISC-V から、製品のボード（UIAPduino Pro Micro CH32V003 V1.4、WeAct CH32V003F4U6 / CH32V006F8U6 CoreBoard、Seeed Studio XIAO CH32X035）か、石の系列の
   Generic（`Generic CH32V003` など）を選びます。Part Number は `ANY` のままで、その系列のどの品にも載ります。
2. **プローブをつなぐ。** WCH-LinkE と石の GND・3V3 と、デバッグの線（V002〜V004 は PD1 の 1 本、ほかは SWDIO / SWCLK。
   系列ごとの端子は [書き込み経路](docs/guide/upload-routes.ja.md) の「デバッグ線」）をつなぎ、ツール > ポートで `wchlink://...` を選びます
   （OEP probe は `oep://...`）。プローブを使わない USB の書き込み（UIAPduino、WeAct の CH32V00x CoreBoard、X035 などの BOOT キー）も同じ文書にあります。
3. **例を書き込む。** ファイル > スケッチ例 > CH32RV > 01.Basics > Blink を開いて書き込みます。Generic のボードは LED の端子を
   知らないので、スケッチの先頭に `#define LED_BUILTIN PA1`（LED をつないだ端子）を足します。
4. **出力を見る。** `Serial` の出力は、同じ `wchlink://...` のポートでシリアルモニタを開くと見えます（LinkE の UART。TX / RX の線が
   要ります）。石の側の既定の端子は、たとえば V00x が PD5（TX）/ PD6（RX）、V20x・V30x が PA9 / PA10、X035 が PB10 / PB11 です。
   品によって変わるので、正確には選んだ系列の variant の `pins_arduino.h`（`CH32RV_SERIAL1_TX` / `_RX`）を見てください。
   線を足さずに見る方法は [デバッグ出力](docs/guide/debug-output.ja.md)。

止まったときは [困ったとき](docs/guide/troubleshooting.ja.md)（読み出し保護、BOOT キー、Linux の権限、デバッグの端子を手放したとき）。

## 設計上の前提

- 対象は CH32 の RISC-V 系列です。Arm 系の CH32F と無線 SoC は扱いません。
- Arduino API の基盤には固定した ArduinoCore-API 1.5.2 を使用します。
- startup、CRT、vector table、linker script と周辺機能の実装はこのプロジェクトが所有します。
- 型番、メモリ、pin、割り込み等のデータは `ch32-device-data` の固定 revision から生成します。
- 通常ビルドはネットワークへアクセスせず、生成物を使用します。
- コアはベアメタルです。RTOS は同梱しません。
- 書き込みと monitor は同梱の `ch32rv` に一本化します。

判断理由は [ADR](docs/adr/README.ja.md) に、利用者が必要な有効な仕様だけを記録しています。

## ビルドメニュー

書き込みは既定のままで通ります。下の表は、クロックや大きさ、端子の決め方を変えたくなったときに見てください。

| メニュー | 既定 | 内容 |
|---|---|---|
| Part Number (`part`) | `ANY` | 型番。`ANY` は系列内の最小 flash/RAM を宣言するため、同じ系列のどの型番にも載せられる |
| CPU Clock (`clock`) | 系列ごと | システムクロック。項目名に周波数と、その周波数で使えるもの（USB、Ethernet）を書いてある。既定は V20x / V30x が 144 MHz、V205 が 160 MHz、V407 / V467 が 200 MHz、X305 / X315 が 240 MHz、H41x が V5F 400 MHz / V3F 100 MHz、L103 / M103 が 96 MHz、V103・M030 が 72 MHz、X035・V00x が 48 MHz。APB の分周は項目ごとにコアが決め（ADC と I2C の上限に収める）、Serial・SPI・Wire・タイマーはそれぞれのバスのクロックで計算する。V208 / V203RB の Ethernet は `120MHz` か `60MHz (Ethernet, no USB)` を選ぶ（ほかの項目で `ETH.begin()` を呼ぶとビルドエラー）。X035 の 8 MHz は ADC のクロックがデータシートの下限（3 MHz）に届かないので「no ADC」で、`analogRead()` などを呼ぶとビルドエラーになる。H41x の項目は V5F と V3F（HCLK）の 2 つの周波数を並べたもので、どちらが `F_CPU` になるかは CPU Core で決まる（EVT にある設定だけを出す）。いまのクロックは `getCpuFrequencyMhz()` / `getApbFrequency()`（arduino-esp32 と同じ）で取れる。実行中に変える API は無い |
| CPU Core (`core`) | `v5f` | H41x でスケッチを動かすコア。クロックは CPU Clock の項目の 2 つの数（既定は V5F 400 MHz、V3F 100 MHz）。V3F のとき、V5F は眠ったまま。周辺の回路とタイマーはどちらでも HCLK（V3F のクロック）で動き、`F_CPU` はスケッチのコアのクロック、`CH32RV_HCLK_HZ` は HCLK。V5F では `csrr mcycle` が例外になるので、時間は `micros()` で測る。デバッガで V5F を見るときは `ch32rv --core 1 dbg ...`、終わったら `dbg resume --all` で両方のコアを走らせる（[CH32H417 のコアの組み方](docs/dev/h417-cores.ja.md)）。V5F のとき、V3F は 2 つ目のコアとして使える: スケッチの `setup1()` / `loop1()`、または `CH32RV.startV3F()`（[libraries/CH32RV](libraries/CH32RV/README.ja.md)、例 DualCoreV3F） |
| V5F Branch Erratum (`v5ferratum`) | `noc` | H41x の V5F の分岐予測（next-line prediction）は、4 バイト境界から 2 バイトずれた 32 ビット命令の上半分を、16 ビットのジャンプと読んで飛ぶことがある（ほかの行の 16 ビットのジャンプの記録が当たるとき。どのビルドで起きるかは配置しだいで、起きるビルドでは毎回起きる）。`noc` は V5F の -march から圧縮命令（C）と XW を外し、スケッチ・コア・ライブラリ・アセンブラ・ツールチェーンのランタイムを全部圧縮命令なしで作って、予測は使う（コードは約 3 割大きく、CoreMark は約 5 % 遅い）。`nlpoff` は圧縮命令のまま予測を止める（CoreMark は約 21 % 遅い）。`none` は何もしない（危険）。V3F（CPU Core の `v3f`）には効かない |
| Clock Source (`clocksrc`) | `internal`（V208・H41x は `crystal`） | `internal` は石の中の発振器（HSI）。`crystal` にすると、CPU Clock の同じ周波数を外付けの水晶（HSE）から作る。水晶の周波数は EVT の前提のもの（V00x 24 MHz、V103 / V20x / V205 / V30x / L103 / M030 8 MHz、X305 / X315 20 MHz、V407 / V467 25 MHz。EVT の回路図の Y1 も同じ）。V208 は 32 MHz で、10BASE-T が水晶の精度（±100 ppm）を求めるので `crystal` を既定にした。HSI は規格の外（8 MHz の項目は PLL を使わず HSI のまま）。起動時に水晶が立たなければ（1〜2.5 ms で立つところを約 10 ms 待つ）、止まらずに HSI で同じ周波数を作る。どちらで動いているかは `CH32RV.getClockSource()` で分かる。USB HS と Ethernet の HSE の周波数の既定も、このメニューの値になる。H41x は 25 MHz で `crystal` が既定（どのボードも USB のために水晶を持ち、HSI の約 1% のずれが UHSIF や HSADC の速さにそのまま出ていた。H417 で確認）。X3x5 と V4x7 は EVT の HSE の設定の手順をそのまま使う（X3x5 の PLL は USBHS の PLL、V4x7 の 60 / 120 MHz は水晶からの USBHS の PLL で作る）。V4x7 の 20 MHz は水晶（25 MHz）と周波数が違うので HSI のまま。M030・X3x5・V4x7 の HSE はビルドだけで、実機では未確認 |
| Optimize (`opt`) | `oz` | `-Oz` に LTO。いちばん小さい（LTO で flash が 9〜24% 減り、速さは同じ。X035 で実測）。`os`（`-Os`）は約 8% 大きく、そのぶん速い（L103 の 8 MHz で、割り込みを含む区間が 55 µs から 40 µs）。`o2`（`-O2`）と `o3`（`-O3`）は速さを優先する。`oz_saverestore` は `-msave-restore` も足してさらに 4〜5% 減るが、関数呼び出しの多い処理（楕円曲線暗号など）が 7〜9% 遅くなる。`oz_nolto` は LTO なし |
| Floating Point (`float`) | `float_printf` | 浮動小数を double と float のどちらで計算するか、printf の `%f`、picolibc の printf / scanf の浮動小数 |
| parseFloat (`parsefloat`) | `auto` | `Serial.parseFloat()` の計算。`auto` は Floating Point に合わせる（Float なら整数、Double なら double） |
| USART1〜10、I2C1〜2、SPI1〜3（`pin_usartN`、`pin_i2cN`、`pin_spiN`） | `auto` | その周辺の端子の決め方（Arduino IDE 2 はメニューを ID の順に並べるので、頭をそろえてまとめた）。Auto は `begin()` で決める（既定の端子か、`setPins()` で選んだもの）。端子の名前の項目（`pa9_pa10` は TX PA9・RX PA10。役割はラベルの順）は、端子をビルドで決める（既定でない端子を使うとき、`setPins()` より Serial で 472〜1028 B、Wire で 28〜100 B 小さい）。Off（`off`）はその周辺をリンクしない。スケッチが名前を使わない Auto のインスタンスは、同じ種類を 1 つも使わなければ費用 0。1 つでも使うと（Serial、Wire、SPI）、ほかの Auto のインスタンスは `setPins()` や端子つきの `begin()` で移れる先として表が残り、種類ごとに flash 約 200〜300 B と RAM 数バイト（X035 の残り 3 つの USART で 276 B / 20 B、V203 の I2C2 で 292 B、V307 の SPI2 / SPI3 で 216 B）。`Serial`、`Serial1`… の名前は、有効な周辺を番号順に並べたものなので、Off にすると後ろの名前が詰まる。I2C と SPI の Software は、その名前（`Wire`、`SPI`…）を、その周辺の既定の端子の SoftWire / SoftSPI にする（周辺の回路はリンクしない。V003 の Wire の例で 2996 B、ハードの I2C は 4008 B） |
| Flash / RAM Split (`ramsplit`) | `256k_64k` / `128k_64k` / `512k_200k`（工場出荷） | SRAM を、待ちなしの flash の写しと RAM に分ける割合。V303 / V305 / V307 / V317（320 KB、5 通り）、V203RB と V208（flash 128 / 144 / 160 KB、192 KB の残りが RAM）、V407 / V467 の RET6・VET6・WEU6（512 KB + 200 KB か 576 KB + 136 KB）（[系列ごとの実装範囲](docs/reference/support-status.ja.md)）。工場出荷でない値は、起動時にコアがオプションバイトを書き換える |
| VIO18 Supply (`vio18`) | `strap` | H41x の VIO18 の電圧。`strap` は基板の XO の strap のまま。ほかは起動時にコアが設定する |
| Reset Pin (`resetpin`) | `keep`（チップの設定） | リセット端子をオプションバイトで決める系列（V002〜V006 は出荷時にリセット、V007・M007・X033・X035・M030・X305・X315 は GPIO）。`keep` は何もせず、チップはそのときの設定のまま。`reset` と `gpio` は、出荷時の値の側も含めて、起動時にコアがオプションバイトを比べ、違えば一度だけ書き換えてリセットする（V003 で 276 B 増える）。ほかのスケッチや ch32rv で変えたチップも、その項目で作ったスケッチで戻る。XIAO CH32X035 にはメニューが無い（石のこのパッケージにリセット端子が無い） |
| Watchdog Auto Start (`wdtautostart`) | `keep`（チップの設定） | IWDG が電源投入で自分で動き出す（`on`）か、スケッチが `wdtEnable()` を呼んだときだけ動く（`off`、工場出荷）か。設定はオプションバイトの IWDG_SW で、フラッシュにあり電源を切っても残る。`off` と `on` はどちらも起動時にオプションバイトを比べて書き換える（V003 で 264 B 増える。Reset Pin も選ぶときは、書き換えのコードを共にするので 80 B）。`keep` は何もしない。V00x、M007、X03x、X3x5、V103、V20x、V205、V30x、L103 / M103、V407 / V467、H41x |
| Erase All Flash Before Sketch Upload (`erase`) | `none` | 書き込みの前にフラッシュ全体を消すか。Disabled（`none`）はスケッチのページを書き換え、ほかは残す。`CH32RV_FLASH_STORE` で確保した末尾も残る（ch32rv が退避して書き戻す。V003 の 16 KB で約 0.8 秒、V307 の 96 KB で約 1 秒増える）。Enabled（`all`）は先にチップ全体を消す。H41x の DFU では Enabled を選ぶと書き込みが断られる。UIAPduino にはメニューが無い（HID だけで書く） |
| Remove Read Protection Before Sketch Upload (`unprotect`) | `none` | 読み出し保護を外して書くか。Disabled（`none`）は保護されたチップに書かず、ch32rv が書く前に `error[target-protected]` で止まる（exit 21）。Enabled（`remove`）は `--unprotect` を渡し、保護が掛かっていれば外してから書く。外すとコードの flash が全部消える（`CH32RV_FLASH_STORE` の保存も）。掛かっていなければ何もしない。出荷時に保護された板がある（PPVision CH32X035）。最初の書き込みがこのエラーで止まったら Enabled にする。[書き込み経路](docs/guide/upload-routes.ja.md) |
| Core Debug Level (`debuglevel`) | `none` | コア・同梱のライブラリ・スケッチの `log_e()` 〜 `log_v()` のどれを入れるか（arduino-esp32 と同じメニューと書式）。None は全部消える。Error 以上は printf が入る（約 2.6〜2.8 KB）。出力先は最後に `begin()` した Serial 系、または `setDebugOutput(true)` で固定した口。[ログ出力（log_e 〜 log_v）](docs/guide/logging.ja.md) |
| Stack Size (`stack`) | RAM の 1/16（512 B〜4 KB、H41x は 16 KB） | id は `512b`、`1k`、`2k`…。リンカーがヒープの上に確保するスタック。ヒープは確保の下端まで伸ばせるので、確保より深いスタックはヒープの上端を黙って壊す（H417 の OEP プローブのファームが 2 KB で壊れた）。深い再帰や大きなローカル配列を使い、ヒープも大きく使うスケッチは、ここで大きくする。選べるのは 512 B から RAM の 1/4 まで（64 KB まで）。RAM が 4 KB 以下の石（V002・V003・V006・UIAPduino）は 384 B も選べ、大きなデータをグローバル変数に置くスケッチは予約を減らしてグローバル変数に回せる（V003 で、Serial の print・printf は約 280 B、float の printf は約 320 B、SerialSoftUSB は約 340 B 使う。Stack Check で確かめる）。大きくした分だけヒープの上限が下がる |
| Stack Check (`stackcheck`) | `off` | `on`（Reset on overflow）にすると、`setup()` の前にスタックの確保を決まった値で塗り、SysTick が 1 ms ごとに確保の下端 64 バイトを調べる。スタックがそこに届いたらリセットし、次の起動の `CH32RV.getResetReason()` は `CH32RVResetReason::Panic`（ESP32 の `ESP_RST_PANIC`）。`CH32RV.getMinFreeStack()` も使えるようになる。flash 76〜84 B、RAM 4 B。既定が off なのは、確保を超えてもヒープの空きの上で動いていたスケッチがリセットするようになるため（[スケッチの組み立て方](docs/guide/sketch-guide.ja.md) の 6） |

printf の系統（`Serial.printf`、`printf`、`sprintf`、`snprintf`）、`Serial.print(float)`、`String(float)` はコアの書式化で動きます。
既定（`float_printf`）は AVR と同じく float で計算し、printf の `%f` も出します。小数を表示するスケッチは、double で計算するより約 2〜2.5 KB 小さくなります（V003、X035、V307）。
15 桁の精度が要るとき（GPS の緯度経度など）は `double` / `double_printf` を選びます。小数を使わずに printf を使うときは、`%f` なしの `float` で約 1 KB 小さくなります。FPU のない系列では、小数の表示に soft-float を使いません（float の計算を値のビットに対して行います）。
小数も printf も使わなければ、どの選択肢でも大きさは同じです。
`strftime()`、`gmtime_r()`、`localtime_r()`、`mktime()`、`tzset()` もコアのもので、出す文字は newlib 4.5 と同じです。
`Serial.parseFloat()` の計算は、parseFloat のメニューで、double（`double`：いちばん近い float）、整数（`int`：11 桁までいちばん近い float、double の計算なし）、float（`float`：いちばん小さいが、最後の 1 ビットがずれることがある）から選べます。
選択肢と費用、C との違いは [printf と浮動小数](docs/guide/printf-float.ja.md) にあります。

## リポジトリ構成

リポジトリのルートが Arduino platform ディレクトリです。

```text
platform.txt          ビルド、書き込み、monitor、debug の recipe
boards.txt            生成物。手編集禁止
cores/arduino/        コア本体と ArduinoCore-API の固定コピー
variants/             pin 定義と linker script。生成物
libraries/            同梱ライブラリと examples
bootloaders/          ソフトウェアの USB の板の HID ブートローダーの像（UIAPduino、rv003usb。比べ方は bootloaders/README.ja.md）
debug/                デバッガの設定（OpenOCD の cfg、SVD）
tools/generate/       ch32-device-data からの生成
tools/index/          Board Manager 配布物の生成
tools/vendor/         第三者ソースの固定内容を検証するツール
vendor/               上流 revision、hash、license の lock file
docs/                 現行仕様、利用手順、ADR
tests/                試験: 実機不要の検査（unit、platform）と、ベンチの実機の試験（run_hardware.py、instrumented）
```

Board Manager の配布物は allowlist 方式で作られます。正確な対象は
`tools/index/gen_index.py` の `PLATFORM_ENTRIES` が正本です。

## ドキュメント

- [ドキュメント一覧](docs/README.ja.md)
- [困ったとき](docs/guide/troubleshooting.ja.md)（読み出し保護、BOOT と WAIT_FOR_BOOT、Linux の権限、デバッグの端子を手放した後、UIAPduino）
- [サンプルスケッチ案内](docs/guide/examples.ja.md)（目的から例を選び、配線・API・改造時の注意を確認）
- [スケッチの組み立て方](docs/guide/sketch-guide.ja.md)（割り込み、待たない書き方、callback。Blink の次に読む）
- [系列ごとの実装範囲](docs/reference/support-status.ja.md)
- [ペリフェラル対応状況](docs/reference/peripheral-support.ja.md)
- [USB Device・Host・PD とサンプルの使い方](docs/guide/usb.ja.md)
- [デバッグ出力](docs/guide/debug-output.ja.md)
- [デバッガ](docs/guide/debugger.ja.md)
- [ログ出力（log_e 〜 log_v）](docs/guide/logging.ja.md)
- [スケッチを小さくする](docs/guide/small-sketch.ja.md)（メニュー・出力の経路・書き方。測った大きさつき）
- [メモリと容量](docs/guide/memory.ja.md)（石が持つ量・リンクした量・ヒープとスタック）
- [フラッシュ使用量の調べ方](docs/guide/flash-size.ja.md)
- [設計判断](docs/adr/README.ja.md)

## ライセンス

本プロジェクトが作成したコードと文書は [MIT License](LICENSE) です。
第三者成果物には各成果物のライセンスが適用されます。

| path | 由来 | ライセンス |
|---|---|---|
| `cores/arduino/api/` | ArduinoCore-API 1.5.2 | LGPL-2.1-or-later |
| `libraries/FS/src/fatfs/` | FatFs R0.16 と作者の patch 1・2 | FatFs の license（1 条項の BSD 相当） |
| `libraries/Network/src/lwip-src/`、`lwip/`、`netif/`（そのヘッダー） | lwIP 2.2.1 | BSD-3-Clause |
| `libraries/NetworkClientSecure/src/mbedtls-src/`、`mbedtls/`、`psa/`、`tf-psa-crypto/`（そのヘッダー）、`extras/mbedtls-config-check/` | Mbed TLS 4.1.1 | Apache-2.0 または GPL-2.0-or-later |
| `libraries/CH32RVUsbHost/src/CH32RVUsbHostCdc.cpp` の USB シリアルチップの手順 | TinyUSB の cdc_host.c（Linux のドライバ由来）を書き直したもの | MIT |
| `bootloaders/uiapduino/`（UIAPduino のブートローダーの像 3 つとパッチ） | UIAP の rv003usb のフォーク（YuukiUmeta-UIAP/rv003usb 7ae2940）: 出荷時の V1.41、変更版、それにパッチを当てた softreboot | MIT（`LICENSE.rv003usb`） |
| `bootloaders/rv003usb/`（rv003usb のブートローダーの像 3 つとパッチ） | rv003usb 7f78d7b5 の bootloader / bootloader_v006（ch32fun a8242046） | MIT（`LICENSE.rv003usb`） |

固定 revision とファイル hash は `vendor/*.lock.toml` に記録し、検証ツールで一致を確認します。
