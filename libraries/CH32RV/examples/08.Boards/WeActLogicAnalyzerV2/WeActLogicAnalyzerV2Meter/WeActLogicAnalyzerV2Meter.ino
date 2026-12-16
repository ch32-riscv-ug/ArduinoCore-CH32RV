// en: A 16-channel frequency and duty meter on the WeAct Logic Analyzer V2's terminals D0-D15: once a second, each
// en: line's level, frequency and duty on the USB-C port. KEY picks the IO level (the input threshold follows it).
// ja: WeAct Logic Analyzer V2の端子D0〜D15で、16本の周波数・デューティ計。1秒ごとに各線のレベル・周波数・デューティを
// ja: USB-Cの口に出す。KEYでIO電圧を選ぶ(入力のしきい値もそれに従う)。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。
/* board: WEACT_LA_V2 */

#include <CH32RV.h>
#include <CH32RVLogicCapture.h>
#include <CH32RVUsbDevice.h>

#ifndef CH32RV_WEACT_CONFIG_ADDR
#error "Pick the board WeAct Logic Analyzer V2"
#endif

CH32RVUsbDevice device;
CH32RVUsbDeviceCdcSerial usb(device, "WeAct LA V2 Meter");
CH32RVLogicCapture logic;

// en: D0-D15 are the UHSIF's DATA0-DATA15, so one 16-bit sample holds all of them (bit n = Dn).
// ja: D0〜D15はUHSIFのDATA0〜DATA15なので、16ビットの1サンプルに全部入る(bit n = Dn)。
static const uint32_t SAMPLES = 65472;  // en: two halves of 32736 / ja: 32736の半分が2つ
static uint16_t buf[SAMPLES] CH32RV_DMA_MEM __attribute__((aligned(32)));

static const uint32_t GATE_RATE = 6250000;   // en: the slowest UHSIF rate / ja: UHSIFのいちばん遅い速さ
static const uint32_t FAST_RATE = 200000000;  // en: the fastest / ja: いちばん速い

// en: The gate: every half at 6.25 MS/s for 1 s, edges timed in samples. A half the sketch could not take in time
// en: (overruns) breaks the run; the lines' state starts again after it and only the samples looked at count.
// ja: ゲート: 6.25 MS/sの半分を1秒ぶん全部見て、変化の時刻をサンプルの数で取る。間に合わなかった半分(overruns)で
// ja: 続きが切れたら、線の状態はその後から始め直し、見たサンプルだけを数える。
struct Line {
    uint32_t rises;
    uint64_t firstRise, lastRise;  // en: sample numbers / ja: サンプルの番号
    uint64_t highSamples;
    uint64_t riseAt;
};
static Line lines[16];
static uint64_t looked;     // en: samples looked at / ja: 見たサンプル
static uint64_t position;   // en: the number of the next sample / ja: 次のサンプルの番号
static uint16_t previous;
static uint16_t highNow;    // en: lines high at the end of the gate / ja: ゲートの終わりにHだった線
static bool running;

static void gateStart()
{
    memset(lines, 0, sizeof lines);
    looked = position = 0;
    running = false;
    logic.begin(CH32RVLogicUhsif::Data, GATE_RATE);
    logic.startContinuous(buf, SAMPLES);
}

static void gateHalf(const uint16_t *half, uint32_t n, bool joined)
{
    uint32_t i = 0;
    if (!joined || !running) {
        // en: A fresh start: the first sample sets the state; a line high now is timed from here.
        // ja: 始め直し: 最初のサンプルで状態を決める。いまHの線はここから時間を数える。
        previous = half[0];
        for (int b = 0; b < 16; b++) {
            lines[b].riseAt = position;
        }
        i = 1;
        running = true;
    }
    for (; i < n; i++) {
        const uint16_t s = half[i];
        uint16_t changed = s ^ previous;
        while (changed) {
            const int b = __builtin_ctz(changed);
            changed &= changed - 1;
            Line &l = lines[b];
            const uint64_t at = position + i;
            if (s & (1u << b)) {
                if (l.rises == 0) {
                    l.firstRise = at;
                }
                l.lastRise = at;
                l.rises++;
                l.riseAt = at;
            } else {
                l.highSamples += at - l.riseAt;
            }
        }
        previous = s;
    }
    position += n;
    looked += joined ? n : n - 1;
}

static void gateEnd()
{
    logic.stop();
    logic.end();
    // en: Lines still high: their high time up to the end.
    // ja: まだHの線: 終わりまでのHの時間を足す。
    highNow = previous;
    for (int b = 0; b < 16; b++) {
        if (highNow & (1u << b)) {
            lines[b].highSamples += position - lines[b].riseAt;
        }
    }
}

// en: The fast look: one half at 200 MS/s (164 us) for what the gate's 6.25 MS/s cannot follow (above ~3 MHz).
// ja: 速い一瞥: 200 MS/sで半分1つ(164 us)。ゲートの6.25 MS/sでは追えない速さ(約3 MHz以上)のため。
static float fastHz[16];

static void fastLook()
{
    for (int b = 0; b < 16; b++) {
        fastHz[b] = 0;
    }
    if (!logic.begin(CH32RVLogicUhsif::Data, FAST_RATE) || !logic.startContinuous(buf, SAMPLES)) {
        return;
    }
    const uint16_t *half = nullptr;
    const uint32_t t0 = millis();
    while (!(half = logic.readBuffer()) && millis() - t0 < 10) {
    }
    logic.stop();
    if (!half) {
        logic.end();
        return;
    }
    uint32_t rises[16] = {}, first[16] = {}, last[16] = {};
    for (uint32_t i = 1; i < SAMPLES / 2; i++) {
        uint16_t up = half[i] & ~half[i - 1];
        while (up) {
            const int b = __builtin_ctz(up);
            up &= up - 1;
            if (rises[b]++ == 0) {
                first[b] = i;
            }
            last[b] = i;
        }
    }
    const float rate = (float)logic.sampleRate();
    for (int b = 0; b < 16; b++) {
        if (rises[b] >= 3) {
            fastHz[b] = rate * (float)(rises[b] - 1) / (float)(last[b] - first[b]);
        }
    }
    logic.end();
}

static const char *const kPads[16] = {"PD10", "PD11", "PD12", "PD13", "PD14", "PD15", "PF0", "PF1",
                                      "PF2",  "PC6",  "PC7",  "PC8",  "PC9",  "PA13", "PA14", "PA15"};

static void printHz(float hz)
{
    if (hz >= 1e6f) {
        usb.printf("%10.4f MHz", (double)(hz / 1e6f));
    } else if (hz >= 1e3f) {
        usb.printf("%10.4f kHz", (double)(hz / 1e3f));
    } else {
        usb.printf("%10.3f Hz ", (double)hz);
    }
}

static void report(uint32_t overruns)
{
    const float rate = (float)GATE_RATE;
    usb.printf("\r\n--- IO level %u mV, gate %.3f s (%lu halves late) ---\r\n", (unsigned)CH32RV.getVio18Millivolts(),
               (double)(looked / rate), (unsigned long)overruns);
    for (int b = 0; b < 16; b++) {
        const Line &l = lines[b];
        usb.printf("D%-2d %-4s ", b, kPads[b]);
        if (fastHz[b] > 2.5e6f) {
            // en: Too fast for the gate: the 200 MS/s look's frequency; no duty.
            // ja: ゲートには速すぎる: 200 MS/sの一瞥の周波数。デューティは出さない。
            usb.print("toggling ");
            printHz(fastHz[b]);
            usb.print("  (200 MS/s look)\r\n");
        } else if (l.rises >= 2) {
            const float hz = rate * (float)(l.rises - 1) / (float)(l.lastRise - l.firstRise);
            usb.print("toggling ");
            printHz(hz);
            usb.printf("  duty %5.1f %%\r\n", (double)(100.0f * (float)l.highSamples / (float)looked));
        } else if (l.rises == 1 || (l.highSamples != 0 && l.highSamples != looked)) {
            usb.print("changed once or twice\r\n");
        } else {
            usb.print((highNow & (1u << b)) ? "high\r\n" : "low\r\n");
        }
    }
}

// en: The IO levels and their colours, as in WeActLogicAnalyzerV2Basic.
// ja: IO電圧とその色。WeActLogicAnalyzerV2Basicと同じ。
struct Level {
    uint16_t mv;
    uint8_t r, g, b;
};
static const Level kLevels[] = {{3300, 128, 128, 0}, {2500, 128, 64, 0}, {1800, 128, 0, 128}, {1200, 128, 0, 0}};
static uint8_t level;

// en: The RGB LED: the level's colour, dim; a flash at each report, white when some line toggles.
// ja: RGB LED: 電圧の色で暗く。報告のたびに光り、変化中の線があれば白。
static uint32_t flashAt;
static bool flashing;

static void ledLevel()
{
    const Level &l = kLevels[level];
    rgbLedWrite(PIN_RGB_LED, l.r / 16, l.g / 16, l.b / 16);
}

static void ledFlash(bool white)
{
    const Level &l = kLevels[level];
    if (white) {
        rgbLedWrite(PIN_RGB_LED, 40, 40, 40);
    } else {
        rgbLedWrite(PIN_RGB_LED, l.r / 4, l.g / 4, l.b / 4);
    }
    flashAt = millis();
    flashing = true;
}

void setup()
{
    usb.begin(115200);
    device.begin();
    pinMode(PIN_BUTTON, INPUT_PULLDOWN);
    // en: The terminals stay inputs (as after reset): nothing is driven into what they are wired to.
    // ja: 端子は入力のまま(リセット後と同じ)。つないだ先には何も出さない。
    CH32RV.setVio18Millivolts(kLevels[level].mv);
    ledLevel();
    gateStart();
}

void loop()
{
    static uint32_t gateAt = millis(), overrunsSeen;
    if (const uint16_t *half = logic.readBuffer()) {
        // en: Halves are lost only when one is filled again before it was taken (overruns): with none since the
        // en: last half, this one follows it.
        // ja: 半分が失われるのは、受け取る前に埋め直されたとき(overruns)だけ。前の半分から増えていなければ、これは続き。
        const uint32_t o = logic.overruns();
        gateHalf(half, SAMPLES / 2, o == overrunsSeen);
        overrunsSeen = o;
    }

    // en: KEY: the next IO level; the reading starts again.
    // ja: KEY: 次のIO電圧。測り直す。
    static bool pressed;
    static uint32_t edgeAt;
    const bool now = digitalRead(PIN_BUTTON) == HIGH;
    if (now != pressed && millis() - edgeAt >= 50) {
        edgeAt = millis();
        pressed = now;
        if (pressed) {
            level = (level + 1) % (sizeof kLevels / sizeof kLevels[0]);
            CH32RV.setVio18Millivolts(kLevels[level].mv);
            ledLevel();
            logic.stop();
            logic.end();
            gateStart();
            overrunsSeen = 0;
            gateAt = millis();
        }
    }

    if (flashing && millis() - flashAt >= 80) {
        flashing = false;
        ledLevel();
    }

    if (millis() - gateAt >= 1000) {
        const uint32_t overruns = logic.overruns();
        gateEnd();
        fastLook();
        report(overruns);
        bool toggling = false;
        for (int b = 0; b < 16; b++) {
            toggling |= lines[b].rises >= 2 || fastHz[b] > 0;
        }
        ledFlash(toggling);
        gateStart();
        overrunsSeen = 0;
        gateAt = millis();
    }
}
