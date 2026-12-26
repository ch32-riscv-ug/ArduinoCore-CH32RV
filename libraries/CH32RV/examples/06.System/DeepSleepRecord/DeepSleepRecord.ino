// en: Measure once per wake, keep the readings in RAM through deepSleep(), and print them all every tenth time.
// ja: 起きるたびに1回測り、値をdeepSleep()の間もRAMに残して、10回ごとにまとめて出す。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

#include <CH32RV.h>

const uint32_t SLEEP_SECONDS = 2;
const uint32_t READINGS = 10;
const uint32_t MARKER = 0x5EC0BD01;

// en: The startup leaves CH32RV_NOINIT variables alone. After a power-on they hold anything, so the marker
// en: says whether they are ours.
// ja: CH32RV_NOINITの変数は起動時に初期化されない。電源を入れた直後は中身が決まっていないので、目印で
// ja: 自分が書いたものかを見分ける。
struct Record {
    uint32_t marker;
    uint32_t count;
    uint32_t millivolts[READINGS];
};
static Record record CH32RV_NOINIT;

void setup()
{
    Serial.begin(115200, SERIAL_8N1, RX, TX);
    if (record.marker != MARKER || record.count >= READINGS) {
        record.marker = MARKER;
        record.count = 0;
        // en: Stay awake for 3 s when starting afresh: a debug probe can connect and upload in this time, which it
        // en: may not manage while the chip sleeps.
        // ja: 最初から始めるときは3秒起きている。眠っている間はプローブがつながらないことがあるので、書き込める
        // ja: 時間を作る。
        Serial.println("Starting afresh; awake for 3 s (upload now if you want to)");
        delay(3000);
    }

    record.millivolts[record.count++] = CH32RV.getVddMillivolts();

    if (record.count == READINGS) {
        for (uint32_t i = 0; i < READINGS; i++) {
            Serial.print(record.millivolts[i]);
            Serial.print(i + 1 < READINGS ? ", " : " mV\r\n");
        }
    }

    // en: Only for the next deepSleep(), so ask every time. False: this chip loses its RAM there.
    // ja: 次のdeepSleep()だけに効くので、毎回頼む。falseなら、このチップではRAMが消える。
    if (!CH32RV.keepRamInDeepSleep()) {
        Serial.println("This chip cannot keep its RAM in deepSleep()");
        return;
    }
    CH32RV.enableTimerWakeup(SLEEP_SECONDS * 1000000ULL);
    CH32RV.deepSleep();     // en: wakes at setup() / ja: 起きるとsetup()から
}

void loop() {}
