// en: Software USB with two functions: the HID serial (SerialSoftUSB, an echo) and a keyboard that types a line when
//     the KEY button is pressed. The LED shows Caps Lock.
// ja: ソフトウェアの USB に 2 つの機能を載せる: HID シリアル（SerialSoftUSB、echo）と、KEY ボタンで 1 行打つキーボード。
//     LED は Caps Lock を表す。
// en: Board and operation: README.md.
// ja: 板と操作: README.ja.md。
/* board: CH32V006:part=CH32V006F8U6,resetpin=gpio */

#include <SerialSoftUSB.h>
#include <CH32RVSoftUsbDeviceHid.h>

// en: Declared: on SoftUsbDevice after SerialSoftUSB (interface 1, endpoint 2).
// ja: 宣言すると SerialSoftUSB の次に SoftUsbDevice に載る（インターフェース 1、エンドポイント 2）。
CH32RVSoftUsbDeviceHidKeyboard keyboard;

// en: The WeAct CH32V006F8U6 CoreBoard's KEY (to GND; a GPIO with Reset Pin: GPIO) and LED (High lights it).
// ja: WeAct CH32V006F8U6 CoreBoardのKEY（GNDへ。Reset PinをGPIOにして使う）とLED（Highで点灯）。
static const int KEY_PIN = PD7;
static const int LED_PIN = PC4;

void setup()
{
    pinMode(KEY_PIN, INPUT_PULLUP);
    pinMode(LED_PIN, OUTPUT);
    // en: The board's USB: D+ PD3, D- PD4, D-'s pull-up from PD5 (rv003usb's wiring, also the default); pid.codes'
    // en: test ids - a product names its own.
    // ja: 板の USB: D+ PD3、D- PD4、D- のプルアップを PD5 から（rv003usb の配線。既定もこれ）。ID は pid.codes の
    // ja: 試験用。製品では自分の ID を使う。
    SerialSoftUSB.setPins(PD3, PD4, PD5);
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

    digitalWrite(LED_PIN, keyboard.ledState().capsLock ? HIGH : LOW);

    // en: KEY pressed: type a line once, then wait for the release.
    // ja: KEY を押したら 1 行打ち、離すまで待つ。
    if (digitalRead(KEY_PIN) == LOW) {
        keyboard.write("Hello from CH32V006!\n");
        SerialSoftUSB.println("typed a line");
        while (digitalRead(KEY_PIN) == LOW) {
            delay(10);
        }
        delay(50);
    }
}
