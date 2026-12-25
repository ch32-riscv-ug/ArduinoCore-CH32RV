// en: The smallest start for the Seeed Studio XIAO CH32X035: blink the LED, step the RGB LED's colour, and print the
// en: battery's voltage over the USB-C port. The R button restarts the sketch.
// ja: Seeed Studio XIAO CH32X035のいちばん小さい出発点。LEDを点滅させ、RGB LEDの色を変え、電池の電圧をUSB-Cの口へ出す。
// ja: Rボタンでスケッチを最初からやり直す。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* board: SEEED_XIAO_X035 */

#include <CH32RV.h>
#include <CH32RVUsbDevice.h>

#ifndef LED_BUILTIN
#error "Pick the board Seeed Studio XIAO CH32X035: it names its LED (LED_BUILTIN), BAT_EN, USER_BTN and PIN_NEOPIXEL"
#endif

// en: The battery's voltage in mV. BAT_EN connects it to A6 through a divider that halves it; off again after the
// en: reading, so the divider does not drain the battery.
// ja: 電池の電圧（mV）。BAT_ENで、半分にする分圧を通してA6につながる。分圧が電池を減らさないよう、読んだら切る。
static uint32_t batteryMilliVolts()
{
    digitalWrite(BAT_EN, HIGH);
    delay(5);
    const uint32_t half = analogReadMilliVolts(A6);
    digitalWrite(BAT_EN, LOW);
    return half * 2;
}

void setup()
{
    // en: The LED is wired to 3.3 V: LOW lights it.
    // ja: LEDは3.3 V側につながっている。Lowで点灯。
    digitalWrite(LED_BUILTIN, HIGH);
    pinMode(LED_BUILTIN, OUTPUT);
    pinMode(BAT_EN, OUTPUT);
    pinMode(USER_BTN, INPUT_PULLUP);

    // en: A USB serial port on the USB-C. It also carries the DFU runtime, so the next upload can pick this sketch's
    // en: ch32rv-app:// port and needs no B button.
    // ja: USB-CのUSBシリアル。DFUランタイムも一緒に載るので、次の書き込みはこのスケッチのch32rv-app://の口を選べばよく、
    // ja: Bボタンは要らない。
    SerialUSB.begin();
}

void loop()
{
    static const uint8_t colours[3][3] = {{8, 0, 0}, {0, 8, 0}, {0, 0, 8}};
    static uint8_t step;
    static uint32_t last;

    // en: R does not reset this chip by itself: it is a button on a GPIO.
    // ja: Rだけではチップはリセットされない。GPIOにつながったボタンなので、スケッチが読んで再起動する。
    if (digitalRead(USER_BTN) == LOW) {
        while (digitalRead(USER_BTN) == LOW) {
            delay(10);
        }
        CH32RV.restart();
    }
    if (millis() - last < 1000) {
        return;
    }
    last = millis();

    digitalWrite(LED_BUILTIN, step & 1 ? HIGH : LOW);
    const uint8_t *c = colours[step++ % 3];
    rgbLedWrite(PIN_NEOPIXEL, c[0], c[1], c[2]);

    // en: Nothing is lost while no terminal is open: the line just is not sent.
    // ja: 端末を開いていない間は送らないだけで、スケッチは止まらない。
    SerialUSB.print("hello from XIAO CH32X035, battery ");
    SerialUSB.print(batteryMilliVolts());
    SerialUSB.println(" mV");
}
