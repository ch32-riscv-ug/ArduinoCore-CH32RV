// en: Convert two pins together on a timer's tick, while the sketch keeps calling analogRead() on a third.
// ja: 2本の端子をタイマーの刻みでまとめて変換する。その間もスケッチはanalogRead()を呼び続ける。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* requires: ADC1, A0, A1, A2 */

#include <CH32RVAdcInjected.h>

/* en: 1: the pins' own pull-up and pull-down make the voltages (nothing connected to them). 0: outside voltages.
 * ja: 1: 端子のプルアップとプルダウンで電圧を作る（端子には何もつながない）。0: 外からの電圧。 */
#define SELF_TEST 1

/* en: Up to four pins, converted one right after the other. ja: 4本まで。続けて変換する。 */
static const pin_size_t PINS[] = { A0, A1 };
static const uint8_t COUNT = sizeof(PINS) / sizeof(PINS[0]);
static const pin_size_t OTHER_PIN = A2;      // en: read by the sketch itself / ja: スケッチが自分で読む端子
static const uint32_t RATE = 1000;           // rounds per second

static CH32RVAdcInjected adc;
static volatile uint32_t sum[COUNT];
static volatile uint16_t rounds;

/* en: Runs in the ADC's interrupt after every round: keep it short.
 * ja: 1回分の変換が終わるたびにADCの割り込みの中で呼ばれる。短く終える。 */
static void onRound(const uint16_t *values, uint8_t count)
{
    for (uint8_t i = 0; i < count; i++) {
        sum[i] = sum[i] + values[i];
    }
    rounds = rounds + 1;
}

void setup()
{
    Serial.begin(115200);
    adc.onRound(onRound);
    if (!adc.begin(PINS, COUNT) || !adc.startTimer(RATE)) {
        Serial.println("No ADC input on a pin, or no timer free for the ADC");
        while (true) {
            delay(1000);
        }
    }
#if SELF_TEST
    pinMode(PINS[0], INPUT_PULLUP);
    pinMode(PINS[1], INPUT_PULLDOWN);
#endif
    Serial.print("Rounds per second: ");
    Serial.println(adc.rate());
}

void loop()
{
    /* en: The sketch's own work. The rounds go on at the timer's rate whatever happens here.
     * ja: スケッチ自身の仕事。ここで何をしていても、変換はタイマーの刻みで続く。 */
    uint32_t reads = 0;
    const uint32_t start = millis();
    while (millis() - start < 1000) {
        analogRead(OTHER_PIN);
        reads++;
    }

    uint32_t total[COUNT];
    noInterrupts();
    const uint16_t n = rounds;
    rounds = 0;
    for (uint8_t i = 0; i < COUNT; i++) {
        total[i] = sum[i];
        sum[i] = 0;
    }
    interrupts();

    Serial.print(n);
    Serial.print(" rounds, averages");
    for (uint8_t i = 0; i < COUNT; i++) {
        Serial.print(' ');
        Serial.print(n ? total[i] / n : 0);
    }
    Serial.print(", analogRead() ");
    Serial.print(reads);
    Serial.println(" times meanwhile");
}
