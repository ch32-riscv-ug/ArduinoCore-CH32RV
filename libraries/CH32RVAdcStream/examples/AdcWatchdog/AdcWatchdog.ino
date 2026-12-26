// en: Let the ADC watch a voltage by itself: every conversion is compared with a range in hardware.
// ja: ADC自身に電圧を見張らせる: 変換のたびに、範囲から出ていないかをハードウェアが比べる。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* requires: ADC1, A0 */

#include <CH32RVAdcStream.h>

/* en: 1: the pin's own pull-up and pull-down make the voltage (nothing connected to the pin). 0: watch an outside voltage.
 * ja: 1: 端子のプルアップとプルダウンで電圧を作る（端子には何もつながない）。0: 外からの電圧を見張る。 */
#define SELF_TEST 1

static const pin_size_t INPUT_PIN = A0;      // en: change to your pin / ja: 自分の端子に変える
/* en: The range, in percent of the supply voltage. ja: 範囲。電源電圧に対する百分率。 */
static const uint32_t LOW_PERCENT = 0, HIGH_PERCENT = 50;
static const uint32_t RATE = 10000;          // conversions per second
static const uint16_t SAMPLES = 32;          // per half

static CH32RVAdcStream adc;
static uint16_t buffer[2 * SAMPLES];

void setup()
{
    Serial.begin(115200);
    if (!adc.begin(INPUT_PIN, RATE)) {
        Serial.println("This pin has no ADC input");
        while (true) {
            delay(1000);
        }
    }
    const uint32_t full = 1u << CH32RV_ADC_BITS;
    adc.setWatchdog(full * LOW_PERCENT / 100, full * HIGH_PERCENT / 100 - 1);
    adc.startContinuous(buffer, SAMPLES);
}

void loop()
{
#if SELF_TEST
    static bool up;
    up = !up;
    pinMode(INPUT_PIN, up ? INPUT_PULLUP : INPUT_PULLDOWN);
    delay(10);
    adc.watchdogTripped();                   // en: drops what the change itself did / ja: 切り替えの途中の分を捨てる
#endif
    /* en: Free for other work: a value outside the range is caught even if it lasts only one conversion.
     * ja: ここはほかの仕事をしていてよい。範囲の外が 1 回の変換の間だけでも、見逃さない。 */
    delay(1000);
    Serial.print(adc.watchdogTripped() ? "OUTSIDE the range" : "inside the range");
    Serial.print(", now ");
    Serial.println(buffer[0]);
}
