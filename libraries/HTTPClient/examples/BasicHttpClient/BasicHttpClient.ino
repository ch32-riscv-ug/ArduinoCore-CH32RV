// en: GET a page and POST a short text over HTTP with HTTPClient, and print the status, the size and any error.
// ja: HTTPClientでページをGETし、短い文をPOSTして、状態コード・大きさ・誤りを表示する。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

/* requires: ETHERNET */

#include <Network.h>
#include <HTTPClient.h>

static const char *GET_URL = "http://example.com/";        // en: or a PC on your network / ja: 手元のPCでもよい
static const char *POST_URL = "http://httpbin.org/post";
static const uint32_t PERIOD_MS = 30000;

static uint32_t lastRun;
static bool first = true;

static void report(const char *what, int code, HTTPClient &http)
{
    Serial.print(what);
    if (code < 0) {
        // en: Negative: the request did not get an answer (no connection, timeout, ...).
        // ja: 負の値は答えが得られなかったこと（接続できない、時間切れなど）。
        Serial.print(" failed: ");
        Serial.println(HTTPClient::errorToString(code));
        return;
    }
    Serial.print(" HTTP ");
    Serial.print(code);
    Serial.print(", Content-Length ");
    Serial.println(http.getSize());   // en: -1 for a chunked body / ja: chunkedの本文では-1
}

static void run()
{
    HTTPClient http;
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    if (http.begin(GET_URL)) {
        const int code = http.GET();
        report("GET", code, http);
        if (code == HTTP_CODE_OK) {
            // en: getString() keeps the whole body in RAM: writeToStream() for a large one.
            // ja: getString()は本文を全部RAMに持つ。大きい本文はwriteToStream()で。
            Serial.print("  body ");
            Serial.print(http.getString().length());
            Serial.println(" bytes");
        }
        http.end();
    }
    if (http.begin(POST_URL)) {
        http.addHeader("Content-Type", "text/plain");
        const int code = http.POST("hello from CH32RV");
        report("POST", code, http);
        if (code > 0) {
            Serial.println(http.getString());
        }
        http.end();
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
    Serial.print("Address ");
    Serial.println(ETH.localIP());
}

void loop()
{
    if (!ETH.hasIP()) {
        return;                                  // en: wait for the network to come back / ja: 復帰を待つ
    }
    if (first || millis() - lastRun >= PERIOD_MS) {
        first = false;
        lastRun = millis();
        run();
    }
}
