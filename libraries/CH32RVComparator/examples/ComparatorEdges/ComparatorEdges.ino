// en: Compare two voltages with the chip's comparator, and count the crossings by interrupt.
// ja: 内蔵のコンパレータで2つの電圧を比べ、入れ替わった回数を割り込みで数える。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* requires: CH32RV_CMP_LAYOUT */

#include <CH32RVComparator.h>

/* en: 1: the sketch drives the two inputs itself (no wiring). 0: compare outside voltages.
 * ja: 1: 2つの入力をスケッチが自分で動かす（配線不要）。0: 外からの電圧を比べる。 */
#define SELF_TEST 1

/* en: +, - and output pins of comparator 1. Each series has its own (see the library README).
 * ja: コンパレータ1の + 、- 、出力の端子。系列ごとに決まっている（ライブラリのREADME）。 */
#if defined(CH32RV_SERIES_CH32X035) || defined(CH32RV_SERIES_CH32X033)
static const int PLUS_PIN = PA0, MINUS_PIN = PC3, OUT_PIN = PA1;
#elif defined(CH32RV_SERIES_CH32V205)
static const int PLUS_PIN = PA2, MINUS_PIN = PB1, OUT_PIN = PB12;
#elif defined(CH32RV_SERIES_CH32L103) || defined(CH32RV_SERIES_CH32M103)
static const int PLUS_PIN = PA2, MINUS_PIN = PB1, OUT_PIN = PB0;
#elif defined(CH32RV_SERIES_CH32V007) || defined(CH32RV_SERIES_CH32M007)
static const int PLUS_PIN = PC5, MINUS_PIN = PC2, OUT_PIN = PC0;
#else   // en: CH32H415 / H416 / H417
static const int PLUS_PIN = PB0, MINUS_PIN = PB1, OUT_PIN = PB12;
#endif

static CH32RVComparator comparator(1);
static volatile uint32_t crossings;

static void onCrossing()
{
    crossings++;
}

#if SELF_TEST
/* en: One input high and the other low: + above - with `plusHigh`, below it without.
 * ja: 片方の入力をHigh、もう片方をLowにする。plusHighなら + の方が高い。 */
static void driveInputs(bool plusHigh)
{
    digitalWrite(PLUS_PIN, plusHigh ? HIGH : LOW);
    digitalWrite(MINUS_PIN, plusHigh ? LOW : HIGH);
}
#endif

void setup()
{
    Serial.begin(115200);
#if SELF_TEST
    pinMode(PLUS_PIN, OUTPUT);
    pinMode(MINUS_PIN, OUTPUT);
    driveInputs(false);
#endif
    /* en: The nearest step the chip has. It keeps noise around the crossing from counting as many.
     * ja: 石が持つ段階のうち近いもの。境目の雑音を何回も数えないためのもの。 */
    comparator.setHysteresis(25);
    if (!comparator.begin(PLUS_PIN, MINUS_PIN, OUT_PIN)) {
        Serial.println("This package does not have these comparator pins");
        while (true) {
            delay(1000);
        }
    }
    delay(1);
    crossings = 0;
    attachInterrupt(digitalPinToInterrupt(OUT_PIN), onCrossing, CHANGE);
}

void loop()
{
#if SELF_TEST
    static bool plusHigh = false;
    plusHigh = !plusHigh;
    driveInputs(plusHigh);
#endif
    delay(500);
    Serial.print(comparator.read() ? "+ is higher" : "- is higher");
    Serial.print(", crossings ");
    Serial.println(crossings);
}
