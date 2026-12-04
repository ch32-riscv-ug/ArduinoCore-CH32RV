// en: Read a TouchKey pad with touchRead() and say when a finger is on it.
// ja: touchRead()でTouchKeyのパッドを読み、指が触れたら知らせる。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

/* requires: A0 */

static const uint8_t PAD = A0;     // en: any analog pin / ja: アナログ端子ならどれでも

/* en: A touch raises the value (every series); one more than an eighth of the untouched value above it counts.
 *     The scale differs by series (TouchKey 0-4095, V003 0-16368, V002 / V004 / V005 0-65520), the share does
 *     not: a finger moved it by 30-70 % of the untouched value, noise by under 3 % (X035, V003, 2026-12-04).
 *     Raise the share's divisor if a light touch is missed, lower it if the line flickers.
 * ja: 触ると値が上がる（どの系列も）。触れていないときの値の1/8を超えて上がったら「触れた」とする。
 *     値の範囲は系列で違う（TouchKey 0〜4095、V003 0〜16368、V002 / V004 / V005 0〜65520）が、割合は同じ:
 *     指で触れていないときの値の30〜70 %動き、揺れは3 %未満だった（X035、V003、2026-12-04）。
 *     軽く触れて反応しないなら割る数を上げ、表示がちらつくなら下げる。 */
static const uint16_t THRESHOLD_DIVISOR = 8;

static uint16_t baseline, threshold;
static bool touched;

void setup()
{
    Serial.begin(115200, SERIAL_8N1, RX, TX);
    // en: The untouched value: keep fingers off for the first half second.
    // ja: 触れていないときの値。最初の0.5秒は触れないでおく。
    uint32_t sum = 0;
    for (int i = 0; i < 16; i++) {
        sum += touchRead(PAD);
        delay(30);
    }
    baseline = (uint16_t)(sum / 16);
    threshold = baseline / THRESHOLD_DIVISOR;
    if (baseline == 0) {
        Serial.println("No TouchKey on this series or this pin");
        return;
    }
    Serial.print("Untouched: ");
    Serial.println(baseline);
}

void loop()
{
    if (baseline == 0) {
        return;
    }
    const uint16_t v = touchRead(PAD);
    const bool now = (uint32_t)v > (uint32_t)baseline + threshold;
    if (now != touched) {
        touched = now;
        Serial.print(now ? "touched   " : "released  ");
        Serial.print(v);
        Serial.print(" (untouched ");
        Serial.print(baseline);
        Serial.println(")");
    }
    delay(20);
}
