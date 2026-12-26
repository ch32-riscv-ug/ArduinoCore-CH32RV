# examples のビルド規則

[English](examples-build-rules.md)

同梱 examples の profile は [sync_example_profiles.py](../../tools/generate/sync_example_profiles.py) が生成します。
テスト suite やベンチ設定を生成元にしません。

```sh
uv run --no-project python tools/generate/sync_example_profiles.py
uv run --no-project python tools/generate/sync_example_profiles.py --check
```

profile はコンパイル条件の宣言であり、実機検証済み・公開済みなどの状態を示しません。
profile は、boards.txt にあるすべての generic board（系列ごとに 1 つ）から作り、ベンチの有無や検証結果とは独立させます。
ANY の flash/RAM 下限、variant の peripheral capability から要件を満たすものを選び、満たさない系列は理由をコメントで残します。
profile の存在を、その系列の全 part/package/route の動作保証にしません。

example が追加の機能を必要とする場合は .ino に宣言します。

```c
/* requires: USBFS, flash=32K */
```

capability は生成 header の CH32RV_CLKEN_<name>_ADDR に対応します。
`USB_DEVICE` は、CH32RVUsbDevice が動かす USB のコントローラ（USB、USBFS、USBHS、USBHS1、USBHS2）のどれかがあることを表します。
USB デバイスの例は `USBFS` ではなくこれを宣言します（V00x・M007 にはどれも無い）。
USB ホストの例は `USB_HOST` を宣言します。CH32RVUsbHost がドライバーを持つ系列（`CH32RVUsbHostPort.h` が `CH32RV_USB_HOST_STACK 1` を
定義する系列。USBFS か USBHS のホスト）です。
`OPA_PGA` は、内蔵の倍率（PGA）を持つオペアンプがあることを表します（`CH32RV_OPA_LAYOUT` の倍率が 0 でない系列）。
`LOW_POWER_TIMER` は、CH32RVLowPowerTimer の LPTIM（L103 / M103 の LPTIM、H41x の LPTIM1）があることを表します。
flash=/ram= は ANY menu entry に対する下限です。未知の capability/key はエラーにします。

capability の代わりに、variant が `#define` する名前も書けます。pad（`PA4`）、アナログ端子（`A0`）、既定の route
（`CH32RV_SPI1_SCK`）などです。その系列の `variants/<series>/pins_arduino.h` に定義が無ければ外します。
M007 は ADC のチャンネル 0 が外に出ていないので `A0` がありません。

次の capability は、clock enable ではなく次のものから作ります。

- `SERIAL1`：USART / UART が 2 つ以上ある系列（`Serial1` がある）。
- `ETHERNET`：Network ライブラリが `ETH` を持つ系列（`libraries/Network/src/NetworkEthernet.h` が
  `NETWORK_ETHERNET` を定義する系列）。V303 / V305 は variant に ETH_MAC の clock enable がありますが、Ethernet を持ちません。
  品番の指定でだけ `ETH` を持つもの（CH32V203RBT6）は、その系列の ANY の代わりに品番の profile（`ch32v203rbt6`）を作ります。
  ANY のメモリーは全品番の共通部分（V203 は 32K / 10K）で、Ethernet のスタックは入らないためです。逆に
  `!defined(CH32RV_PART_...)` で外した品番（Ethernet の無い CH32V208CBU6）は、ANY の profile に影響しません。
  10M の MAC の系列（V208、V203RB）は、CPU Clock のメニューで最初に Ethernet と書かれた値（120 MHz）でビルドします。
  既定のクロックでは `ETH.begin()` がコンパイル時に false になり、スタックがまるごと消えて、何も試験されないためです。

製品ボードのテンプレートのように特定の板だけのための example は、板を宣言します。代表 board ごとの profile の代わりに、
その fqbn（`ch32-riscv-ug:ch32rv:` より後ろ）の profile を1つだけ作ります。boards.txt に無い板や menu の値はエラーにします。
`default_profile` は、この板を宣言した example にだけ付けます。汎用の example には、どの系列が既定という意味が無いので付けません
（arduino-cli では `-b` か `--profile` で選びます）。

```c
/* board: CH32X035:part=CH32X035F8U6 */
```
silicon capability はコア API の実装範囲や実機設備とは別です。

sketch.yaml は全文生成してソース管理に含めます。
platform version は platform.txt を参照し、依存解決用の index URL を設定します。
テスト対象 core の作業ツリーと、利用者が導入する version 固定 profile の検証は区別します。
生成整合性、compile、相互運用・実機動作の保証範囲は [カバレッジ](test-coverage.ja.md)を参照してください。

## 例を足すときの決まり

- `.ino` は英日それぞれ 1 行の概要から始め、重要な操作・状態遷移・エラー処理を初心者向けに説明する。
  本当に短い注記以外は `// en:` と `// ja:` を別行にする。使い方・配線・長い注意書きは `../README.md` / `../README.ja.md` へ置く。
- README は目的、必要な部品・相手、配線、操作、期待する結果、失敗時に確認する点を日英でそろえる。
  任意の外部ライブラリや PC 側ツールが必要なら導入方法も書き、更新される対応表や内部実装の数値は重複して固定しない。
- 対応する周辺回路・ピン・容量を使うビルド条件と `sketch.yaml` を整備する。
  最小構成でのビルドと実機・相手側の確認を行い、条件付きのものは条件を明記する。
- 新しい例を [例の一覧](../guide/examples.ja.md)（日英の両方）へ追加し、ライブラリの README からもたどれるようにする。
- 成功だけでなく、入力なし・相手不在・時間切れ・再接続・バッファ満杯など、その例に関係する失敗を扱う。
- 製品ボード別のテンプレート（`libraries/CH32RV/examples/08.Boards/*`）は、`board:` の宣言でその板だけビルドする。板が増えたら同じ形で足す。
- コアに同梱しないライブラリを使う例は、`.ino` に `/* libraries: U8g2 */` のように名前だけを書く。版は例の `sketch.yaml` の
  `libraries:`（`- U8g2 (2.36.19)`）だけに持ち、生成器はそれを全部のプロファイルにそろえる。新しく使うライブラリは、どれか 1 つの
  プロファイルに `- 名前 (版)` を書いてから生成し直す。arduino-cli がその版を入れてからビルドする（IDE・`build_examples.py`・CI
  とも）。版を上げるときは `sketch.yaml` の全部のプロファイルを書き換え（`arduino-sketch-tool check` で上げてもよい）、ビルドして確かめる。CI の一括
  ビルド（`build_examples.py`）は作業ツリーのコアを `-b` でビルドするので、その版をその作業場所に入れてからビルドする。警告での失敗（`--fail-on-warning`）は、そうして入れた外部のライブラリの中の警告を
  数えない（U8g2 2.36.19 の `u8x8_d_st7301.c` など。直せるのは作者だけ）。コアと同梱のライブラリの警告は今までどおり失敗にする。
