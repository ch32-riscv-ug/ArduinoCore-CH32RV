# SoftUsbKeyboard

ソフトウェアの USB のキーボードです。5 番（PC3）を GND に落とすと `Hello from CH32V003!` と改行を打ちます。基板の LED
（2 番、PC0）は PC の Caps Lock を表します。UIAPduino Pro Micro CH32V003 V1.4（CPU Clock 48 MHz）用です。

1. スケッチを書き込む（板のいつもの経路: HID のブートローダーか、SWIO のデバッグプローブ）。このスケッチは SerialSoftUSB を
   動かさないので、次の書き込みは RESET を押したまま USB をつないでブートローダーに入れます。
2. 板は USB に `1209:0001` の boot キーボードとして現れます。ドライバーは要りません。
3. テキストを打てる場所を選んでから、5 番を GND に触れさせます。打つ文字は PC のキーボードの配列で決まります。日本語の
   配列の PC では `keyboard.setLayout(CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP);` を有効にします。
4. PC で Caps Lock を押すと LED が点きます。

シリアルの口と一緒に載せるときは `#include <SerialSoftUSB.h>` を足して `SerialSoftUSB.begin()` を呼びます（RESET なしの書き込みと
`ch32rv monitor --source hid` が使えます）。1 つのデバイスに載るのは、シリアルを含めて 2 つまでです
（[ライブラリの README](../../README.ja.md)）。

English: [README.md](README.md)
