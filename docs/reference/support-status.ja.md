# 系列ごとの対応と制約

[English](support-status.md)

石を決めた後に、「その系列で気をつけること」を引くページです。クロック・flash・RAM・USB の一覧と選び方は
[石の選び方](../guide/choosing-a-chip.ja.md)、周辺ごとの細かい対応は [ペリフェラル対応表](peripheral-support.ja.md)、
レジスタを自分で触るときの注意は [系列ごとの注意点](chip-caveats.ja.md) にあります。

- [どの系列でも使えるもの](#どの系列でも使えるもの)
- [系列ごとに気をつけること](#系列ごとに気をつけること)
- [flash と RAM の量](#flash-と-ram-の量)
- [高速な端子の電源（VIO18）](#高速な端子の電源vio18)
- [製品ボード](#製品ボード)
- [まだ無い機能](#まだ無い機能)

## どの系列でも使えるもの

CH32V002〜V007、M007、V103、V203、V205、V208、V303、V305、V307、V317、V407、V467、X033、X035、X305、X315、L103、M103、M030、H415、H416、H417 に、
ボードの定義（`Generic <系列>`）があり、次のものが使えます。

- `digitalWrite()`、`attachInterrupt()`、`analogRead()`、`analogWrite()`、`tone()`、`pulseIn()` などの Arduino の関数
- `Serial`、`Wire`（コントローラーとターゲット）、`SPI`、`Servo`、`SoftwareSerial`
- 休止、ウォッチドッグ、リセットの理由、石の ID
- 内蔵フラッシュへの保存（`Preferences`）
- 書き込み、シリアルモニター、デバッガ（WCH-LinkE か OEP のプローブ。V002〜V007 と M007 の書き込みは初代の WCH-Link ではできません）

ライブラリごとの対応は [同梱ライブラリ](libraries.ja.md) にあります。

## 系列ごとに気をつけること

| 系列 | 気をつけること |
|---|---|
| V003 | RAM が 2 KB。書き方に工夫が要る（[スケッチを小さくする](../guide/small-sketch.ja.md)）。`analogRead()` は 10 ビット |
| V002、V004〜V007、M007 | USB が無い。V002〜V006 の PD7 は、出荷時はリセット端子で、GPIO としては使えない（[Reset Pin](../guide/board-menus.ja.md#reset-pinresetpin)） |
| V103 | USB は CPU Clock が 72 か 48 MHz のとき |
| V203 | 型番で使える周辺がかなり違う。Part Number で実際の型番を選ぶ。Ethernet は RB だけ |
| V205 | ロット番号の 5 桁目が 0 の石には USB PD が無い |
| V208、V203RB | Ethernet は CPU Clock を 120 か 60 MHz にし、その間 USB は使えない。CH32V208CBU6 に Ethernet は無い。V208 の Bluetooth LE には対応していない |
| V303 | High Speed の USB と Ethernet は無い |
| V305 | Ethernet は無い |
| V307、V317 | Ethernet には 8 MHz の水晶が要る（ほかの周波数は `ETH.setHseFrequency()` で伝える）。HTTPS は RAM を 96 KB 以上にする |
| V407、V467 | USB は High Speed だけで、水晶（25 MHz）が要る。Ethernet も同じ水晶を使う |
| X033、X035 | オープンドレインの出力が無く、コアが入力と切り替えてまねる。初期のロットではハードウェアの I2C と ADC の一部のチャネルが使えない（[見分け方](chip-caveats.ja.md#ch32x035--x033)）。USB ホストになれるのは X035 の R8T6、C8T6、G8U6、G8R6 |
| X305、X315 | USB は High Speed（X315 はデバイスとして SuperSpeed も）。Full Speed だけの口は無い |
| L103、M103 | CPU Clock が 8 MHz のとき USB は動かない |
| M030 | モーター用のゲートドライバーを内蔵する。端子がモーターの回路につながった基板では、不用意に出力にしない。`lightSleep()` の刻みは約 150 ms |
| H415、H416、H417 | [2 つのコア](../guide/dual-core.ja.md) と、[低い電圧で動く端子](#高速な端子の電源vio18) がある。High Speed の USB の端子（PB8 / PB9）は書き込みの線と同じなので、使っている間はデバッガでつなげない。Ethernet は H417 だけ |

## flash と RAM の量

ビルドの上限は、選んだ [Part Number](../guide/board-menus.ja.md#part-numberpart) に従います。既定の `ANY` は、その系列でいちばん小さい型番の大きさです。

- **V303・V307・V317 の大きい型番、V203RB、V208、V407・V467:** flash と RAM の割合を [Flash / RAM Split](../guide/board-menus.ja.md#flash--ram-splitramsplit) で選べます。V303 の CB と RB、V203 の RB 以外、V407 の KE にも同じメニューが出ますが、効きません（大きさはその型番のもののままです）。
- **X305・X315:** スケッチが使えるのは、待ちなしで読める 192 KB です。石にはその後ろに遅い flash もありますが、スケッチの上限には数えません。
- **H415・H416・H417:** flash のスケッチを、起動時に RAM へ写して実行します。コードと変数の置き場は、CPU Core の選び方で変わります。

| CPU Core | コード | 変数とスタック | ヒープ |
|---|---|---|---|
| V5F（既定） | 専用の速い RAM（128 KB）。あふれた分は共有の RAM（512 KB） | 専用の速い RAM（256 KB） | 共有の RAM |
| V3F | 共有の RAM（512 KB） | 共有の RAM | 共有の RAM |

使っている量の調べ方は [メモリと容量](../guide/memory.ja.md) にあります。

## 高速な端子の電源（VIO18）

CH32H415・H416・H417 の次の端子は、3.3 V ではなく、石の中で作る VIO18 という電源で動きます。

PA13〜PA15、PB0〜PB1、PB10〜PB14、PC0〜PC3、PC6〜PC12、PD0〜PD7、PD9〜PD15、PE0〜PE1、PE7〜PE15、PF0〜PF5、PF11〜PF14

- VIO18 は、起動時には基板の XO 端子の配線で決まる電圧です。評価ボードでは 1.2 V なので、そのままでは High が 3.3 V になりません。
- **入力の上限は VIO18 + 0.3 V です。1.2 V のまま 3.3 V の信号をつなぐと、石を傷めます。** 5 V に耐える端子は、この中にありません。
- 3.3 V の部品をつなぐときは、ツール → [VIO18 Supply](../guide/board-menus.ja.md#vio18-supplyvio18) を 3.3 V にするか、`CH32RV.setVio18Millivolts(3300)` を呼びます。メニューの電圧は `setup()` の前に設定されますが、電源を入れてからそれまでの短い間は、元の電圧のままです。
- VIO18 に 1.8 V の部品をつないだ基板では、上げないでください。
- 高速 ADC（HSADC）で PC0〜PC3 の 0〜3.3 V を測るときも、VIO18 を 3.3 V にします。

## 製品ボード

ボードの一覧に名前で出るものは、端子の名前と書き込みの方法が、その製品に合わせてあります。周辺の使い方は、同じ石の Generic と同じです。

| ボード | 石 | このボードだけのこと |
|---|---|---|
| UIAPduino Pro Micro CH32V003 V1.4 | CH32V003F4U6 | USB から書き込める（[手順](../guide/uiapduino-hid-upload.ja.md)）。基板の番号と `D0`〜 で端子を書ける |
| WeAct CH32V003F4U6 CoreBoard | CH32V003F4U6 | ブートローダーを一度プローブで入れると、USB から書き込める（[入れ方](../../bootloaders/README.ja.md)） |
| WeAct CH32V006F8U6 CoreBoard | CH32V006F8U6 | 同上 |
| Seeed Studio XIAO CH32X035 | CH32X035G8U6 | USB から書き込める。`D0`〜 で端子を書ける。5 V より高い電圧に耐えない基板なので、USB PD のライブラリはビルドエラーにする |
| WeAct Logic Analyzer V2 | CH32H417WEU6 | 出荷時のファームウェアを残し、そのブートローダーで USB から書き込む（[App Start](../guide/board-menus.ja.md#app-startappstartweact-logic-analyzer-v2)）。`D0`〜`D15`、`PIN_BUTTON`、`PIN_RGB_LED`、`PIN_LEVEL_DAC` |

それぞれの例は [libraries/CH32RV/examples/08.Boards](../../libraries/CH32RV/examples/README.ja.md) にあります。

## まだ無い機能

石にはあるが、このコアではまだ使えない主なものです。

- **無線:** V208 の Bluetooth LE。対応の予定はありません。
- **ネットワーク:** 外付けの PHY（100 Mbit/s・1 Gbit/s）、SPI でつなぐ Ethernet、IPv6、V208 の HTTPS。
- **USB:** V407 / V467 の 2 つの口を同時に使うこと、H41x の SuperSpeed の口で USB 2.0 の機器を扱うこと、USB PD で電源と受電を切り替えること。
- **外付けのメモリ:** FSMC / FMC、V467 の内蔵 PSRAM、eMMC の高速モード。
- **バス:** CAN FD、I3C、スマートカード（UART）。
- **ファイルシステム:** 内蔵フラッシュの上には置けません。名前を付けた値は [Preferences](../../libraries/Preferences/README.ja.md)、ファイルは SD カードに保存します。`EEPROM.h` もありません。
- **RTOS:** 同梱していません。仕事を分ける道具は [CH32RVTaskKit](../../libraries/CH32RVTaskKit/README.ja.md) と [CH32RVSyncKit](../../libraries/CH32RVSyncKit/README.ja.md) です。

欲しいものがあれば、[Issue](https://github.com/ch32-riscv-ug/ArduinoCore-CH32RV/issues) で知らせてください。コアを直す人向けの全部の一覧は [未実装の機能](../dev/unimplemented.ja.md) にあります。
