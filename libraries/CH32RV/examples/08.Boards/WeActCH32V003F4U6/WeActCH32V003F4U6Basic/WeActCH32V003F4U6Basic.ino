// en: The smallest start for the WeAct CH32V003F4U6 CoreBoard: blink the LED and print over its USB-C port, which also
// en: takes the next upload.
// ja: WeAct CH32V003F4U6 CoreBoardのいちばん小さい出発点。LEDを点滅させ、USB-Cの口へ出力する。次の書き込みもその口で受ける。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* board: CH32V003:part=CH32V003F4U6 */

#include <SerialSoftUSB.h>

// en: The board's LED1 (through 10 kohm to GND: High lights it).
// ja: 基板のLED1（10 kΩでGNDへ。Highで点灯）。
static const int LED_PIN = PC4;

void setup()
{
    pinMode(LED_PIN, OUTPUT);

    // en: The USB-C port: software USB on D+ PD3, D- PD4, D-'s pull-up from PD5 - the library's default pins, the
    // en: wiring of the board and of its rv003usb bootloader. SerialSoftUSB takes the IDE's request for the bootloader
    // en: (CMD 'B'), so the next upload goes over this port with no button.
    // ja: USB-Cの口: ソフトウェアのUSB。D+ PD3、D- PD4、D-のプルアップをPD5から - ライブラリの既定の端子で、基板と
    // ja: rv003usbのブートローダーの配線。SerialSoftUSBがIDEの頼み（CMD 'B'）でブートローダーに入るので、次の
    // ja: 書き込みはボタンなしでこの口から。
    SerialSoftUSB.setPins(PD3, PD4, PD5);
    SerialSoftUSB.begin();
}

void loop()
{
    static unsigned long count;
    // en: Two short flashes, then a pause: a pattern no other sketch on the board shows by accident.
    // ja: 短く2回光ってから休む。ほかのスケッチがたまたま出す光り方と区別できる。
    for (int i = 0; i < 2; i++) {
        digitalWrite(LED_PIN, HIGH);
        delay(100);
        digitalWrite(LED_PIN, LOW);
        delay(150);
    }
    delay(500);

    // en: Nothing is lost while no terminal is open: the line just is not sent.
    // ja: 端末を開いていない間は送らないだけで、スケッチは止まらない。
    SerialSoftUSB.print("hello from WeAct CH32V003F4U6 ");
    SerialSoftUSB.println(count++);
}
