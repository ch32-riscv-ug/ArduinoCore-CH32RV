/* HTTPUpdate: fetch a new sketch over HTTP and install it (arduino-esp32's
 * HTTPUpdate: the same names, results and error codes). HTTPClient gets it,
 * Update stages and checks it.
 *
 *     NetworkClient client;
 *     switch (httpUpdate.update(client, "http://192.168.1.10:8000/new.bin", "1.2")) {
 *     case HTTP_UPDATE_NO_UPDATES: break;                       // the server said 304
 *     case HTTP_UPDATE_FAILED: Serial.println(httpUpdate.getLastErrorString()); break;
 *     case HTTP_UPDATE_OK: break;                               // not reached: it restarted
 *     }
 *
 * currentVersion goes to the server as If-None-Match: "<currentVersion>", so
 * a server that names the image's version in its ETag answers 304 by itself.
 * https:// with a NetworkClientSecure as the client.
 *
 * The image is not checked against the chip: the server has to hand out the
 * image built for this board.
 *
 * Not here (arduino-esp32 has them): updateSpiffs() / updateFatfs(), the
 * x-ESP32-* request headers, setMD5sum(). */
#pragma once

#include <Arduino.h>
#include <CH32RVCallback.h>
#include <HTTPClient.h>
#include <Update.h>

#define HTTP_UE_TOO_LESS_SPACE           (-100)
#define HTTP_UE_SERVER_NOT_REPORT_SIZE   (-101)
#define HTTP_UE_SERVER_FILE_NOT_FOUND    (-102)
#define HTTP_UE_SERVER_FORBIDDEN         (-103)
#define HTTP_UE_SERVER_WRONG_HTTP_CODE   (-104)
#define HTTP_UE_SERVER_FAULTY_MD5        (-105)
#define HTTP_UE_BIN_VERIFY_HEADER_FAILED (-106)
#define HTTP_UE_BIN_FOR_WRONG_FLASH      (-107)
#define HTTP_UE_NO_PARTITION             (-108)

enum HTTPUpdateResult {
    HTTP_UPDATE_FAILED,
    HTTP_UPDATE_NO_UPDATES,
    HTTP_UPDATE_OK
};
typedef HTTPUpdateResult t_httpUpdate_return;

class HTTPUpdate {
public:
    typedef CH32RVCallback<void()> HTTPUpdateStartCB;
    typedef CH32RVCallback<void()> HTTPUpdateEndCB;
    typedef CH32RVCallback<void(int)> HTTPUpdateErrorCB;
    typedef CH32RVCallback<void(int, int)> HTTPUpdateProgressCB;

    constexpr HTTPUpdate() {}
    explicit constexpr HTTPUpdate(int httpClientTimeout) : _timeout(httpClientTimeout) {}

    /* Restart into the new sketch when it is in (the default). false:
     * update() returns HTTP_UPDATE_OK and Update.restart() installs it. */
    void rebootOnUpdate(bool reboot) { _reboot = reboot; }
    void setFollowRedirects(followRedirects_t follow) { _follow = follow; }
    void setLedPin(int ledPin = -1, uint8_t ledOn = HIGH) { _ledPin = ledPin; _ledOn = ledOn; }

    t_httpUpdate_return update(NetworkClient &client, const String &url, const String &currentVersion = "");
    t_httpUpdate_return update(NetworkClient &client, const String &host, uint16_t port, const String &uri = "/",
                               const String &currentVersion = "");
    /* On the sketch's own HTTPClient, after its begin(): for its own headers
     * and authorization. */
    t_httpUpdate_return update(HTTPClient &http, const String &currentVersion = "");

    void onStart(HTTPUpdateStartCB cb) { _onStart = cb; }
    void onEnd(HTTPUpdateEndCB cb) { _onEnd = cb; }
    void onError(HTTPUpdateErrorCB cb) { _onError = cb; }
    void onProgress(HTTPUpdateProgressCB cb) { _onProgress = cb; }

    /* 0, an HTTP_UE_*, an HTTPC_ERROR_* (negative), or an UPDATE_ERROR_*. */
    int getLastError() { return _lastError; }
    String getLastErrorString();

private:
    t_httpUpdate_return fail(HTTPClient &http, int error);
    HTTPUpdateStartCB _onStart = nullptr;
    HTTPUpdateEndCB _onEnd = nullptr;
    HTTPUpdateErrorCB _onError = nullptr;
    HTTPUpdateProgressCB _onProgress = nullptr;
    int _lastError = 0;
    int _timeout = 8000;
    followRedirects_t _follow = HTTPC_DISABLE_FOLLOW_REDIRECTS;
    int8_t _ledPin = -1;
    uint8_t _ledOn = HIGH;
    bool _reboot = true;
};

extern HTTPUpdate httpUpdate;
