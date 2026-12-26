// en: Read a USB gamepad by its HID usages - sticks, hat and buttons - whatever its report's layout, from the fields
// en: its report descriptor gives.
// ja: USB のゲームパッドを HID の usage で読む（スティック・ハット・ボタン）。報告の並びはパッドごとに違っても、
// ja: 記述子から解析したフィールドで同じように読める。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* requires: USB_HOST */

#include <CH32RVUsbHost.h>

CH32RVUsbHost usb;

// en: An axis scaled to -100 .. 100 from its logical range.
// ja: 軸の値を、論理の範囲から -100〜100 に直す。
static int scaled(const CH32RVUsbHostHIDFieldValue &f)
{
  const long span = (long)f.logicalMax - f.logicalMin;
  if (span <= 0) {
    return 0;
  }
  return (int)(((long)f.value - f.logicalMin) * 200 / span - 100);
}

void setup()
{
  Serial.begin(115200);

  usb.onDeviceConnected([](const CH32RVUsbHostDeviceInfo &d) {
    Serial.printf("connected: dev %u %04x:%04x %s\n", d.address, d.vid, d.pid, d.product);
  });

  usb.onGamepad([](const CH32RVUsbHostGamepadEvent &e) {
    if (!e.changed) {
      return;
    }
    int x = 0, y = 0, z = 0, rz = 0;
    int hat = -1;                  // en: -1 centred / ja: -1 は中央
    uint32_t buttons = 0;
    for (size_t i = 0; i < e.fieldCount; i++) {
      const CH32RVUsbHostHIDFieldValue &f = e.fields[i];
      if (f.usagePage == 0x01) {   // en: Generic Desktop / ja: Generic Desktop のページ
        switch (f.usage) {
        case 0x30: x = scaled(f); break;
        case 0x31: y = scaled(f); break;
        case 0x32: z = scaled(f); break;
        case 0x35: rz = scaled(f); break;
        case 0x39:                 // en: hat: 8 directions from logicalMin, anything outside is centred
                                   // ja: ハット: logicalMin から 8 方向。範囲の外は中央
          if (f.value >= f.logicalMin && f.value <= f.logicalMax) {
            hat = (int)(f.value - f.logicalMin);
          }
          break;
        }
      } else if (f.usagePage == 0x09 && f.usage >= 1 && f.usage <= 32 && f.value) {   // en: buttons / ja: ボタン
        buttons |= 1UL << (f.usage - 1);
      }
    }
    static const char *const directions[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    Serial.printf("[dev %u] left %4d,%4d  right %4d,%4d  hat %-2s  buttons 0x%08lx\n", e.address, x, y, z, rz,
                  hat >= 0 && hat < 8 ? directions[hat] : "-", (unsigned long)buttons);
  });

  if (!usb.begin()) {
    Serial.print("usb.begin() failed: ");
    Serial.println(usb.lastErrorName());
  }
}

void loop()
{
  deliverEvents();
}
