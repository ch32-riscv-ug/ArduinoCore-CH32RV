// en: Keep a name and an interval in the internal flash, changed over the serial terminal.
// ja: 名前と間隔を内蔵のフラッシュに残し、シリアルターミナルから変える。
// en: Operation: README.md.
// ja: 操作: README.ja.md。

#include <Preferences.h>

// en: The flash for the values. Without this line the library takes 512 bytes to 16 KiB by series, at the end of the
//     flash. The values take at most half of it. To keep CH32RV_FLASH_STORE areas of the sketch where they are, add a
//     name that sorts before theirs: PREFERENCES_AREA(1024, a_prefs);
// ja: 値を置くフラッシュの大きさ。この行が無ければ、系列によって512バイト〜16KBをフラッシュの末尾に取る。
//     値に使えるのは半分まで。スケッチのCH32RV_FLASH_STOREの位置を動かしたくないときは、それより前に並ぶ名前を
//     付ける: PREFERENCES_AREA(1024, a_prefs);
PREFERENCES_AREA(1024);

static Preferences preferences;
static char name[16];
static uint32_t interval;
static char line[32];
static uint8_t used;

static void load()
{
    // en: Read only: nothing is written, and begin() returns false while nothing has been saved.
    // ja: 読み出し専用で開く。何も書かず、まだ何も保存していなければbegin()はfalseを返す。
    const bool saved = preferences.begin("settings", true);
    if (preferences.getString("name", name, sizeof name) == 0) {
        strcpy(name, "ch32");
    }
    interval = preferences.getUInt("interval", 500);
    preferences.end();

    Serial.print(saved ? "saved: " : "defaults: ");
    Serial.print(name);
    Serial.print(", ");
    Serial.print(interval);
    Serial.println(" ms");
}

static void command()
{
    preferences.begin("settings");
    if (!strncmp(line, "name ", 5)) {
        line[5 + sizeof name - 1] = 0;
        preferences.putString("name", line + 5);
    } else if (!strncmp(line, "interval ", 9)) {
        preferences.putUInt("interval", atol(line + 9));
    } else if (!strcmp(line, "forget")) {
        preferences.clear();
    } else {
        Serial.println("name <text> / interval <ms> / forget");
    }
    preferences.end();
    load();
}

void setup()
{
    Serial.begin(115200);
    delay(300);
    load();
}

void loop()
{
    while (Serial.available()) {
        const char c = Serial.read();
        if (c == '\n' || c == '\r') {
            line[used] = 0;
            if (used) {
                command();
            }
            used = 0;
        } else if (used < sizeof line - 1) {
            line[used++] = c;
        }
    }
}
