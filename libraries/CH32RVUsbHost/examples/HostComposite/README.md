# HostComposite

[日本語](README.ja.md)

Keyboard, mouse, media keys and system keys read at once in one sketch, from one composite device (a keyboard with a touchpad, a wireless keyboard-and-mouse receiver) or from separate devices behind a hub. Every event carries the device's address and the interface number.

## Needs and wiring

- A part with a USB host port (USBFS), and 5 V (VBUS) wired out to the device.
- A composite HID device, or a hub with a keyboard and a mouse.
- A UART monitor at 115200 bps (`Serial`).

## Operation and expected output

```
connected: dev 1 046d:c52b USB Receiver
[dev 1 if 0] key 'a'
[dev 1 if 1] mouse pos 12,-3
[dev 1 if 1] mouse pos 12,-3 buttons 0x01
[dev 1 if 2] media 0x0e9 pressed
[dev 1 if 2] media 0x0e9 released
disconnected: dev 1
```

A composite device keeps one `dev` and splits by interface (`if`); separate devices behind a hub have their own `dev`. Addresses and numbers depend on the device and the order things are plugged in.

## API and flow

| API | Use here |
|---|---|
| `onKeyboard()` | The key pressed: the character when it makes one, otherwise the HID number (Enter, arrows ...). |
| `onMouse()` | Relative moves summed into a position, and wheel and button changes. |
| `onConsumerControl()` / `onSystemControl()` | Media keys, and the power / sleep keys. |
| `onDeviceConnected()` / `onDeviceDisconnected()` | Devices coming and going; the address may change after a re-plug. |
| `address` / `interfaceNumber` | Which device and interface the event came from. |

One `CH32RVUsbHost` takes a handler for each kind of event. Handlers run from `deliverEvents()` in `loop()`. The keyboard's LEDs are in [Keyboard](../Keyboard/README.md), gamepads in [HostHidReports](../HostHidReports/README.md), the hub tree in [HostHubDevices](../HostHubDevices/README.md).

## Part and wiring

Check host support by the exact part number. VBUS, wiring and common problems: [using the USB Host examples](../README.md).
