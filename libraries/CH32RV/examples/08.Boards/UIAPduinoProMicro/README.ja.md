# UIAPduinoProMicro

[English](README.md)

UIAPduino Pro Micro の LED を、ボードの定義が決める `LED_BUILTIN`（CH32V003 V1.4 では PC0 = 印刷の 2。ほかの石の UIAPduino は自分の LED を決める。V006 の板では PC3）で点滅させます。USB ケーブルだけで書き込めます。

## 必要なものと配線

UIAPduino Pro Micro CH32V003 V1.4 と USB ケーブルだけです。ボードは「UIAPduino Pro Micro CH32V003 V1.4」、port は基板の
USB（HID のブートローダー）を選んで書き込みます。

## 書き込み

- **出荷時のブートローダーでは毎回手で入れます:** port に `ch32rv-bootloader://WAIT_FOR_BOOT` を選んで「書き込み」を押し、
  待ちに入ってから、RESET を押したまま USB をつなぎ、つないだらすぐ離します。ブートローダー（`1209:b803`）が出たところへ
  書きます（[UIAPduino の HID の書き込み](../../../../../docs/uiapduino-hid-upload.ja.md)）。出荷時のブートローダーは RESET の
  端子でのリセットでしか留まらないので、IDE から RESET なしで入れることはできません。
- **自動で書く（RESET なし）には、ブートローダーの更新が要ります:** 例の [SoftUsbBootloader](../../../../CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.ja.md)
  を既定の `IMAGE`（`image_uiapduino_softreboot`）のまま 1 回書き込み（このときは上の手順）、ブートローダーをこのコアのもの（softreboot）に
  入れ替えます（デバッグプローブがあれば、ツール > ブートローダを書き込むでも入ります）。そのうえで、動いているスケッチが
  [SerialSoftUSB](../../../../CH32RVSoftUsbDevice/README.ja.md) を動かしていれば、port に出る `ch32rv-hid://<USB の位置>`
  「HID serial」を選んで「書き込み」を押すだけで書けます（ch32rv がスケッチにブートローダーへ入るよう頼み、そのまま書く）。
- **このスケッチは USB を動かしません。** ブートローダーを更新しても、このスケッチが動いている板への次の書き込みは、上の
  RESET の手順が要ります。いつも自動で書きたいスケッチには SerialSoftUSB を入れます（例:
  [SoftUsbEcho](../../../../CH32RVSoftUsbDevice/examples/SoftUsbEcho/README.ja.md)）。

## 操作と期待する結果

基板の LED が、短く 2 回光ってから休む、を繰り返します。

## この基板の USB について

基板の USB は、書き込みのためのブートローダーのものです。CH32V003 に USB の周辺機能は無いので、スケッチが動いている間は、
USB はスケッチが自分で動かさない限り何もしません。`Serial` は UART で、USB には出ません。USB で読み書きするには
[SerialSoftUSB](../../../../CH32RVSoftUsbDevice/README.ja.md)（GPIO で動かすソフトウェアの USB、実験的）を使います。ほかには次のどちらかを足します。

- **UART:** USB-UART の変換器を TX = 15（PD5）・RX = 16（PD6）・GND につなぎ、`Serial.begin(115200)` で使います。
- **デバッグの線:** WCH-LinkE を SWIO（11 = PD1）・GND につなぐと、`SerialSDI` や `SerialDMSeq` で、UART の配線なしに
  読めます（[デバッグ出力](../../../../../docs/debug-output.ja.md)）。

## 基板の端子

印刷の番号（0〜17）、`D0`〜`D17`、端子名（`PC0` など）は、どれで書いても同じ端子に届きます。

| 機能 | 印刷の番号 / 端子 |
|---|---|
| LED | 2 / PC0、High で点灯 |
| UART | TX 15 / PD5、RX 16 / PD6 |
| I2C | SDA 3 / PC1、SCL 4 / PC2 |
| SPI | SCK 7 / PC5、MISO 9 / PC7、MOSI 8 / PC6 |
| ADC | A0 = 1 / PA2、A1 = 0 / PA1、A2 = 6 / PC4 |
| PWM の例 | 12 / PD2 |
| 基板が使う端子 | USB 13 / PD3・14 / PD4（ブートローダー）、SWIO 11 / PD1、RESET 17 / PD7 |

基板が使う端子は、書き込みと復旧のために使わないでください。メーカーの図にある SPI の NSS の候補（PC1 / PC0）は、I2C の SDA と
LED に重なります。SPI の CS は、空いている GPIO（たとえば 5 / PC3）を使います。

## 関連資料

- [スケッチ](UIAPduinoProMicro.ino)
- [SoftUsbBootloader](../../../../CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.ja.md)（ブートローダーを基板だけで入れ替える）
- [基本サンプルの準備と一覧](../../README.ja.md)
- [サンプルの案内](../../../../../docs/examples.ja.md)
- [スケッチの組み立て方](../../../../../docs/sketch-guide.ja.md)
