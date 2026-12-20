# HostGamepad

[English](README.md)

USB のゲームパッドを、HID の usage で読みます。報告の並びはパッドごとに違いますが、`onGamepad()` の `fields` は報告の記述子から解析した値なので、左右のスティック・ハット・ボタンを同じ書き方で取り出せます。生のバイトを見るなら [HostHidReports](../HostHidReports/README.ja.md) です。

## 必要なものと配線

- USB ホストの口（USBFS）のある石。機器へ 5 V を出す配線（VBUS）。
- HID のゲームパッド（XInput だけのパッドは HID ではないので対象外）。
- 115200 bps の UART モニタ（`Serial`）。

## 操作と期待する結果

スティックやボタンを動かすと、報告が変わるたびに 1 行出ます。

```
connected: dev 1 0079:0011 USB Gamepad
[dev 1] left    0,   0  right    0,   0  hat -   buttons 0x00000000
[dev 1] left  -48, 100  right    0,   0  hat -   buttons 0x00000000
[dev 1] left    0,   0  right    0,   0  hat NE  buttons 0x00000005
```

軸は論理の範囲から -100〜100 に直しています。右のスティックは Z と Rz にしていますが、Rx と Ry に割り当てるパッドもあります。

## API と処理の流れ

| API | この例での使い方 |
|---|---|
| `onGamepad()` | 報告が変わると `changed` が true。`fields` / `fieldCount` がその報告の入力フィールド |
| `CH32RVUsbHostHIDFieldValue` | `usagePage` と `usage` で何の値かを見分け、`value` を `logicalMin` / `logicalMax` で読む |

- Generic Desktop のページ（0x01）: 0x30 X、0x31 Y、0x32 Z、0x33 Rx、0x34 Ry、0x35 Rz、0x39 ハット。ハットは `logicalMin` から 8 方向で、範囲の外は中央です。
- Button のページ（0x09）: usage 1 から順にボタン。
- フィールドの数は、全部のゲームパッドを合わせて `CH32RV_USB_HOST_HID_FIELDS`（48）までです。多いパッドでは `build_opt.h` の `-DCH32RV_USB_HOST_HID_FIELDS=64` などで増やします（1 つ 24 バイト）。

## 型番と配線の注意

Host の有無は正確な型番で確かめます。VBUS・配線・よくある問題は [USB Host サンプルの使い方](../README.ja.md) にあります。
