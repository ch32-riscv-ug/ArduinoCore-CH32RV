// en: A keyboard over USB done in software: pin 5 (PC3) to GND types a line; the LED shows Caps Lock.
// ja: ソフトウェアの USB のキーボード。5 番（PC3）を GND に落とすと 1 行打つ。LED は Caps Lock を表す。
// en: Board and operation: README.md.
// ja: 板と操作: README.ja.md。
/* board: UIAPDUINO_V003_V14 */

#include <CH32RVSoftUsbDeviceHid.h>

// en: Declared: on SoftUsbDevice (its interface and endpoint 1).
// ja: 宣言すると SoftUsbDevice に載る（インターフェースとエンドポイント 1）。
CH32RVSoftUsbDeviceHidKeyboard keyboard;

const int TYPE_PIN = PC3;

void setup()
{
    pinMode(TYPE_PIN, INPUT_PULLUP);
#ifdef LED_BUILTIN
    pinMode(LED_BUILTIN, OUTPUT);
#endif
#ifndef PIN_USB_DP
    // en: A board without its own USB lines: D+ and D- (two pins 0..7 of one port; D- pulled up by 1.5 kohm).
    // ja: USB の端子を持たない板: D+ と D-（同じポートの 0..7 の 2 本。D- は 1.5 kΩ でプルアップ）。
    SoftUsbDevice.setPins(PD3, PD4);
#endif
    // en: The layout of the host's keyboard decides the keys write() presses: US by default.
    // ja: write() が押すキーは host のキーボードの配列で決まる。既定は US。
    // keyboard.setLayout(CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP);
    SoftUsbDevice.begin();
}

void loop()
{
#ifdef LED_BUILTIN
    digitalWrite(LED_BUILTIN, keyboard.ledState().capsLock ? HIGH : LOW);
#endif
    if (digitalRead(TYPE_PIN) == LOW) {
        keyboard.write("Hello from CH32V003!\n");
        while (digitalRead(TYPE_PIN) == LOW) {
            delay(10);
        }
        delay(50);
    }
}
