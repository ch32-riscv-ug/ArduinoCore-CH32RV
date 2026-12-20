# HostComposite

[English](README.md)

キーボード・マウス・メディアのキー・システムのキーを、1 つのスケッチで同時に読みます。相手は 1 台の複合機器（タッチパッド付きキーボード、キーボードとマウスのワイヤレスの受信機）でも、ハブの先の別々の機器でもかまいません。どの出来事にも、機器のアドレスとインターフェースの番号を添えます。

## 必要なものと配線

- USB ホストの口（USBFS）のある石。機器へ 5 V を出す配線（VBUS）。
- 複合の HID 機器、またはハブとキーボード・マウス。
- 115200 bps の UART モニタ（`Serial`）。

## 操作と期待する結果

```
connected: dev 1 046d:c52b USB Receiver
[dev 1 if 0] key 'a'
[dev 1 if 1] mouse pos 12,-3
[dev 1 if 1] mouse pos 12,-3 buttons 0x01
[dev 1 if 2] media 0x0e9 pressed
[dev 1 if 2] media 0x0e9 released
disconnected: dev 1
```

複合機器では、同じ `dev` でインターフェース（`if`）が分かれます。ハブの先の別々の機器では `dev` が分かれます。アドレスや番号は機器とつなぐ順番で変わります。

## API と処理の流れ

| API | この例での使い方 |
|---|---|
| `onKeyboard()` | 押したキー。文字になるものは文字、ならないもの（Enter、矢印など）は HID の番号を出します。 |
| `onMouse()` | 相対の移動を足して位置にし、ホイールとボタンの変化も出します。 |
| `onConsumerControl()` / `onSystemControl()` | メディアのキーと、電源・スリープのキー。 |
| `onDeviceConnected()` / `onDeviceDisconnected()` | 機器の出入り。抜き挿しの後のアドレスは変わることがあります。 |
| `address` / `interfaceNumber` | どの機器のどのインターフェースから来たか。 |

1 つの `CH32RVUsbHost` に、種類ごとの通知の関数をいくつでも登録できます。通知の関数は `loop()` の `deliverEvents()` から呼ばれます。キーボードの LED は [Keyboard](../Keyboard/README.ja.md)、ゲームパッドは [HostHidReports](../HostHidReports/README.ja.md)、ハブの木は [HostHubDevices](../HostHubDevices/README.ja.md) にあります。

## 型番と配線の注意

Host の有無は正確な型番で確かめます。VBUS・配線・よくある問題は [USB Host サンプルの使い方](../README.ja.md) にあります。
