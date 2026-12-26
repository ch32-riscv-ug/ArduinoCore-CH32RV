// en: Measure, print, sleep: read the supply voltage every 10 seconds and spend the time between in lightSleep().
// ja: 測って、出して、眠る。10秒ごとに電源電圧を読み、間はlightSleep()で眠る。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

#include <CH32RV.h>

const uint32_t SLEEP_SECONDS = 10;

void setup()
{
    Serial.begin(115200, SERIAL_8N1, RX, TX);
    // en: Stay awake for 3 s after every reset: a debug probe can connect and upload in this time, which it may not
    // en: manage while the chip sleeps.
    // ja: リセットのあと3秒は起きている。眠っている間はプローブがつながらないことがあるので、書き込める時間を作る。
    Serial.println("Awake for 3 s (upload now if you want to), then measuring");
    delay(3000);
}

void loop()
{
    // en: millis() goes on through the sleep, so the lines are 10 seconds apart.
    // ja: millis()は眠っている間も進むので、行の間は10秒になる。
    Serial.print(millis() / 1000);
    Serial.print(" s: supply ");
    Serial.print(CH32RV.getVddMillivolts());
    Serial.println(" mV");

    // en: lightSleep() sends what Serial still holds, stops the clocks, and returns here with every variable kept.
    // ja: lightSleep()はSerialに残った分を送り、クロックを止め、変数を残したままここへ戻る。
    CH32RV.enableTimerWakeup(SLEEP_SECONDS * 1000000ULL);
    if (CH32RV.lightSleep() != CH32RVSleepResult::Ok) {
        delay(SLEEP_SECONDS * 1000);
    }
}
