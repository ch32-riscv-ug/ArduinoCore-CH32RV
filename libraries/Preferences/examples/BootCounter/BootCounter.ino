// en: Count the starts of the board in the internal flash - arduino-esp32's Preferences API.
// ja: ボードが起動した回数を内蔵のフラッシュに残す。arduino-esp32のPreferencesのAPI。
// en: Operation: README.md.
// ja: 操作: README.ja.md。

#include <Preferences.h>

static Preferences preferences;

void setup()
{
    Serial.begin(115200);
    delay(300);

    // en: A namespace keeps this sketch's names apart from a library's. Up to 15 characters, like a key.
    // ja: 名前空間は、スケッチの名前とライブラリの名前が混ざらないようにする。キーと同じく15文字まで。
    preferences.begin("app");

    // en: 0 is what comes back when nothing has been stored under this key.
    // ja: このキーで何も保存していなければ、0が返る。
    const uint32_t starts = preferences.getUInt("starts", 0) + 1;

    // en: Each put that changes a value erases flash: put when something changes, not on a timer.
    // ja: 値が変わるputは、毎回フラッシュを消す。時間ごとではなく、変わったときに書く。
    const bool saved = preferences.putUInt("starts", starts) == sizeof starts;
    preferences.end();

    Serial.print("start ");
    Serial.println(starts);
    if (!saved) {
        Serial.println("not saved");
    }
}

void loop()
{
}
