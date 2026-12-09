# WeActCH32V003F4U6Bootloader

[English](README.md)

WeAct CH32V003F4U6 CoreBoard の BOOT 領域に、USB のブートローダーを石の上で入れる・入れ替えるスケッチです。書くのは rv003usb の V003 のものそのまま（`bootloaders/rv003usb/rv003usb-v003-7f78d7b5.bin`） です。
この像は、どのリセットの後も約 5 秒留まります（ソフトウェアの USB を動かしているスケッチからの頼みも同じ）。電源を入れるたびに、スケッチの起動は約 5 秒遅れます。

## 必要なものと配線

WeAct CH32V003F4U6 CoreBoard と USB ケーブルです。ボードは WeAct CH32V003F4U6 CoreBoard を選びます。USB のブートローダーが入った板には、USB で書き込みます。初めて入れるときと BOOT 領域が壊れたときは、デバッグプローブ（WCH-LinkE、OEP のプローブ）を SWIO（PD1）・GND・3.3 V につなぎ、port の一覧でプローブの口（`wchlink://…`・`oep://…`）を選んでこのスケッチを書き込みます（[USB のブートローダー](../../../../../../bootloaders/README.ja.md)）。

## 操作と期待する結果

1. 書き込みます。起動すると、BOOT 領域がこの像と同じなら何もしません。違えば、今のものをフラッシュの最後（書き込むイメージの外）
   に控え（控えが無いときだけ）、この像を書いて読み戻します。1 秒ほどで終わります。
2. LED が短く数回点滅して消えれば、入れ替わっています。速く点滅し続けたら書いていないか失敗で、理由を `SerialSoftUSB`
   （IDE の `ch32rv-hid://` の口）に出します。2 秒ごとに、この像と、書く前・後の BOOT 領域の CRC-32 も出します。
3. 続けて、自分のスケッチを書き込みます。

ほかの像を書くには、スケッチの `#define IMAGE` を変えます。この板で使えるもの: なし（UIAPduino の像は配線が違う）。`IMAGE_BACKUP` にすると、
最初に控えたものに戻します。

## 気をつけること

- 書いている間に電源が切れると、BOOT 領域が壊れて USB で書き込めなくなります。そのときはデバッグプローブでこのスケッチを書き込み直します。
- BOOT 領域が選んだ像になったら、START_MODE を出荷時の `start-mode=boot` にします（違っていれば option bytes を書き換えて一度リセット）。ほかの option bytes は変えません。像ごとの違いと option bytes は [USB のブートローダー](../../../../../../bootloaders/README.ja.md) にあります。
- 処理はライブラリの例 [SoftUsbBootloader](../../../../../CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.ja.md) と同じで、`images.h` は
  `tools/generate/softusb_bootloader_images.py` が作ります（手で変えない）。

## 関連資料

- [スケッチ](WeActCH32V003F4U6Bootloader.ino)
- [基本サンプルの準備と一覧](../../../README.ja.md)
