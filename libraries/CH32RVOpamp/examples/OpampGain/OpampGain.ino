// en: Amplify a small voltage with the op-amp's built-in gain, and read it with analogRead().
// ja: 内蔵オペアンプの増幅で小さな電圧を大きくして、analogRead()で読む。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* requires: OPA_PGA, ADC1 */

#include <CH32RVOpamp.h>

/* en: 1: the sketch drives the input itself, low and high in turn (no wiring). 0: amplify an outside voltage.
 * ja: 1: 入力をスケッチが自分でLowとHighに動かす（配線不要）。0: 外からの電圧を増幅する。 */
#define SELF_TEST 1
/* en: Tried from the first on; each op-amp has four of 4, 8, 16, 32 and 64.
 * ja: 前から順に試す。オペアンプごとに、4・8・16・32・64のうち4つを持つ。 */
static const uint8_t GAINS[] = {4, 8};

/* en: The pins each op-amp can use: unit, role (0 +, 1 -, 2 output), selection value, pin.
 * ja: オペアンプごとに使える端子。番号、役（0 + 、1 - 、2 出力）、選択の値、端子。 */
struct OpaPad {
    uint8_t unit, role, value, pin;
};
static const OpaPad opaPads[] = CH32RV_OPA_PADS;

static CH32RVOpamp opamp(1);
static int plusPin = -1, outPin = -1;
static uint8_t gain;

/* en: The first pin of a role that analogRead() can read and Serial does not use.
 * ja: その役の端子のうち、analogRead()で読めて、Serialが使わない最初のもの。 */
static int pickPin(uint8_t role)
{
    for (const OpaPad &pad : opaPads) {
        if (pad.unit == 1 && pad.role == role && digitalPinHasADC(pad.pin) && pad.pin != TX && pad.pin != RX) {
            return pad.pin;
        }
    }
    return -1;
}

static bool startOpamp()
{
    plusPin = pickPin(0);
    outPin = pickPin(2);
    for (uint8_t g : GAINS) {
        if (opamp.beginPga(plusPin, g, outPin)) {
            gain = g;
            return true;
        }
    }
    return false;
}

void setup()
{
    Serial.begin(115200);
    if (!startOpamp()) {
        Serial.println("No op-amp pins with the built-in gain on this package");
        while (true) {
            delay(1000);
        }
    }
    Serial.print("Input ");
    Serial.print(digitalPinToName(plusPin));
    Serial.print(", output ");
    Serial.print(digitalPinToName(outPin));
    Serial.print(", gain ");
    Serial.println(gain);
#if SELF_TEST
    pinMode(plusPin, OUTPUT);
#endif
}

void loop()
{
#if SELF_TEST
    static bool high = true;
    high = !high;
    digitalWrite(plusPin, high ? HIGH : LOW);
    delay(1);
    Serial.print(high ? "input high" : "input low");
#else
    Serial.print("input ");
    Serial.print(analogReadMilliVolts(plusPin));
    Serial.print(" mV");
#endif
    Serial.print(", output ");
    Serial.print(analogReadMilliVolts(outPin));
    Serial.println(" mV");
    delay(500);
}
