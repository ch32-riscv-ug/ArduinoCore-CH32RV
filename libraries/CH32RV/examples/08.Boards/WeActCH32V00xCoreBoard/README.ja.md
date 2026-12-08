# WeActCH32V00xCoreBoard

[English](README.md)

WeAct CH32V00x CoreBoard（CH32V006F8U6 / CH32V003F4U6 の板）のいちばん小さい出発点です。LED（PC4）を点滅させ、基板の
USB-C のソフトウェアの USB（`SerialSoftUSB`）へ 1 秒ごとに 1 行出します。ブートローダーを入れた後は、USB ケーブル 1 本で
書き込んで、出力まで見られます。

## 必要なものと配線

WeAct CH32V00x CoreBoard と USB-C ケーブルです。ボードは汎用のものを選びます。

| 板の石 | ボード | Part Number |
|---|---|---|
| CH32V006F8U6 | Generic CH32V006 | CH32V006F8U6 |
| CH32V003F4U6 | Generic CH32V003 | CH32V003F4U6 |

USB の書き込みには、BOOT 領域に rv003usb のブートローダーが要ります。初めて入れるときは、デバッグプローブ（WCH-LinkE、
OEP のプローブ）を SWIO（PD1）・GND・3.3 V につなぎます。

## ブートローダーを入れる（最初の 1 回）

1. 例 [SoftUsbBootloader](../../../../CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.ja.md) を開き、CH32V006F8U6 の板なら
   `#define IMAGE image_rv003usb_v006_led_pc4`（ブートローダーの LED が板の LED1）にします。CH32V003F4U6 の板は既定の像のままです。
2. ツール > 書き込み装置でプローブを選び、プローブで書き込みます。スケッチが BOOT 領域へブートローダーを書き、LED が短く数回
   点滅して消えます。
3. 続けてこのスケッチを、プローブか USB（次の節）で書き込みます。

## 書き込み

- このスケッチ（または `SerialSoftUSB` などソフトウェアの USB を動かすスケッチ）が動いていれば、port の一覧に
  `ch32rv-hid://<USB の位置>` が出ます。それを選んで「書き込み」を押すだけで、ボタンなしで書けます。ch32rv がスケッチの
  DFU ランタイムにブートローダーへの移行を頼み、同じ位置に出たブートローダーへ書きます。
- **USB を動かさないスケッチを書いた後:** CH32V006F8U6 の板は、Reset Pin を GPIO にしていれば、KEY を押したまま USB をつなぐと
  ブートローダーに入ります。CH32V003F4U6 の板は、リセットの後の約 5 秒間ブートローダーに留まるので、その間に書きます。

## 操作と期待する結果

LED が、短く 2 回光ってから休む、を 1 秒ごとに繰り返します。シリアルモニターで `ch32rv-hid://` の口を開くと、
`hello from WeAct CH32V00x 0`、`1`、… と 1 秒ごとに出ます。

## 基板の端子

| 機能 | 端子 | 注意 |
|---|---|---|
| LED1 | PC4 | High で点灯 |
| KEY | PD7 | GND へ落とす。PD7 は出荷時は NRST で、KEY はリセットボタンとして働く。ツール > Reset Pin を GPIO にすると、スケッチとブートローダーが読むボタンになる |
| USB データ | D+ PD3、D− PD4 | 33 Ω を通して USB-C へ。`SerialSoftUSB` の既定の端子 |
| D− のプルアップ | PD5 | 1.5 kΩ。`SerialSoftUSB` が High にしてつなぐ |
| デバッグ | PD1 | SWIO。WCH-LinkE・OEP のプローブをつなぐ端子 |

## 関連資料

- [スケッチ](WeActCH32V00xCoreBoard.ino)
- [CH32RVSoftUsbDevice](../../../../CH32RVSoftUsbDevice/README.ja.md)
- [rv003usb のブートローダー](../../../../../bootloaders/rv003usb/README.ja.md)
- [基本サンプルの準備と一覧](../../README.ja.md)
