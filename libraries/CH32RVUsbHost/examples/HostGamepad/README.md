# HostGamepad

[日本語](README.ja.md)

A USB gamepad read by HID usage. Pads lay their reports out differently, but `onGamepad()`'s `fields` are decoded from the report descriptor, so the sticks, the hat and the buttons come out the same way. For the raw bytes, see [HostHidReports](../HostHidReports/README.md).

## Needs and wiring

- A part with a USB host port (USBFS), and 5 V (VBUS) wired out to the device.
- A HID gamepad (an XInput-only pad is not HID and not covered).
- A UART monitor at 115200 bps (`Serial`).

## Operation and expected output

Each change of the report prints a line:

```
connected: dev 1 0079:0011 USB Gamepad
[dev 1] left    0,   0  right    0,   0  hat -   buttons 0x00000000
[dev 1] left  -48, 100  right    0,   0  hat -   buttons 0x00000000
[dev 1] left    0,   0  right    0,   0  hat NE  buttons 0x00000005
```

Axes are scaled to -100 .. 100 from their logical range. The right stick is taken as Z and Rz; some pads use Rx and Ry.

## API and flow

| API | Use here |
|---|---|
| `onGamepad()` | `changed` is true when the report changed; `fields` / `fieldCount` are that report's input fields |
| `CH32RVUsbHostHIDFieldValue` | `usagePage` and `usage` say what a value is; `value` is read against `logicalMin` / `logicalMax` |

- Generic Desktop page (0x01): 0x30 X, 0x31 Y, 0x32 Z, 0x33 Rx, 0x34 Ry, 0x35 Rz, 0x39 the hat - 8 directions from `logicalMin`, anything outside is centred.
- Button page (0x09): the buttons from usage 1 on.
- At most `CH32RV_USB_HOST_HID_FIELDS` (48) fields for all gamepads together; a pad with more takes `-DCH32RV_USB_HOST_HID_FIELDS=64` or so in `build_opt.h` (24 bytes each).

## Part and wiring

Check host support by the exact part number. VBUS, wiring and common problems: [using the USB Host examples](../README.md).
