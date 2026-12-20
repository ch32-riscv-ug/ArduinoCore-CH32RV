#include "HTTPClient.h"

#include <string.h>

namespace {

/* A response header line, a chunk-size line: longer ones are an error. */
constexpr size_t LINE_MAX = 1024;

String base64(const String &in)
{
    static const char table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    String out;
    out.reserve((in.length() + 2) / 3 * 4);
    const uint8_t *p = reinterpret_cast<const uint8_t *>(in.c_str());
    size_t n = in.length();
    while (n >= 3) {
        out += table[p[0] >> 2];
        out += table[((p[0] & 3) << 4) | (p[1] >> 4)];
        out += table[((p[1] & 15) << 2) | (p[2] >> 6)];
        out += table[p[2] & 63];
        p += 3;
        n -= 3;
    }
    if (n) {
        out += table[p[0] >> 2];
        out += table[((p[0] & 3) << 4) | (n > 1 ? p[1] >> 4 : 0)];
        out += n > 1 ? table[(p[1] & 15) << 2] : '=';
        out += '=';
    }
    return out;
}

/* One line up to "\n", without "\r\n": 0, or the request calls' error for
 * what stopped it (a closed connection, the timeout, a line past LINE_MAX). */
int readLine(NetworkClient &c, String &line, uint16_t timeout)
{
    line = "";
    uint32_t start = millis();
    for (;;) {
        const int ch = c.read();
        if (ch < 0) {
            if (!c.connected() && !c.available()) {
                return HTTPC_ERROR_CONNECTION_LOST;
            }
            if (millis() - start > timeout) {
                return HTTPC_ERROR_READ_TIMEOUT;
            }
            yield();
            continue;
        }
        start = millis();
        if (ch == '\n') {
            if (line.length() && line[line.length() - 1] == '\r') {
                line.remove(line.length() - 1);
            }
            return 0;
        }
        if (line.length() >= LINE_MAX) {
            return HTTPC_ERROR_TOO_LESS_RAM;
        }
        line += static_cast<char>(ch);
    }
}

}  // namespace

HTTPClient::HTTPClient() = default;

HTTPClient::~HTTPClient()
{
    /* Only its own connection: a client the sketch handed to begin() is the
     * sketch's, and may already be gone (declared after this object). */
    _own.stop();
    delete[] _collected;
}

bool HTTPClient::parseUrl(const String &url, bool &https)
{
    const int scheme = url.indexOf("://");
    if (scheme < 0) {
        log_e("HTTPClient: no scheme in %s", url.c_str());
        return false;
    }
    String protocol = url.substring(0, scheme);
    protocol.toLowerCase();
    if (protocol == "http") {
        https = false;
    } else if (protocol == "https") {
        https = true;
    } else {
        log_e("HTTPClient: unsupported scheme %s", protocol.c_str());
        return false;
    }
    String rest = url.substring(scheme + 3);
    int slash = rest.indexOf('/');
    String host = slash < 0 ? rest : rest.substring(0, slash);
    _uri = slash < 0 ? String("/") : rest.substring(slash);
    const int at = host.lastIndexOf('@');
    if (at >= 0) {
        _base64Auth = base64(host.substring(0, at));
        host = host.substring(at + 1);
    }
    const int colon = host.indexOf(':');
    if (colon >= 0) {
        _port = static_cast<uint16_t>(host.substring(colon + 1).toInt());
        host = host.substring(0, colon);
    } else {
        _port = https ? 443 : 80;
    }
    if (!host.length()) {
        return false;
    }
    if (_client && _client->connected() && host != _host) {
        disconnect();
    }
    _host = host;
    return true;
}

bool HTTPClient::begin(const String &url)
{
    bool https = false;
    if (!parseUrl(url, https)) {
        return false;
    }
    if (https) {
        log_e("HTTPClient: https:// takes begin(client, url) with a NetworkClientSecure");
        return false;
    }
    if (_client != &_own && _client) {
        _client->stop();
    }
    _client = &_own;
    _https = false;
    return true;
}

bool HTTPClient::begin(const String &host, uint16_t port, const String &uri)
{
    return begin(String("http://") + host + ":" + String(port) + (uri.startsWith("/") ? uri : String("/") + uri));
}

bool HTTPClient::begin(NetworkClient &client, const String &url)
{
    bool https = false;
    if (!parseUrl(url, https)) {
        return false;
    }
    if (_client && _client != &client) {
        _client->stop();
    }
    _client = &client;
    _https = https;
    return true;
}

bool HTTPClient::begin(NetworkClient &client, const String &host, uint16_t port, const String &uri, bool https)
{
    if (_client && _client != &client) {
        _client->stop();
    }
    if (_client == &client && _client->connected() && host != _host) {
        disconnect();
    }
    _client = &client;
    _host = host;
    _port = port;
    _uri = uri.startsWith("/") ? uri : String("/") + uri;
    _https = https;
    return true;
}

void HTTPClient::end()
{
    disconnect(true);
    clearResponse();
    if (_client != &_own && !(_client && _client->connected())) {
        _client = nullptr;   /* closed: nothing of the sketch's client is kept */
    }
}

void HTTPClient::disconnect(bool preserveClient)
{
    if (!_client) {
        return;
    }
    if (preserveClient && _reuse && _canReuse && _bodyDone && _client->connected()) {
        /* What is left of the body goes, so the next response starts clean. */
        _client->clear();
        return;
    }
    _client->stop();
}

bool HTTPClient::connected()
{
    return _client && (_client->connected() || _client->available() > 0);
}

void HTTPClient::setReuse(bool reuse) { _reuse = reuse; }
void HTTPClient::setUserAgent(const String &userAgent) { _userAgent = userAgent; }
void HTTPClient::setAuthorizationType(const char *authType) { _authType = authType ? authType : "Basic"; }
void HTTPClient::setConnectTimeout(int32_t connectTimeout) { _connectTimeout = connectTimeout; }
void HTTPClient::setTimeout(uint16_t timeout) { _tcpTimeout = timeout; }
void HTTPClient::setFollowRedirects(followRedirects_t follow) { _follow = follow; }
void HTTPClient::setRedirectLimit(uint16_t limit) { _redirectLimit = limit; }

void HTTPClient::useHTTP10(bool usehttp10)
{
    _useHTTP10 = usehttp10;
    _reuse = _reuse && !usehttp10;
}

void HTTPClient::setAuthorization(const char *user, const char *password)
{
    if (user && password) {
        _base64Auth = base64(String(user) + ":" + password);
    }
}

void HTTPClient::setAuthorization(const char *auth)
{
    if (auth) {
        _base64Auth = auth;
    }
}

bool HTTPClient::setURL(const String &url)
{
    if (url.startsWith("/")) {
        _uri = url;
        return true;
    }
    bool https = false;
    return parseUrl(url, https) && https == _https;
}

void HTTPClient::addHeader(const String &name, const String &value, bool first, bool replace)
{
    /* The ones the request writes itself. */
    if (name.equalsIgnoreCase("Connection") || name.equalsIgnoreCase("User-Agent") || name.equalsIgnoreCase("Host") ||
        (name.equalsIgnoreCase("Authorization") && _base64Auth.length())) {
        return;
    }
    String line = name + ": " + value + "\r\n";
    if (replace) {
        String lower = _headers;
        lower.toLowerCase();
        String key = name + ":";
        key.toLowerCase();
        int at = lower.startsWith(key) ? 0 : lower.indexOf(String("\n") + key);
        if (at > 0) {
            at += 1;
        }
        if (at >= 0) {
            const int end = _headers.indexOf('\n', at);
            _headers.remove(at, end < 0 ? _headers.length() - at : end - at + 1);
        }
    }
    _headers = first ? line + _headers : _headers + line;
}

void HTTPClient::collectHeaders(const char *headerKeys[], const size_t headerKeysCount)
{
    delete[] _collected;
    _collected = headerKeysCount ? new Header[headerKeysCount] : nullptr;
    _collectedCount = _collected ? headerKeysCount : 0;
    for (size_t i = 0; i < _collectedCount; i++) {
        _collected[i].key = headerKeys[i];
    }
}

String HTTPClient::header(const char *name)
{
    for (size_t i = 0; i < _collectedCount; i++) {
        if (_collected[i].key.equalsIgnoreCase(name)) {
            return _collected[i].value;
        }
    }
    return String();
}

String HTTPClient::header(size_t i) { return i < _collectedCount ? _collected[i].value : String(); }
String HTTPClient::headerName(size_t i) { return i < _collectedCount ? _collected[i].key : String(); }
int HTTPClient::headers() { return static_cast<int>(_collectedCount); }

bool HTTPClient::hasHeader(const char *name)
{
    for (size_t i = 0; i < _collectedCount; i++) {
        if (_collected[i].key.equalsIgnoreCase(name) && _collected[i].value.length()) {
            return true;
        }
    }
    return false;
}

int HTTPClient::GET() { return sendRequest("GET"); }
int HTTPClient::POST(const uint8_t *payload, size_t size) { return sendRequest("POST", payload, size); }
int HTTPClient::POST(const String &payload) { return sendRequest("POST", payload); }
int HTTPClient::PUT(const uint8_t *payload, size_t size) { return sendRequest("PUT", payload, size); }
int HTTPClient::PUT(const String &payload) { return sendRequest("PUT", payload); }
int HTTPClient::PATCH(const uint8_t *payload, size_t size) { return sendRequest("PATCH", payload, size); }
int HTTPClient::PATCH(const String &payload) { return sendRequest("PATCH", payload); }

int HTTPClient::sendRequest(const char *type, const String &payload)
{
    return sendRequest(type, reinterpret_cast<const uint8_t *>(payload.c_str()), payload.length());
}

void HTTPClient::clearResponse()
{
    _returnCode = 0;
    _size = -1;
    _encoding = HTTPC_TE_IDENTITY;
    _canReuse = false;
    _bodyDone = false;
    for (size_t i = 0; i < _collectedCount; i++) {
        _collected[i].value = "";
    }
}

bool HTTPClient::connect()
{
    if (!_client) {
        return false;
    }
    if (_client->connected()) {
        _client->clear();
        return true;
    }
    if (_connectTimeout > 0) {
        if (!_client->connect(_host.c_str(), _port, _connectTimeout)) {
            return false;
        }
    } else if (!_client->connect(_host.c_str(), _port)) {
        return false;
    }
    _client->setTimeout(_tcpTimeout);
    return true;
}

bool HTTPClient::sendHeader(const char *type, size_t size)
{
    String h;
    h.reserve(160 + _uri.length() + _headers.length());
    h += type;
    h += ' ';
    h += _uri;
    h += _useHTTP10 ? " HTTP/1.0\r\nHost: " : " HTTP/1.1\r\nHost: ";
    h += _host;
    if (_port != (_https ? 443 : 80)) {
        h += ':';
        h += String(_port);
    }
    h += "\r\nUser-Agent: ";
    h += _userAgent;
    h += "\r\nConnection: ";
    h += _reuse ? "keep-alive" : "close";
    h += "\r\n";
    if (_base64Auth.length()) {
        h += "Authorization: ";
        h += _authType;
        h += ' ';
        h += _base64Auth;
        h += "\r\n";
    }
    const bool body = size > 0 || strcmp(type, "POST") == 0 || strcmp(type, "PUT") == 0 || strcmp(type, "PATCH") == 0;
    if (body) {
        h += "Content-Length: ";
        h += String(static_cast<unsigned long>(size));
        h += "\r\n";
    }
    h += _headers;
    h += "\r\n";
    return _client->write(reinterpret_cast<const uint8_t *>(h.c_str()), h.length()) == h.length();
}

int HTTPClient::returnError(int error)
{
    if (error < 0 && _client) {
        _client->stop();
    }
    return error;
}

int HTTPClient::handleHeaderResponse()
{
    if (!_client || !_client->connected()) {
        return HTTPC_ERROR_NOT_CONNECTED;
    }
    clearResponse();
    String line;
    bool keepAlive = !_useHTTP10;
    for (;;) {
        if (const int error = readLine(*_client, line, _tcpTimeout)) {
            return error;
        }
        if (!_returnCode) {
            /* "HTTP/1.1 200 OK"; a 1xx before the real status is skipped. */
            if (!line.startsWith("HTTP/1.")) {
                return HTTPC_ERROR_NO_HTTP_SERVER;
            }
            if (line.startsWith("HTTP/1.0")) {
                keepAlive = false;
            }
            _returnCode = line.substring(9, 12).toInt();
            if (_returnCode <= 0) {
                return HTTPC_ERROR_NO_HTTP_SERVER;
            }
            continue;
        }
        if (!line.length()) {
            if (_returnCode >= 100 && _returnCode < 200) {
                _returnCode = 0;
                continue;
            }
            break;
        }
        const int colon = line.indexOf(':');
        if (colon <= 0) {
            continue;
        }
        String key = line.substring(0, colon);
        String value = line.substring(colon + 1);
        value.trim();
        if (key.equalsIgnoreCase("Content-Length")) {
            _size = value.toInt();
        } else if (key.equalsIgnoreCase("Transfer-Encoding")) {
            if (value.equalsIgnoreCase("chunked")) {
                _encoding = HTTPC_TE_CHUNKED;
            } else if (!value.equalsIgnoreCase("identity")) {
                return HTTPC_ERROR_ENCODING;
            }
        } else if (key.equalsIgnoreCase("Connection")) {
            if (value.equalsIgnoreCase("close")) {
                keepAlive = false;
            } else if (value.equalsIgnoreCase("keep-alive")) {
                keepAlive = true;
            }
        } else if (key.equalsIgnoreCase("Location")) {
            _location = value;
        }
        for (size_t i = 0; i < _collectedCount; i++) {
            if (_collected[i].key.equalsIgnoreCase(key)) {
                if (_collected[i].value.length()) {
                    _collected[i].value += ',';
                }
                _collected[i].value += value;
            }
        }
    }
    /* A body that ends with the connection cannot leave it for another request. */
    _keepAlive = keepAlive;
    _canReuse = keepAlive && (_encoding == HTTPC_TE_CHUNKED || _size >= 0);
    return _returnCode;
}

int HTTPClient::sendRequest(const char *type, const uint8_t *payload, size_t size)
{
    int code = 0;
    uint16_t redirects = 0;
    for (;;) {
        if (!connect()) {
            return returnError(HTTPC_ERROR_CONNECTION_REFUSED);
        }
        if (!sendHeader(type, size)) {
            return returnError(HTTPC_ERROR_SEND_HEADER_FAILED);
        }
        if (size && _client->write(payload, size) != size) {
            return returnError(HTTPC_ERROR_SEND_PAYLOAD_FAILED);
        }
        code = handleHeaderResponse();
        if (code < 0) {
            return returnError(code);
        }
        noBody(type);
        if (_follow == HTTPC_DISABLE_FOLLOW_REDIRECTS || !_location.length() || redirects >= _redirectLimit) {
            break;
        }
        const bool getLike = !strcmp(type, "GET") || !strcmp(type, "HEAD");
        bool follow = false;
        switch (code) {
        case HTTP_CODE_MOVED_PERMANENTLY:
        case HTTP_CODE_FOUND:
            follow = getLike || _follow == HTTPC_FORCE_FOLLOW_REDIRECTS;
            if (follow && !getLike) {
                type = "GET";
                payload = nullptr;
                size = 0;
            }
            break;
        case HTTP_CODE_SEE_OTHER:
            follow = _follow == HTTPC_FORCE_FOLLOW_REDIRECTS || getLike;
            if (follow && strcmp(type, "HEAD")) {
                type = "GET";
                payload = nullptr;
                size = 0;
            }
            break;
        case HTTP_CODE_TEMPORARY_REDIRECT:
        case HTTP_CODE_PERMANENT_REDIRECT:
            follow = getLike || _follow == HTTPC_FORCE_FOLLOW_REDIRECTS;
            break;
        default:
            break;
        }
        if (!follow) {
            break;
        }
        redirects++;
        if (readBodyTo(nullptr, nullptr) < 0) {
            return HTTPC_ERROR_CONNECTION_LOST;
        }
        if (!setURL(_location)) {
            /* Another scheme: the sketch's client cannot change what it is. */
            log_e("HTTPClient: redirect to %s needs another kind of client", _location.c_str());
            break;
        }
    }
    return code;
}

int HTTPClient::sendRequest(const char *type, Stream *stream, size_t size)
{
    if (!stream) {
        return returnError(HTTPC_ERROR_NO_STREAM);
    }
    if (!connect()) {
        return returnError(HTTPC_ERROR_CONNECTION_REFUSED);
    }
    if (!sendHeader(type, size)) {
        return returnError(HTTPC_ERROR_SEND_HEADER_FAILED);
    }
    uint8_t buf[256];
    size_t left = size;
    while (left) {
        const size_t want = left < sizeof(buf) ? left : sizeof(buf);
        const size_t got = stream->readBytes(buf, want);
        if (!got || _client->write(buf, got) != got) {
            return returnError(HTTPC_ERROR_SEND_PAYLOAD_FAILED);
        }
        left -= got;
    }
    const int code = handleHeaderResponse();
    if (code < 0) {
        return returnError(code);
    }
    noBody(type);
    return code;
}

/* HEAD, 1xx, 204 and 304 carry no body whatever their headers say. */
void HTTPClient::noBody(const char *type)
{
    if (!strcmp(type, "HEAD") || _returnCode == HTTP_CODE_NO_CONTENT || _returnCode == HTTP_CODE_NOT_MODIFIED) {
        /* getSize() still says what the headers said. */
        _encoding = HTTPC_TE_IDENTITY;
        _canReuse = _keepAlive;
        _bodyDone = true;
    } else if (_size == 0 && _encoding == HTTPC_TE_IDENTITY) {
        _bodyDone = true;
    }
}

int HTTPClient::getSize() { return _size; }
const String &HTTPClient::getLocation() { return _location; }

NetworkClient &HTTPClient::getStream()
{
    static NetworkClient none;
    return _client ? *_client : none;
}

NetworkClient *HTTPClient::getStreamPtr() { return _client; }

/* The body into `stream` or `text`: bytes, or an error. */
int HTTPClient::readBodyTo(Stream *stream, String *text)
{
    if (!_client) {
        return HTTPC_ERROR_NOT_CONNECTED;
    }
    if (_bodyDone) {
        return 0;
    }
    uint8_t buf[256];
    int total = 0;
    auto take = [&](size_t want, bool untilClose) -> int {
        uint32_t last = millis();
        while (want || untilClose) {
            const int avail = _client->available();
            if (avail <= 0) {
                if (!_client->connected()) {
                    return untilClose ? 0 : HTTPC_ERROR_CONNECTION_LOST;
                }
                if (millis() - last > _tcpTimeout) {
                    return HTTPC_ERROR_READ_TIMEOUT;
                }
                yield();
                continue;
            }
            size_t n = static_cast<size_t>(avail) < sizeof(buf) ? static_cast<size_t>(avail) : sizeof(buf);
            if (!untilClose && n > want) {
                n = want;
            }
            const int got = _client->read(buf, n);
            if (got <= 0) {
                continue;
            }
            last = millis();
            if (stream && stream->write(buf, static_cast<size_t>(got)) != static_cast<size_t>(got)) {
                return HTTPC_ERROR_STREAM_WRITE;
            }
            if (text && !text->concat(reinterpret_cast<const char *>(buf), static_cast<unsigned>(got))) {
                return HTTPC_ERROR_TOO_LESS_RAM;
            }
            total += got;
            if (!untilClose) {
                want -= static_cast<size_t>(got);
            }
        }
        return 0;
    };
    int error = 0;
    if (_encoding == HTTPC_TE_CHUNKED) {
        String line;
        for (;;) {
            if ((error = readLine(*_client, line, _tcpTimeout)) != 0) {
                break;
            }
            const long chunk = strtol(line.c_str(), nullptr, 16);
            if (chunk < 0) {
                error = HTTPC_ERROR_ENCODING;
                break;
            }
            if (chunk == 0) {
                /* Trailers, up to the empty line. */
                while (!readLine(*_client, line, _tcpTimeout) && line.length()) {
                }
                break;
            }
            if ((error = take(static_cast<size_t>(chunk), false)) < 0) {
                break;
            }
            if (readLine(*_client, line, _tcpTimeout) || line.length()) {
                error = HTTPC_ERROR_ENCODING;
                break;
            }
        }
    } else if (_size >= 0) {
        error = take(static_cast<size_t>(_size), false);
    } else {
        error = take(0, true);
    }
    if (error < 0) {
        return returnError(error);
    }
    _bodyDone = true;
    disconnect(true);
    return total;
}

int HTTPClient::writeToStream(Stream *stream)
{
    if (!stream) {
        return returnError(HTTPC_ERROR_NO_STREAM);
    }
    return readBodyTo(stream, nullptr);
}

String HTTPClient::getString()
{
    String text;
    if (_size > 0 && !text.reserve(static_cast<unsigned>(_size))) {
        log_e("HTTPClient: no room for a %d byte body", _size);
        return text;
    }
    if (readBodyTo(nullptr, &text) < 0) {
        return String();
    }
    return text;
}

String HTTPClient::errorToString(int error)
{
    switch (error) {
    case HTTPC_ERROR_CONNECTION_REFUSED:  return F("connection refused");
    case HTTPC_ERROR_SEND_HEADER_FAILED:  return F("send header failed");
    case HTTPC_ERROR_SEND_PAYLOAD_FAILED: return F("send payload failed");
    case HTTPC_ERROR_NOT_CONNECTED:       return F("not connected");
    case HTTPC_ERROR_CONNECTION_LOST:     return F("connection lost");
    case HTTPC_ERROR_NO_STREAM:           return F("no stream");
    case HTTPC_ERROR_NO_HTTP_SERVER:      return F("no HTTP server");
    case HTTPC_ERROR_TOO_LESS_RAM:        return F("too less ram");
    case HTTPC_ERROR_ENCODING:            return F("Transfer-Encoding not supported");
    case HTTPC_ERROR_STREAM_WRITE:        return F("Stream write error");
    case HTTPC_ERROR_READ_TIMEOUT:        return F("read Timeout");
    default:                              return String();
    }
}
