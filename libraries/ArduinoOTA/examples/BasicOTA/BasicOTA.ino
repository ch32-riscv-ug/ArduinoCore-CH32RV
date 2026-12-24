// en: Take a new sketch over the network: the board shows up as a network port in the IDE (ArduinoOTA).
// ja: ネットワーク越しに新しいスケッチを受け取る。IDE にネットワークのポートとして現れる（ArduinoOTA）。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

/* requires: ETHERNET */

#include <CH32RV.h>
#include <Network.h>
#include <ArduinoOTA.h>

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
    Serial.print("ready at ");
    Serial.println(ETH.localIP());

    // en: The name in the IDE's port list, and the password an upload must give.
    // ja: IDE のポートの一覧に出る名前と、書き込みに要るパスワード。
    ArduinoOTA.setHostname("ch32rv-ota");
    ArduinoOTA.setPassword("secret");
    ArduinoOTA.onStart([]() { Serial.println("upload starts"); });
    ArduinoOTA.onProgress([](unsigned int done, unsigned int all) {
        Serial.printf("%u / %u\r\n", done, all);
    });
    // en: After this the board restarts into the new sketch.
    // ja: この後、新しいスケッチで再起動する。
    ArduinoOTA.onEnd([]() { Serial.println("upload done"); });
    ArduinoOTA.onError([](ota_error_t error) { Serial.printf("upload failed (%d)\r\n", (int)error); });
    ArduinoOTA.begin();
}

void loop()
{
    // en: Call it often: an upload moves one piece a call.
    // ja: こまめに呼ぶ。書き込みは 1 回の呼び出しで 1 個ずつ進む。
    ArduinoOTA.handle();
}
