# SoftUsbEcho

host が SerialSoftUSB に送ったものが、そのまま返ります。UIAPduino Pro Micro CH32V003 V1.4（CPU Clock 48 MHz）用です。

1. スケッチを書き込む（板のいつもの経路: HID のブートローダーか、SWIO のデバッグプローブ）。
2. 板は USB に `1209:0001`「SerialSoftUSB」として現れる。ドライバーの要らない HID です。
3. host はライブラリの README のとおりに問い合わせる。同梱の ch32rv の monitor が読めるようにする予定です（作業中）。
