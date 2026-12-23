/* HTTPUpdate: HTTPClient fetches, Update stages and checks. Written for this
 * core (no code of arduino-esp32's). */
#include "HTTPUpdate.h"

HTTPUpdate httpUpdate;

namespace {
/* HTTPClient::writeToStream()'s sink: the body, chunks decoded, into Update. */
class UpdateSink : public Stream {
public:
    size_t write(uint8_t c) override { return write(&c, 1); }
    size_t write(const uint8_t *data, size_t len) override { return Update.write(const_cast<uint8_t *>(data), len); }
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
};
}

t_httpUpdate_return HTTPUpdate::fail(HTTPClient &http, int error)
{
    _lastError = error;
    if (Update.isRunning()) {
        Update.abort();   /* the HTTP side failed; an Update error has ended it already */
    }
    http.end();
    if (_onError) {
        _onError(error);
    }
    return HTTP_UPDATE_FAILED;
}

t_httpUpdate_return HTTPUpdate::update(NetworkClient &client, const String &url, const String &currentVersion)
{
    HTTPClient http;
    if (!http.begin(client, url)) {
        return fail(http, HTTPC_ERROR_CONNECTION_REFUSED);
    }
    return update(http, currentVersion);
}

t_httpUpdate_return HTTPUpdate::update(NetworkClient &client, const String &host, uint16_t port, const String &uri,
                                       const String &currentVersion)
{
    HTTPClient http;
    if (!http.begin(client, host, port, uri)) {
        return fail(http, HTTPC_ERROR_CONNECTION_REFUSED);
    }
    return update(http, currentVersion);
}

t_httpUpdate_return HTTPUpdate::update(HTTPClient &http, const String &currentVersion)
{
    _lastError = 0;
    http.setTimeout(_timeout);
    http.setFollowRedirects(_follow);
    if (currentVersion.length()) {
        http.addHeader("If-None-Match", "\"" + currentVersion + "\"");
    }
    const int code = http.GET();
    if (code <= 0) {
        return fail(http, code);
    }
    if (code == HTTP_CODE_NOT_MODIFIED) {
        http.end();
        return HTTP_UPDATE_NO_UPDATES;
    }
    if (code != HTTP_CODE_OK) {
        return fail(http, code == HTTP_CODE_NOT_FOUND ? HTTP_UE_SERVER_FILE_NOT_FOUND
                              : code == HTTP_CODE_FORBIDDEN ? HTTP_UE_SERVER_FORBIDDEN : HTTP_UE_SERVER_WRONG_HTTP_CODE);
    }
    const int size = http.getSize();   /* -1: chunked, or until the server closes */
    if (size == 0) {
        return fail(http, HTTP_UE_SERVER_NOT_REPORT_SIZE);
    }
    if (size > 0 && static_cast<size_t>(size) > Update.capacity()) {
        return fail(http, HTTP_UE_TOO_LESS_SPACE);
    }
    if (_onStart) {
        _onStart();
    }
    if (_onProgress) {
        Update.onProgress([this](size_t done, size_t all) { _onProgress(static_cast<int>(done), static_cast<int>(all)); });
    }
    if (!Update.begin(size > 0 ? static_cast<size_t>(size) : UPDATE_SIZE_UNKNOWN, U_FLASH, _ledPin, _ledOn)) {
        return fail(http, Update.getError());
    }
    UpdateSink sink;
    const int got = http.writeToStream(&sink);
    if (Update.hasError()) {
        return fail(http, Update.getError());
    }
    if (got < 0) {
        return fail(http, got);
    }
    if (!Update.end(size < 0)) {
        return fail(http, Update.getError());
    }
    http.end();
    if (_onEnd) {
        _onEnd();
    }
    if (_reboot) {
        Update.restart();
    }
    return HTTP_UPDATE_OK;
}

String HTTPUpdate::getLastErrorString()
{
    if (_lastError == 0) {
        return String();
    }
    if (_lastError > 0) {
        return String("Update error: ") + Update.errorString();
    }
    switch (_lastError) {
    case HTTP_UE_TOO_LESS_SPACE: return F("Not Enough space");
    case HTTP_UE_SERVER_NOT_REPORT_SIZE: return F("Server Did Not Report Size");
    case HTTP_UE_SERVER_FILE_NOT_FOUND: return F("File Not Found (404)");
    case HTTP_UE_SERVER_FORBIDDEN: return F("Forbidden (403)");
    case HTTP_UE_SERVER_WRONG_HTTP_CODE: return F("Wrong HTTP Code");
    default: return String("HTTP error: ") + HTTPClient::errorToString(_lastError);
    }
}
