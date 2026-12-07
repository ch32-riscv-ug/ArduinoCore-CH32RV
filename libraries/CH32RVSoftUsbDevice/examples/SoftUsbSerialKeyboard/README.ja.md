# SoftUsbSerialKeyboard

ソフトウェアの USB に、HID シリアル（`SerialSoftUSB`）とキーボードの 2 つを載せた例です。シリアルは送ったものを返し、KEY
ボタンを押すと `Hello from CH32V006!` と改行を打ちます。LED は PC の Caps Lock を表します。WeAct CH32V006F8U6 CoreBoard
（CPU Clock 48 MHz）用です。

1. 初めての板には、ブートローダーを入れます。WCH-LinkE などのデバッグプローブを SWIO（PD1）・GND・3.3 V につなぎ、ツール >
   書き込み装置 > WCH-Link を選んで、ツール > ブートローダを書き込む。option bytes（BOOT 領域から起動、PD7 を GPIO に）の
   設定と、rv003usb のブートローダーの書き込みをします（[bootloaders/rv003usb](../../../../bootloaders/rv003usb/README.ja.md)）。
2. 最初のスケッチは、KEY を押したまま USB をつなぐ（または押したまま板をリセットする）とブートローダーに入るので、その
   `ch32rv-hid://` の port に書き込みます。プローブで書いてもかまいません。
3. このスケッチが動いている間は、同じ `ch32rv-hid://` の port のまま、RESET なしで次のスケッチを書けます（IDE がシリアルに
   ブートローダーへ入るよう頼む）。
4. シリアルモニターをその port で開いて文字を送ると返ってきます。PC から直接なら `ch32rv monitor --source hid`。
5. テキストを打てる場所を選んでから KEY を押します。打つ文字は PC のキーボードの配列で決まります（日本語の配列なら
   `keyboard.setLayout(CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP);`）。

今は同梱の ch32rv が V006 のこのブートローダーで flash に書けないので（[bootloaders/rv003usb](../../../../bootloaders/rv003usb/README.ja.md)
の「今の制約」）、スケッチはデバッグプローブで書いてください（ツール > 書き込み装置 > WCH-Link、書き込み装置を使って書き込む）。
シリアル・キーボード・CMD `B` でのブートローダー入りは動きます。

English: [README.md](README.md)
