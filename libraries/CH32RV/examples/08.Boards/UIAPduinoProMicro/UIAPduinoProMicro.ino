// en: Blink the UIAPduino Pro Micro's LED (LED_BUILTIN), with USB alone.
// ja: UIAPduino Pro MicroのLED（LED_BUILTIN）を点滅させる（USBだけで動く）。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* board: UIAPDUINO_V003_V14 */

// en: The board's USB is the bootloader's (it uploads over HID). CH32V003 has no USB peripheral: while the sketch
// en: runs, the USB does nothing unless the sketch drives it (SerialSoftUSB). This sketch does not, so the LED is
// en: what you can see.
// ja: 基板のUSBはブートローダーのもの（HIDで書き込む）。CH32V003にUSBの周辺機能は無く、スケッチが動いている間、
// ja: USBはスケッチが動かさない限り（SerialSoftUSB）何もしない。このスケッチは動かさないので、目に見えるのはLEDだけ。
//
// en: Uploading: with the factory bootloader, every upload needs RESET held while the USB is plugged in. The IDE
// en: uploads with no RESET only after the bootloader is updated to this core's (the example SoftUsbBootloader,
// en: IMAGE image_uiapduino_softreboot) and only while the running sketch drives SerialSoftUSB - this one does not, so even
// en: then its next upload needs RESET. README.md has the steps.
// ja: 書き込み: 出荷時のブートローダーでは、毎回RESETを押したままUSBをつなぐ。IDEがRESETなしで書けるのは、
// ja: ブートローダーをこのコアのもの（例のSoftUsbBootloader、IMAGEはimage_uiapduino_softreboot）に更新したうえで、
// ja: 動いているスケッチがSerialSoftUSBを動かしているときだけ。このスケッチは動かさないので、更新した後も次の
// ja: 書き込みはRESETが要る。手順はREADME.ja.md。
//
// en: To see Serial, wire a USB-UART adapter to TX = 15 (PD5) and RX = 16 (PD6), and call
// en: Serial.begin(115200). With a WCH-LinkE on SWIO (11 = PD1), SerialSDI or SerialDMSeq needs no wires.
// ja: Serialを見るには、USB-UARTの変換器をTX = 15（PD5）とRX = 16（PD6）につなぎ、
// ja: Serial.begin(115200)を呼ぶ。WCH-LinkEをSWIO（11 = PD1）につなげば、SerialSDIかSerialDMSeqで配線なしに読める。

// en: LED_BUILTIN is the board's own LED, as the board definition names it: on the UIAPduino Pro Micro CH32V003 V1.4
// en: it is PC0, the pin printed 2 (D2), and High lights it. A UIAPduino with another chip names its own (the LED
// en: moved to PC3 on the V006 boards), so a sketch written with LED_BUILTIN runs on each unchanged. The printed
// en: numbers work too: digitalWrite(2, HIGH) reaches the same PC0 here.
// ja: LED_BUILTINは、ボードの定義が決める基板のLED: UIAPduino Pro Micro CH32V003 V1.4ではPC0（印刷の2 = D2）で、Highで
// ja: 点灯する。ほかの石のUIAPduinoは自分のLEDを決める（V006の板ではPC3に変わった）ので、LED_BUILTINで書けばどの板でも
// ja: そのまま動く。印刷の番号でも書ける: ここではdigitalWrite(2, HIGH)も同じPC0になる。
#ifndef LED_BUILTIN
#error "Pick a UIAPduino board: it names its LED (LED_BUILTIN)"
#endif
static const int LED_PIN = LED_BUILTIN;

// en: Pads the board keeps for itself: 13 / 14 (PD3 / PD4) are the bootloader's USB, 11 (PD1) is SWIO,
// en: 17 (PD7) is RESET. Leave them alone so the board can still be uploaded to and recovered.
// ja: 基板が使う端子: 13 / 14（PD3 / PD4）はブートローダーのUSB、11（PD1）はSWIO、17（PD7）はRESET。
// ja: 書き込みと復旧ができるように、これらは使わない。

void setup()
{
    pinMode(LED_PIN, OUTPUT);
}

void loop()
{
    // en: Two short flashes, then a pause: a pattern no other sketch on the board shows by accident.
    // ja: 短く2回光ってから休む。ほかのスケッチがたまたま出す光り方と区別できる。
    for (int i = 0; i < 2; i++) {
        digitalWrite(LED_PIN, HIGH);
        delay(100);
        digitalWrite(LED_PIN, LOW);
        delay(150);
    }
    delay(700);
}
