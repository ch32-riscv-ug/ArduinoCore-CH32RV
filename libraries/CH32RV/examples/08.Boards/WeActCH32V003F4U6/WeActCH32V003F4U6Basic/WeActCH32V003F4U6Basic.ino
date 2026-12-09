// en: The smallest start for the WeAct CH32V003F4U6 CoreBoard: blink the LED and print over its USB-C port, which also
// en: takes the next upload.
// ja: WeAct CH32V003F4U6 CoreBoardのいちばん小さい出発点。LEDを点滅させ、USB-Cの口へ出力する。次の書き込みもその口で受ける。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* board: WEACT_V003F4U6 */

#include <SerialSoftUSB.h>

#ifndef LED_BUILTIN
#error "Pick the WeAct CH32V003F4U6 CoreBoard: it names its LED (LED_BUILTIN)"
#endif

void setup()
{
    pinMode(LED_BUILTIN, OUTPUT);

    // en: The USB-C port: software USB on the board's D+ PD3, D- PD4 and D-'s pull-up PD5. SerialSoftUSB takes the IDE's
    // en: request for the bootloader (CMD 'B'), so the next upload goes over this port with no button.
    // ja: USB-Cの口: ソフトウェアのUSB（基板のD+ PD3、D- PD4、D-のプルアップPD5）。SerialSoftUSBがIDEの頼み（CMD 'B'）で
    // ja: ブートローダーに入るので、次の書き込みはボタンなしでこの口から。
    SerialSoftUSB.begin();
}

void loop()
{
    static unsigned long count;
    // en: Two short flashes, then a pause: a pattern no other sketch on the board shows by accident.
    // ja: 短く2回光ってから休む。ほかのスケッチがたまたま出す光り方と区別できる。
    for (int i = 0; i < 2; i++) {
        digitalWrite(LED_BUILTIN, HIGH);
        delay(100);
        digitalWrite(LED_BUILTIN, LOW);
        delay(150);
    }
    delay(500);

    // en: Nothing is lost while no terminal is open: the line just is not sent.
    // ja: 端末を開いていない間は送らないだけで、スケッチは止まらない。
    SerialSoftUSB.print("hello from WeAct CH32V003F4U6 ");
    SerialSoftUSB.println(count++);
}
