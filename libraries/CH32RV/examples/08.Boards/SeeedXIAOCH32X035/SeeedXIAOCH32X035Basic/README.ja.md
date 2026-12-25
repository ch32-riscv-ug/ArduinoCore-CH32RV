# SeeedXIAOCH32X035Basic

[English](README.md)

Seeed Studio XIAO CH32X035 のいちばん小さい出発点です。LED を点滅させ、RGB LED の色を 1 秒ごとに変え、電池の電圧を USB-C の
USB シリアル（`SerialUSB`）へ出します。USB ケーブル 1 本で書き込んで、出力まで見られます。

## 必要なものと配線

XIAO CH32X035 と USB-C ケーブルだけです。ボードは「Seeed Studio XIAO CH32X035」を選びます。電池はなくても動きます
（そのとき表示する電圧に意味はありません）。

## 書き込み

チップに入っている USB のブートローダー（factory USB ISP）で書きます。**出荷時に入っている TinyUF2 は消え**、スケッチは 62 KB を
全部使えます。UF2 のドライブに戻すには、Seeed の「XIAO CH32X035 Bootloader Recovery Kit」で書き直します。

- **最初の 1 回:** port に `ch32rv-bootloader://WAIT_FOR_BOOT` を選んで「書き込み」を押し、待ちに入ってから、B（BOOT）ボタンを
  押したまま USB をつなぎます。電池をつないでいるときは外しておきます（電源が切れないと入りません）。
- **2 回目から:** このスケッチが動いていれば、port の一覧に出る `ch32rv-app://...` か、USB のシリアルポートを選んで「書き込み」を
  押すだけです。
- **USB を動かさないスケッチを書いた後:** 次の書き込みは、また最初の手順（B ボタン）になります。

詳しくは [書き込み経路](../../../../../../docs/guide/upload-routes.ja.md) を見てください。

## 操作と期待する結果

LED が 1 秒ごとについたり消えたりし、RGB LED が赤・緑・青と変わります。シリアルモニターで USB のシリアルポートを開くと、
`hello from XIAO CH32X035, battery 4012 mV` のような行が 1 秒ごとに出ます。R ボタンを押して離すと、スケッチが最初から始まります。

R はチップのリセット端子ではなく GPIO（PB12）につながっています。押したら再起動させたいスケッチは、この例のように自分で読みます。

## 基板の端子

| 機能 | 名前 | 端子 | 注意 |
|---|---|---|---|
| 番号 0〜10 | D0〜D10 | PA0、PA1、PA2、PA3、PC19、PC18、PB10、PB11、PA5、PA6、PA7 | 基板のふち |
| 番号 11〜17 | D11〜D17 | PC3、PB0、PB3、PB4、PB1、PB6、PB7 | 裏のテストポイント |
| アナログ | A0〜A5 | PA0〜PA3、PC3（D11）、PB0（D12） | D8、D9、D10、D15 も `analogRead()` で読める |
| UART（`Serial`） | TX、RX | D6 / PB10、D7 / PB11 | USART1 |
| I2C（`Wire`） | SDA、SCL | D4 / PC19、D5 / PC18 | デバッグの端子と兼用。`Wire.begin()` が自動で I2C に切り替える。その後は、次のリセットまでデバッガーをつなげない |
| SPI | SCK、MISO、MOSI、SS | D8 / PA5、D9 / PA6、D10 / PA7、D13 / PB3 | SS は通常の GPIO |
| LED | `LED_BUILTIN` | PA4 | Low で点灯 |
| RGB LED | `PIN_NEOPIXEL` | PB8 | WS2812B。`rgbLedWrite()` |
| R ボタン | `USER_BTN` | PB12 | 押すと Low |
| 電池の電圧 | `A6`、`BAT_EN` | PC0、PB9 | `BAT_EN` を High にすると、電池の電圧の半分が A6 に出る |
| USB データ | | D− PC16、D+ PC17 | `SerialUSB` が使う。B ボタンは D+ につながる |

## USB PD は使えません

VBUS につながる部品の耐圧は 5.5 V で、5V 端子は VBUS と直結です。PD で 5 V より高い電圧を取ると、基板とつないだ物が壊れます。
そのため、このボードを選ぶと [CH32RVUsbPd](../../../../../CH32RVUsbPd/README.ja.md) を使うスケッチはビルドエラーになります。5 V は、PD を使わなくても
USB-C から来ます。

**「Generic CH32X035」を選ぶとこの確認が働きません。** この基板には、必ず「Seeed Studio XIAO CH32X035」を選んでください。

## 関連資料

- [スケッチ](SeeedXIAOCH32X035Basic.ino)
- [基本サンプルの準備と一覧](../../../README.ja.md)
- [USB シリアルの例（CH32RVUsbDevice）](../../../../../CH32RVUsbDevice/examples/README.ja.md)
- [Seeed Studio の説明](https://wiki.seeedstudio.com/ja/xiao-ch32x035-getting-started/)
