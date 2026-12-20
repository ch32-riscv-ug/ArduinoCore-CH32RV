# 系列ごとの実装範囲

[English](support-status.md)

全系列を `Generic <SERIES>` として build でき、同梱の `ch32rv` で書き込めます。
「実装済（未検証）」は、ch32rv が同じ family の手順で書き込みますが、その系列では実機で確認していないものです。
経路別、probe 別の対応は [書き込み経路](../guide/upload-routes.ja.md) を参照してください。

| 系列 | build | upload |
|---|---|---|
| CH32V002 | 実装済 | 実装済 |
| CH32V003 | 実装済 | 実装済 |
| CH32V004 | 実装済 | 実装済 |
| CH32V005 | 実装済 | 実装済 |
| CH32V006 | 実装済 | 実装済 |
| CH32V007 | 実装済 | 実装済 |
| CH32M007 | 実装済 | 実装済 |
| CH32V103 | 実装済 | 実装済 |
| CH32V203 | 実装済 | 実装済 |
| CH32V208 | 実装済 | 実装済 |
| CH32V303 | 実装済 | 実装済 |
| CH32V305 | 実装済 | 実装済 |
| CH32V307 | 実装済 | 実装済 |
| CH32V317 | 実装済 | 実装済 |
| CH32X033 | 実装済 | 実装済 |
| CH32X035 | 実装済 | 実装済 |
| CH32L103 | 実装済 | 実装済 |
| CH32M103 | 実装済 | 実装済（未検証） |
| CH32V205 | 実装済 | 実装済 |
| CH32V407 | 実装済 | 実装済（OEP で確認） |
| CH32V467 | 実装済 | 実装済（未検証） |
| CH32X305 | 実装済 | 実装済（未検証） |
| CH32X315 | 実装済 | 実装済 |
| CH32M030 | 実装済 | 実装済（OEP で確認） |
| CH32H415 | 実装済 | 実装済（未検証） |
| CH32H416 | 実装済 | 実装済（未検証） |
| CH32H417 | 実装済 | 実装済（LinkE、DFU） |

## 製品ボード固有機能

CH32X315 の書込み対象は zero-wait Flash の 192 KiB です。
追加の nonzero-wait 領域を合わせた物理容量を upload.maximum_size に使用しません。
upload の実装と、Arduino の周辺 API・各接続経路の実機検証範囲は別です。

CH32V303 / V307 / V317 の RC・VC・WC・SC は、ボードメニューの **Flash / RAM Split** で、
内蔵の SRAM 320 KiB を、Flash の写し（待ちなしで実行する分）と RAM に分ける割合を選べます。
選べる分け方は次の 5 つで、既定は出荷時の 256 KiB + 64 KiB です。

- 288 KiB + 32 KiB
- 256 KiB + 64 KiB
- 224 KiB + 96 KiB
- 192 KiB + 128 KiB
- 128 KiB + 192 KiB（新しいロットだけ）

- リンカースクリプトと upload.maximum_size / maximum_data_size は、メニューの分け方に従います。
- チップの分け方は、オプションバイト USER の [7:5] で決まります。起動時に、コア（ch32rv_option_user.c）がメニューの分け方と比べます。
  違っていれば、ほかのオプションバイトはそのままにして USER だけを書き換え、リセットします。
  書き換えは分け方を変えたあとの最初の 1 回だけで、2 回目からは比べるだけです。
- 読み出し保護がかかっているチップは書き換えません。オプションバイトが既にメニューの値なのにチップが違う分け方で動く場合
  （128 KiB + 192 KiB に対応しないロット）も書き換えません。どちらの場合も、その場で止まります。
- CBT6 / RBT6（V303）には、この分け方がありません。メニューは表示されますが、リンカースクリプトと上限はその型番のもののままです。

CH32V203RB と CH32V208 にも、192 KiB を分ける同じメニューがあります。flash と RAM を 128 KiB + 64 KiB（出荷時）、
144 KiB + 48 KiB、160 KiB + 32 KiB から選び、起動時に同じ USER のビットで合わせます。V203 のボードでは RB にだけ効き、
ほかの V203 の型番はそれぞれのリンカースクリプトと上限のままです。
- TLS（NetworkClientSecure）には、224 KiB + 96 KiB では足りません。192 KiB + 128 KiB にしてください。

CH32H415 / H416 / H417 は V3F コアだけを使います（V5F は起動しません）。
イメージは flash に置き、リセット時に共有 SRAM（0x20100000 からの 512 KiB）へ全体を複製して実行します。
code・data・stack の合計がこの 512 KiB に収まる必要があるので、upload.maximum_size と maximum_data_size はどちらも 512 KiB です。
クロックは HSI×16 の 400 MHz（V5F は停止のまま）で、V3F と HCLK（F_CPU）は 100 MHz です。

**高速端子の電源（VIO18）に注意してください。** PA13〜PA15、PB0〜PB1、PB10〜PB14、PC0〜PC3、PC6〜PC12、
PD0〜PD7、PD9〜PD15、PE0〜PE1、PE7〜PE15、PF0〜PF5、PF11〜PF14 は、チップ内の LDO が作る VIO18 で動きます。

- 起動時の電圧は XO 端子のストラップで決まり、評価ボードでは 1.2 V（実測 1.36 V）です。
  そのため、これらの端子の High は 3.3 V になりません。
- 入力の絶対最大定格は VIO18 + 0.3 V です。どれも 5 V トレラントではありません。
  1.2 V のまま 3.3 V の信号をつなぐと、定格を超えます。
- 変えるには、ボードメニューの **VIO18 Supply**（既定は Hardware default）か、`CH32RV.setVio18Millivolts()`
  （1200 / 1800 / 2500 / 3300）を使います。メニューの値は `setup()` の前に設定されますが、それまでの間は
  ストラップの電圧のままです。
- VIO18 に 1.8 V の部品をつないでいる基板では、上げないでください。
- HSADC の入力（PC0〜PC3）で 0〜3.3 V を測るときは、VIO18 を 3.3 V にします（データシートでは、HSADC を
  使う端子の電源 = VREFP）。

| ボード | 実装範囲 |
|---|---|
| UIAPduino Pro Micro CH32V003 V1.4 | HID bootloader upload。UART / GPIO / ADC / I2C / SPI は Generic CH32V003 の実装を使用 |
| WeAct CH32V003F4U6 CoreBoard | HID bootloader upload（rv003usb）。ほかは Generic CH32V003 の実装を使用 |
| WeAct CH32V006F8U6 CoreBoard | HID bootloader upload（rv003usb、LED が PC4 の像）。ほかは Generic CH32V006 の実装を使用 |
| WeAct Logic Analyzer V2 | CH32H417WEU6。WeAct の IAP（0x08000000 の 24 KB）を残し、App Start で選んだスロット（既定はスロット 2、0x0809E000）にリンクする。端子名 D0〜D15、`PIN_BUTTON`（KEY、PE1）、`PIN_RGB_LED`（WS2812、PC2）、`PIN_LEVEL_DAC`（PA5）。書き込みは WeAct の IAP 経由（IAP の口か動いているスケッチの口、1200 bps の自動リセットで IAP（1a86:fe17）に入る）。ほかは Generic CH32H417 の実装を使用 |

ペリフェラル単位の実装範囲は [ペリフェラル対応表(family別)](peripheral-support.ja.md) を参照してください。

CH32V407 / V467 の RET6・VET6・WEU6 も、同じメニューで 2 通りに分けられます。オプションバイト USER の bit 6（RAM_CODE_MOD、RM p.587）で決まり、既定は出荷時の 512 KB + 200 KB です。

- 512 KB + 200 KB（工場出荷）
- 576 KB + 136 KB

書き換えの仕組みは V30x と同じです。KEU6（480 KB）には、この分け方がありません。
