// en: Put one of the chip's clocks on a pin, to measure it or to clock another chip.
// ja: チップのクロックを端子に出す。周波数を測ったり、ほかの石にクロックを渡したりできる。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* requires: CH32RV_MCO_PIN */

#include <CH32RV.h>

/* en: The internal oscillator, which runs in every configuration. Others: README.md.
 * ja: どの設定でも動いている内蔵の発振器。ほかの選択肢: README.ja.md。 */
static const uint8_t SOURCE = CH32RV_MCO_HSI;

void setup()
{
    Serial.begin(115200);
}

void loop()
{
    /* en: On for five seconds, off for one. ja: 5秒出して、1秒止める。 */
    if (!CH32RV.setClockOutput(SOURCE)) {
        Serial.println("This part has no such clock output");
    } else {
        Serial.println("clock on");
    }
    delay(5000);
    CH32RV.setClockOutput(0);                // en: the pin is an input again / ja: 端子は入力に戻る
    Serial.println("clock off");
    delay(1000);
}
