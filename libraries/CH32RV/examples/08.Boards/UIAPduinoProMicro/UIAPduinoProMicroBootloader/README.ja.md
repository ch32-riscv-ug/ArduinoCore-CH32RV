# UIAPduinoProMicroBootloader

[English](README.md)

UIAPduino Pro Micro CH32V003 V1.4 の BOOT 領域に、USB のブートローダーを石の上で入れる・入れ替えるスケッチです。書くのは softreboot（`bootloaders/uiapduino/uiapduino-softreboot.bin`） です。
出荷時のブートローダーは RESET の端子でのリセットでしか留まらず、毎回 RESET が要ります。softreboot に入れ替えると、ソフトウェアの USB を動かしているスケッチへは IDE が RESET なしで書き込めます。

## 必要なものと配線

UIAPduino Pro Micro CH32V003 V1.4 と USB ケーブルです。ボードは UIAPduino Pro Micro CH32V003 V1.4 を選びます。出荷時のブートローダーが入っているので、いつもどおり（RESET を押したまま USB をつなぐ）書き込みます。デバッグプローブ（その口）で書いてもかまいません。BOOT 領域が壊れたときも、この方法で入れられます。

## 操作と期待する結果

1. 書き込みます。起動すると、BOOT 領域がこの像と同じなら何もしません。違えば、今のものをフラッシュの最後（書き込むイメージの外）
   に控え（控えが無いときだけ）、この像を書いて読み戻します。1 秒ほどで終わります。
2. LED が短く数回点滅して消えれば、入れ替わっています。速く点滅し続けたら書いていないか失敗で、理由を `SerialSoftUSB`
   （IDE の `ch32rv-hid://` の口）に出します。2 秒ごとに、この像と、書く前・後の BOOT 領域の CRC-32 も出します。
3. 続けて、自分のスケッチを書き込みます。

ほかの像を書くには、スケッチの `#define IMAGE` を変えます。この板で使えるもの: `image_uiapduino_factory`（出荷時のもの）、`image_uiapduino_anyreset`（UIAP の変更版）。`IMAGE_BACKUP` にすると、
最初に控えたものに戻します。

## 気をつけること

- 書いている間に電源が切れると、BOOT 領域が壊れて USB で書き込めなくなります。そのときはデバッグプローブでこのスケッチを書き直します。
- BOOT 領域が選んだ像になったら、START_MODE を出荷時の `start-mode=boot` にします（違っていれば option bytes を書き換えて一度リセット）。ほかの option bytes は変えません。像ごとの違いと option bytes は [USB のブートローダー](../../../../../../bootloaders/README.ja.md) にあります。
- 処理はライブラリの例 [SoftUsbBootloader](../../../../../CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.ja.md) と同じで、`images.h` は
  `tools/generate/softusb_bootloader_images.py` が作ります（手で変えない）。

## 関連資料

- [スケッチ](UIAPduinoProMicroBootloader.ino)
- [基本サンプルの準備と一覧](../../../README.ja.md)
