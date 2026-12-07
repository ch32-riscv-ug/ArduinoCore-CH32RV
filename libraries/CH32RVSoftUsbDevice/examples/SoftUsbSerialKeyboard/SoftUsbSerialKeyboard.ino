// en: Software USB with two functions: the HID serial (SerialSoftUSB, an echo) and a keyboard that types a line when
//     the KEY button is pressed. The LED shows Caps Lock.
// ja: ソフトウェアの USB に 2 つの機能を載せる: HID シリアル（SerialSoftUSB、echo）と、KEY ボタンで 1 行打つキーボード。
//     LED は Caps Lock を表す。
// en: Board and operation: README.md.
// ja: 板と操作: README.ja.md。
/* board: WEACT_V006F8U6 */

#include <SerialSoftUSB.h>
#include <CH32RVSoftUsbDeviceHid.h>

// en: Declared: on SoftUsbDevice after SerialSoftUSB (interface 1, endpoint 2).
// ja: 宣言すると SerialSoftUSB の次に SoftUsbDevice に載る（インターフェース 1、エンドポイント 2）。
CH32RVSoftUsbDeviceHidKeyboard keyboard;

void setup()
{
    pinMode(PIN_BUTTON, INPUT_PULLUP);
#ifdef LED_BUILTIN
    pinMode(LED_BUILTIN, OUTPUT);
#endif
    // en: The board's own USB lines (PIN_USB_DP / DM / DPU); pid.codes' test ids - a product names its own.
    // ja: 板の USB の端子（PIN_USB_DP / DM / DPU）。ID は pid.codes の試験用。製品では自分の ID を使う。
    SerialSoftUSB.begin();
}

void loop()
{
    // en: The serial: what the host sends comes back (ch32rv monitor --source hid, the IDE's serial monitor).
    // ja: シリアル: host が送ったものが返る（ch32rv monitor --source hid、IDE のシリアルモニター）。
    uint8_t buf[64];
    const size_t n = SerialSoftUSB.read(buf, sizeof buf);
    if (n) {
        SerialSoftUSB.write(buf, n);
    }

#ifdef LED_BUILTIN
    digitalWrite(LED_BUILTIN, keyboard.ledState().capsLock ? HIGH : LOW);
#endif

    // en: KEY pressed: type a line once, then wait for the release.
    // ja: KEY を押したら 1 行打ち、離すまで待つ。
    if (digitalRead(PIN_BUTTON) == LOW) {
        keyboard.write("Hello from CH32V006!\n");
        SerialSoftUSB.println("typed a line");
        while (digitalRead(PIN_BUTTON) == LOW) {
            delay(10);
        }
        delay(50);
    }
}
