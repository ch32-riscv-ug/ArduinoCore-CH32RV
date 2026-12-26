// en: Keyboard, mouse, media keys and system keys at once - from one composite device (a keyboard with a touchpad,
// en: a wireless receiver) or from several devices behind a hub - each event tagged with its device and interface.
// ja: キーボード・マウス・メディアのキー・システムのキーを同時に読む。1 台の複合機器（タッチパッド付きキーボード、
// ja: ワイヤレスの受信機）でも、ハブの先の複数の機器でもよい。どの出来事にも機器とインターフェースの番号を添える。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* requires: USB_HOST */

#include <CH32RVUsbHost.h>

CH32RVUsbHost usb;

// en: The pointer position, summed from the mouse's relative moves.
// ja: マウスの相対移動を足したポインタの位置。
static int32_t posX, posY;

static void tag(uint8_t address, uint8_t interfaceNumber)
{
  Serial.printf("[dev %u if %u] ", address, interfaceNumber);
}

void setup()
{
  Serial.begin(115200);

  usb.onDeviceConnected([](const CH32RVUsbHostDeviceInfo &d) {
    Serial.printf("connected: dev %u %04x:%04x %s\n", d.address, d.vid, d.pid, d.product);
  });
  usb.onDeviceDisconnected([](const CH32RVUsbHostDeviceInfo &d) {
    Serial.printf("disconnected: dev %u\n", d.address);
  });

  usb.onKeyboard([](const CH32RVUsbHostKeyboardEvent &e) {
    if (!e.pressed) {
      return;
    }
    tag(e.address, e.interfaceNumber);
    if (e.ascii >= 0x20 && e.ascii < 0x7F) {
      Serial.printf("key '%c'\n", e.ascii);
    } else {
      Serial.printf("key 0x%02x\n", e.keycode);   // en: HID usage (Enter 0x28, arrows 0x4F..0x52) / ja: HID の番号
    }
  });

  usb.onMouse([](const CH32RVUsbHostMouseEvent &e) {
    posX += e.x;
    posY += e.y;
    tag(e.address, e.interfaceNumber);
    Serial.printf("mouse pos %ld,%ld", (long)posX, (long)posY);
    if (e.wheel) {
      Serial.printf(" wheel %d", e.wheel);
    }
    if (e.buttonsChanged) {
      Serial.printf(" buttons 0x%02x", e.buttons);
    }
    Serial.println();
  });

  // en: Media keys: HID's Consumer page (0xE9 volume up, 0xEA volume down, 0xCD play/pause ...).
  // ja: メディアのキー: HID の Consumer のページ（0xE9 音量上げ、0xEA 音量下げ、0xCD 再生/一時停止 …）。
  usb.onConsumerControl([](const CH32RVUsbHostConsumerControlEvent &e) {
    tag(e.address, e.interfaceNumber);
    Serial.printf("media 0x%03x %s\n", e.usage, e.pressed ? "pressed" : "released");
  });

  // en: System keys: 0x81 power down, 0x82 sleep, 0x83 wake up.
  // ja: システムのキー: 0x81 電源断、0x82 スリープ、0x83 起床。
  usb.onSystemControl([](const CH32RVUsbHostSystemControlEvent &e) {
    tag(e.address, e.interfaceNumber);
    Serial.printf("system 0x%02x %s\n", e.usage, e.pressed ? "pressed" : "released");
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
