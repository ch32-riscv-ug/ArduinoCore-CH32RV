# SoftUsbSerialKeyboard

[English](README.md)

ソフトウェアの USB に、HID シリアル（`SerialSoftUSB`）とキーボードの 2 つを載せた例です。シリアルは送ったものを返し、KEY
ボタンを押すと `Hello from CH32V006!` と改行を打ちます。LED は PC の Caps Lock を表します。WeAct CH32V006F8U6 CoreBoard
（KEY が PD7、LED が PC4）用で、ボードは Generic CH32V006、Part Number は CH32V006F8U6、Reset Pin は GPIO（KEY を読むため）、
CPU Clock は 48 MHz です。

1. 初めての板には、rv003usb のブートローダーを入れます（[WeActCH32V006F8U6Bootloader](../../../CH32RV/examples/08.Boards/WeActCH32V006F8U6/WeActCH32V006F8U6Bootloader/README.ja.md)
   をデバッグプローブで書き込む）。
2. ブートローダーが入っていれば、KEY を押したまま USB をつなぐとブートローダーに入るので、その `ch32rv-hid://` の port に
   書き込みます。プローブで書いてもかまいません。
3. このスケッチが動いている間は、同じ `ch32rv-hid://` の port のまま、ボタンなしで次のスケッチを書けます（IDE がスケッチの
   SerialSoftUSB にブートローダーへ入るよう頼む。CMD `B`）。
4. シリアルモニターをその port で開いて文字を送ると返ってきます。PC から直接なら `ch32rv monitor --source hid`。
5. テキストを打てる場所を選んでから KEY を押します。打つ文字は PC のキーボードの配列で決まります（日本語の配列なら
   `keyboard.setLayout(CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP);`）。
