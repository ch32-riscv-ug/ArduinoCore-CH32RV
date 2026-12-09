# WeActCH32V003F4U6Basic

[English](README.md)

WeAct CH32V003F4U6 CoreBoard のいちばん小さい出発点です。LED（PC4）を点滅させ、基板の USB-C のソフトウェアの USB
（`SerialSoftUSB`）へ 1 秒ごとに 1 行出します。ブートローダーを入れた後は、USB ケーブル 1 本で書き込んで、出力まで見られます。

## 必要なものと配線

WeAct CH32V003F4U6 CoreBoard と USB-C ケーブルです。ボードは WeAct CH32V003F4U6 CoreBoard を選びます。

USB の書き込みには、BOOT 領域に rv003usb のブートローダー（`rv003usb-v003-7f78d7b5.bin`）が要ります。初めて入れるときは、デバッグプローブ
（WCH-LinkE、OEP のプローブ）を SWIO（PD1）・GND・3.3 V につなぎ、port の一覧でプローブの口（`wchlink://…`・`oep://…`）を選んで、
例 [WeActCH32V003F4U6Bootloader](../WeActCH32V003F4U6Bootloader/README.ja.md) を書き込みます。続けてこのスケッチを USB で書き込みます。

## 書き込み

- このスケッチ（またはソフトウェアの USB を動かすスケッチ）が動いていれば、port の一覧に `ch32rv-hid://<USB の位置>` が出ます。
  それを選んで「書き込み」を押すだけで、ボタンなしで書けます。
- **USB を動かさないスケッチを書いた後:** ブートローダーはどのリセットの後も約 5 秒留まるので、USB をつないでから約 5 秒のうちに書き込みます（書き込みが始まれば終わるまで留まる）。電源を入れるたびに、スケッチの起動は約 5 秒遅れます。

ブートローダーごとの違いは [USB のブートローダー](../../../../../../bootloaders/README.ja.md) にあります。

## 操作と期待する結果

LED が、短く 2 回光ってから休む、を 1 秒ごとに繰り返します。シリアルモニターで `ch32rv-hid://` の口を開くと、
`hello from WeAct CH32V003F4U6 0`、`1`、… と 1 秒ごとに出ます。

## 基板の端子

| 機能 | 端子 | 注意 |
|---|---|---|
| LED1 | PC4 | High で点灯 |
| KEY | PD7 | GND へ落とす。出荷時は NRST で、KEY はリセットボタンとして働く。ツール > Reset Pin を GPIO にすると、スケッチが読むボタンになる |
| USB データ | D+ PD3、D− PD4 | 33 Ω を通して USB-C へ。`SerialSoftUSB` の既定の端子 |
| D− のプルアップ | PD5 | 1.5 kΩ。`SerialSoftUSB` が High にしてつなぐ |
| デバッグ | PD1 | SWIO。WCH-LinkE・OEP のプローブをつなぐ端子 |

## 関連資料

- [スケッチ](WeActCH32V003F4U6Basic.ino)
- [WeActCH32V003F4U6Bootloader](../WeActCH32V003F4U6Bootloader/README.ja.md)
- [CH32RVSoftUsbDevice](../../../../../CH32RVSoftUsbDevice/README.ja.md)
- [基本サンプルの準備と一覧](../../../README.ja.md)
