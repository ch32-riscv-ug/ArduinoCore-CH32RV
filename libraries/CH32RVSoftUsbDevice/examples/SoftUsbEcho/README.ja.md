# SoftUsbEcho

[English](README.md)

host が SerialSoftUSB に送ったものが、そのまま返ります。UIAPduino Pro Micro CH32V003 V1.4（CPU Clock 48 MHz）用です。

1. スケッチを書き込む（板のいつもの経路: HID のブートローダーか、SWIO のデバッグプローブ）。出荷時のブートローダーでは、
   RESET を押したまま USB をつないで入れます。ブートローダーを softreboot に更新しておくと（例の
   [UIAPduinoProMicroBootloader](../../../CH32RV/examples/08.Boards/UIAPduinoProMicro/UIAPduinoProMicroBootloader/README.ja.md)）、
   このスケッチが動いている間は、下の `ch32rv-hid://` の port のまま RESET なしで次のスケッチを書けます。
2. 板は USB に `1209:0001`「CH32V003F4U6」（製造者 ch32-riscv-ug）として現れる。名前と ID は `SoftUsbDevice.begin(config)` の `CH32RVSoftUsbDeviceConfig` で変えられる。ドライバーの要らない HID です。
3. IDE の port に `ch32rv-hid://<USB の位置>`「HID serial」が出るので、そこでシリアルモニターを開いて文字を送る。
   PC から直接なら `ch32rv monitor --source hid`。約束事は [HID シリアル](../../../../docs/reference/hid-serial.ja.md) です。
   Linux で開けないときは ch32rv の udev の規則を入れ直す（`ch32rv doctor --emit-udev | sudo tee /etc/udev/rules.d/60-ch32rv.rules`
   の後、`sudo udevadm control --reload-rules && sudo udevadm trigger`、挿し直す）。

OLED に表示する例は [SoftUsbOledMonitor](../SoftUsbOledMonitor/README.ja.md) です。
