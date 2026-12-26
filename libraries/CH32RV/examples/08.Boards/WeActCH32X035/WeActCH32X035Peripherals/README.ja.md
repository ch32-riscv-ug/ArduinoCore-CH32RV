# WeActCH32X035Peripherals

[English](README.md)

WeAct CH32X035 Core Board の端子名を明示して、USB・PD・UART 2 本・SPI・ADC・PWM をまとめて使う例です。まず試すなら小さい [WeActCH32X035](../../WeActCH32X035/WeActCH32X035Basic/README.ja.md) から始めます。

## 必要なものと配線

対象基板を用意し、使用する UART・SPI 等をスケッチ冒頭の端子表へ合わせます。USB CDC を使うならデータ接続、PD を試すなら対応電源を使います。

## 書き込み

- **最初の 1 回（手で入れる）:** ポートに `ch32rv-bootloader://WAIT_FOR_BOOT` を選んで「書き込み」を押し、待ちに入ってから、
  DOWNLOAD キーを押したまま USB をつなぎます（factory USB ISP は、書き込みが来ないと約 10 秒でアプリに戻るため、書き込みを
  押した後に入れます）。
- **2 回目から（自動）:** このスケッチは `SerialUSB` を動かすので、ポートの一覧に出る `ch32rv-app://...` か、その USB の
  シリアルポートを選んで「書き込み」を押すだけで、DOWNLOAD キーなしで書けます。
- **USB を動かさないスケッチを書いた後:** 次の書き込みは、また最初の手順（DOWNLOAD キー）になります。自動で書き続けるには、
  スケッチで `CH32RVUsbDevice` の USB（`SerialUSB.begin()` など）を動かしておきます。

詳しくは [WeActCH32X035](../../WeActCH32X035/WeActCH32X035Basic/README.ja.md) と [書き込み経路](../../../../../../docs/guide/upload-routes.ja.md) を見てください。

## 操作と期待する結果

LED と PWM が変化し、`Serial` と接続時の `SerialUSB` へ ADC・PD 等の状態が出ます。不要な機能を一つずつ外して用途へ合わせます。

## API と処理の流れ

UART と SPI は端子を渡して初期化します。USB の通信状態と PD の契約は別に読みます。`status(Print &out)` は同じ表示を UART と CDC の両方へ出すための関数です。

## 改造するときの注意

複数機能の端子競合はスケッチのコメントを確認します。I2C のコメントを有効にするときは、それが置き換える USB またはデバッグ端子の用途を外します。別の X035 基板へそのまま流用せず回路図を照合します。

### 基板の接続と端子の兼用

この雛形の対象は CH32X035F8U6 搭載の WeAct CH32X035 Core Board です。手元の基板 revision の回路図も照合します。

| 機能 | スケッチの端子 | 注意 |
|---|---|---|
| LED | PB12 | High で点灯 |
| `Serial` | TX PA2、RX PA3 | USART2 |
| `Serial1` | TX PB0、RX PB1 | USART4 |
| SPI | SCK PA5、MISO PA6、MOSI PA7、CS PA4 | CS は通常の GPIO |
| ADC | A0 / PA0、A1 / PA1 | 入力電圧をアナログ電源に合わせる |
| PWM | PB11 | UART・SPI・ADC の端子と重ならない配置 |
| USB データ | D− PC16、D+ PC17 | CC 端子とは別 |
| USB PD | CC1 PC14、CC2 PC15 | 契約状態と CDC 通信は別に確認 |
| デバッグ | PC18 / PC19 | 任意の I2C 経路の一つと兼用 |

任意の I2C は一組だけ有効にします。SDA PC18 / SCL PC19 はデバッグ端子の利用と、SDA PC17 / SCL PC16 は USB データと排他です。PC18 / PC19 を使うときは、`Wire.begin()` の前に `CH32RV.releaseDebugPins()` を呼びます（呼ばないと `Wire.begin()` が false を返します。呼んだ後は次のリセットまで WCH-Link や OEP のプローブから接続できないので、書き込みは USB でします）。競合する機能を外してから、`<Wire.h>`、選んだ端子の組、`Wire.begin()` のコメントをそろえて解除します。すべての USART 経路がパッケージに出ているわけではなく、`Serial` を USART1 と決めつけません。

DOWNLOAD キーは基板の工場書き込み入口に関わります。通常のアプリ用ボタンとして扱わず、[書き込み経路](../../../../../../docs/guide/upload-routes.ja.md)に従います。

## 関連資料

- [スケッチ](WeActCH32X035Peripherals.ino)
- [基本サンプルの準備と一覧](../../../README.ja.md)
- [サンプルの案内](../../../../../../docs/guide/examples.ja.md)
- [スケッチの組み立て方](../../../../../../docs/guide/sketch-guide.ja.md)
