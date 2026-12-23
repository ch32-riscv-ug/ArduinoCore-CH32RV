// en: Ask an HTTP server for a newer sketch and install it (HTTPUpdate): once at start, then every minute.
// ja: HTTP サーバーに新しいスケッチがあるか聞き、あれば入れ替える（HTTPUpdate）。起動時に 1 回、その後は 1 分ごと。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

/* requires: ETHERNET */

#include <CH32RV.h>
#include <Network.h>
#include <HTTPUpdate.h>

// en: What this sketch calls itself. The server answers 304 (nothing newer) when it has this version.
// ja: このスケッチの版。サーバーが同じ版を持っていれば 304（新しいものは無い）を返す。
static const char *VERSION = "1";
// en: The image on the PC (README: server.py).
// ja: PC に置いたイメージ（README: server.py）。
static const char *UPDATE_URL = "http://192.168.1.10:8000/sketch.bin";

static void check()
{
    NetworkClient client;
    // en: With a newer image this does not return: the board restarts into it.
    // ja: 新しいイメージがあれば、ここからは戻らない（入れ替えて再起動する）。
    switch (httpUpdate.update(client, UPDATE_URL, VERSION)) {
    case HTTP_UPDATE_NO_UPDATES:
        Serial.println("no update");
        break;
    case HTTP_UPDATE_FAILED:
        Serial.printf("update failed (%d): %s\r\n", httpUpdate.getLastError(), httpUpdate.getLastErrorString().c_str());
        break;
    case HTTP_UPDATE_OK:
        break;
    }
}

void setup()
{
    Serial.begin(115200);
    delay(100);
    if (!ETH.begin()) {
        Serial.println("ETH.begin() failed");
        return;
    }
    while (!ETH.hasIP()) {
        delay(100);
    }
    Serial.printf("version %s at ", VERSION);
    Serial.println(ETH.localIP());
    httpUpdate.onProgress([](int done, int all) {
        Serial.printf("%d / %d\r\n", done, all);
    });
    check();
}

void loop()
{
    static uint32_t last;
    if (ETH.hasIP() && millis() - last >= 60000) {
        last = millis();
        check();
    }
}
