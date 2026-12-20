#include "WebServer.h"

#include <string.h>

namespace {

/* One request line or header line, without "\r\n"; false on timeout, a
 * closed connection or more than `room` bytes. */
bool readLine(NetworkClient &c, String &line, size_t &room)
{
    line = "";
    uint32_t start = millis();
    for (;;) {
        const int ch = c.read();
        if (ch < 0) {
            if (!c.connected() && !c.available()) {
                return false;
            }
            if (millis() - start > HTTP_MAX_DATA_WAIT) {
                return false;
            }
            yield();
            continue;
        }
        if (!room) {
            return false;
        }
        room--;
        if (ch == '\n') {
            if (line.length() && line[line.length() - 1] == '\r') {
                line.remove(line.length() - 1);
            }
            return true;
        }
        line += static_cast<char>(ch);
    }
}

String base64Decode(const String &in)
{
    String out;
    uint32_t acc = 0;
    int bits = 0;
    for (size_t i = 0; i < in.length(); i++) {
        const char c = in[i];
        int v;
        if (c >= 'A' && c <= 'Z') v = c - 'A';
        else if (c >= 'a' && c <= 'z') v = c - 'a' + 26;
        else if (c >= '0' && c <= '9') v = c - '0' + 52;
        else if (c == '+') v = 62;
        else if (c == '/') v = 63;
        else continue;
        acc = (acc << 6) | static_cast<uint32_t>(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out += static_cast<char>((acc >> bits) & 0xFF);
        }
    }
    return out;
}

HTTPMethod parseMethod(const String &m)
{
    if (m == "GET") return HTTP_GET;
    if (m == "POST") return HTTP_POST;
    if (m == "PUT") return HTTP_PUT;
    if (m == "PATCH") return HTTP_PATCH;
    if (m == "DELETE") return HTTP_DELETE;
    if (m == "HEAD") return HTTP_HEAD;
    if (m == "OPTIONS") return HTTP_OPTIONS;
    return HTTP_ANY;
}

}  // namespace

WebServer::WebServer(int port) : _server(static_cast<uint16_t>(port)) {}

WebServer::WebServer(IPAddress addr, int port) : _server(addr, static_cast<uint16_t>(port)) {}

WebServer::~WebServer()
{
    close();
    while (_handlers) {
        Handler *next = _handlers->next;
        delete _handlers;
        _handlers = next;
    }
    delete[] _args;
    delete[] _pathArgs;
    delete[] _headers;
}

void WebServer::begin() { _server.begin(); }
void WebServer::begin(uint16_t port) { _server.begin(port); }

void WebServer::close()
{
    _currentClient.stop();
    _server.end();
}

void WebServer::stop() { close(); }

WebServer &WebServer::on(const Uri &uri, THandlerFunction fn) { return on(uri, HTTP_ANY, fn); }

WebServer &WebServer::on(const Uri &uri, HTTPMethod method, THandlerFunction fn)
{
    Handler *h = new Handler{nullptr, uri.pattern(), uri.braces(), method, fn};
    *_lastHandler = h;
    _lastHandler = &h->next;
    return *this;
}

void WebServer::onNotFound(THandlerFunction fn) { _notFound = fn; }

void WebServer::collectHeaders(const char *headerKeys[], const size_t headerKeysCount)
{
    delete[] _headers;
    _headers = headerKeysCount ? new Pair[headerKeysCount] : nullptr;
    _headerCount = _headers ? headerKeysCount : 0;
    for (size_t i = 0; i < _headerCount; i++) {
        _headers[i].key = headerKeys[i];
    }
}

String WebServer::header(const String &name) const
{
    for (size_t i = 0; i < _headerCount; i++) {
        if (_headers[i].key.equalsIgnoreCase(name)) {
            return _headers[i].value;
        }
    }
    return String();
}

String WebServer::header(int i) const { return i >= 0 && (size_t)i < _headerCount ? _headers[i].value : String(); }
String WebServer::headerName(int i) const { return i >= 0 && (size_t)i < _headerCount ? _headers[i].key : String(); }
int WebServer::headers() const { return static_cast<int>(_headerCount); }

bool WebServer::hasHeader(const String &name) const
{
    for (size_t i = 0; i < _headerCount; i++) {
        if (_headers[i].key.equalsIgnoreCase(name) && _headers[i].value.length()) {
            return true;
        }
    }
    return false;
}

String WebServer::pathArg(unsigned int i) const
{
    return i < static_cast<unsigned>(_pathArgCount) ? _pathArgs[i] : String();
}

String WebServer::arg(const String &name) const
{
    for (int i = 0; i < _argCount; i++) {
        if (_args[i].key == name) {
            return _args[i].value;
        }
    }
    return String();
}

String WebServer::arg(int i) const { return i >= 0 && i < _argCount ? _args[i].value : String(); }
String WebServer::argName(int i) const { return i >= 0 && i < _argCount ? _args[i].key : String(); }
int WebServer::args() const { return _argCount; }

bool WebServer::hasArg(const String &name) const
{
    for (int i = 0; i < _argCount; i++) {
        if (_args[i].key == name) {
            return true;
        }
    }
    return false;
}

void WebServer::addArg(const String &key, const String &value)
{
    if (_argCount == _argSpace) {
        const int space = _argSpace ? _argSpace * 2 : 4;
        Pair *grown = new Pair[space];
        for (int i = 0; i < _argCount; i++) {
            grown[i] = _args[i];
        }
        delete[] _args;
        _args = grown;
        _argSpace = space;
    }
    _args[_argCount].key = key;
    _args[_argCount].value = value;
    _argCount++;
}

String WebServer::urlDecode(const String &text)
{
    String out;
    out.reserve(text.length());
    for (size_t i = 0; i < text.length(); i++) {
        const char c = text[i];
        if (c == '+') {
            out += ' ';
        } else if (c == '%' && i + 2 < text.length()) {
            const char hex[3] = {text[i + 1], text[i + 2], 0};
            out += static_cast<char>(strtol(hex, nullptr, 16));
            i += 2;
        } else {
            out += c;
        }
    }
    return out;
}

void WebServer::parseArguments(const String &data)
{
    int start = 0;
    while (start < static_cast<int>(data.length())) {
        int end = data.indexOf('&', start);
        if (end < 0) {
            end = data.length();
        }
        const String pair = data.substring(start, end);
        if (pair.length()) {
            const int eq = pair.indexOf('=');
            addArg(urlDecode(eq < 0 ? pair : pair.substring(0, eq)), eq < 0 ? String() : urlDecode(pair.substring(eq + 1)));
        }
        start = end + 1;
    }
}

bool WebServer::readRequest()
{
    size_t room = WEBSERVER_MAX_HEADER_BYTES;
    String line;
    _currentMethod = HTTP_ANY;   /* until the request line says: an error answer keeps its body */
    /* A header past WEBSERVER_MAX_HEADER_BYTES is answered (431); a
     * connection that closed or went quiet is just dropped. */
    auto failed = [&]() {
        if (!room && _currentClient.connected()) {
            /* What is still coming read and dropped first (as for 413), so
             * the close does not reset the answer away. */
            uint32_t last = millis();
            const uint32_t start = last;
            while (_currentClient.connected() && millis() - last < 50 && millis() - start < HTTP_MAX_DATA_WAIT) {
                if (_currentClient.read() >= 0) {
                    last = millis();
                } else {
                    yield();
                }
            }
            send(431, "text/plain", "Request Header Fields Too Large");
        }
        return false;
    };
    if (!readLine(_currentClient, line, room)) {
        return failed();
    }
    const int sp1 = line.indexOf(' ');
    const int sp2 = line.indexOf(' ', sp1 + 1);
    if (sp1 <= 0 || sp2 <= sp1) {
        send(400, "text/plain", "Bad Request");
        return false;
    }
    _currentMethod = parseMethod(line.substring(0, sp1));
    String url = line.substring(sp1 + 1, sp2);
    const int q = url.indexOf('?');
    _currentUri = urlDecode(q < 0 ? url : url.substring(0, q));
    _argCount = 0;
    _pathArgCount = 0;
    _hostHeader = "";
    _authorization = "";
    for (size_t i = 0; i < _headerCount; i++) {
        _headers[i].value = "";
    }
    if (q >= 0) {
        parseArguments(url.substring(q + 1));
    }
    long length = 0;
    String type;
    for (;;) {
        if (!readLine(_currentClient, line, room)) {
            return failed();
        }
        if (!line.length()) {
            break;
        }
        const int colon = line.indexOf(':');
        if (colon <= 0) {
            continue;
        }
        const String key = line.substring(0, colon);
        String value = line.substring(colon + 1);
        value.trim();
        if (key.equalsIgnoreCase("Content-Length")) {
            length = value.toInt();
        } else if (key.equalsIgnoreCase("Content-Type")) {
            type = value;
        } else if (key.equalsIgnoreCase("Host")) {
            _hostHeader = value;
        } else if (key.equalsIgnoreCase("Authorization")) {
            _authorization = value;
        }
        for (size_t i = 0; i < _headerCount; i++) {
            if (_headers[i].key.equalsIgnoreCase(key)) {
                _headers[i].value = value;
            }
        }
    }
    if (length < 0 || length > WEBSERVER_MAX_BODY_BYTES) {
        /* The body read and dropped first: closing on unread data would reset
         * the connection before the client reads the answer. */
        uint8_t drop[128];
        uint32_t last = millis();
        while (length > 0 && _currentClient.connected() && millis() - last < HTTP_MAX_DATA_WAIT) {
            const int got = _currentClient.read(drop, sizeof(drop));
            if (got > 0) {
                length -= got;
                last = millis();
            } else {
                yield();
            }
        }
        send(413, "text/plain", "Payload Too Large");
        return false;
    }
    if (length) {
        String body;
        if (!body.reserve(static_cast<unsigned>(length))) {
            send(500, "text/plain", "Out of memory");
            return false;
        }
        uint8_t buf[128];
        long left = length;
        uint32_t last = millis();
        while (left) {
            const int avail = _currentClient.available();
            if (avail <= 0) {
                if (!_currentClient.connected() || millis() - last > HTTP_MAX_DATA_WAIT) {
                    return false;
                }
                yield();
                continue;
            }
            const size_t want = static_cast<size_t>(left < (long)sizeof(buf) ? left : (long)sizeof(buf));
            const int got = _currentClient.read(buf, want);
            if (got <= 0) {
                continue;
            }
            body.concat(reinterpret_cast<const char *>(buf), static_cast<unsigned>(got));
            left -= got;
            last = millis();
        }
        if (type.startsWith("application/x-www-form-urlencoded")) {
            parseArguments(body);
        }
        addArg("plain", body);
    }
    return true;
}

bool WebServer::matches(const Handler &h, const String &uri)
{
    if (!h.braces) {
        return h.uri == uri;
    }
    /* `{}` takes one path segment (up to the next '/' or the end). */
    int count = 0;
    for (int at = h.uri.indexOf("{}"); at >= 0; at = h.uri.indexOf("{}", at + 2)) {
        count++;
    }
    String *found = count ? new String[count] : nullptr;
    size_t p = 0, u = 0;
    int n = 0;
    bool ok = true;
    while (p < h.uri.length()) {
        if (h.uri[p] == '{' && p + 1 < h.uri.length() && h.uri[p + 1] == '}') {
            const size_t start = u;
            const char stop = p + 2 < h.uri.length() ? h.uri[p + 2] : '\0';
            while (u < uri.length() && uri[u] != '/' && (stop == '\0' || uri[u] != stop)) {
                u++;
            }
            found[n++] = uri.substring(start, u);
            p += 2;
            continue;
        }
        if (u >= uri.length() || h.uri[p] != uri[u]) {
            ok = false;
            break;
        }
        p++;
        u++;
    }
    if (ok && u == uri.length()) {
        delete[] _pathArgs;
        _pathArgs = found;
        _pathArgCount = count;
        return true;
    }
    delete[] found;
    return false;
}

void WebServer::handleClient()
{
    if (!_currentClient.connected()) {
        _currentClient = _server.accept();
        if (!_currentClient) {
            return;
        }
        _acceptedAt = millis();
    }
    if (!_currentClient.available()) {
        /* A connection that opened and sent nothing gets its time, then goes. */
        if (millis() - _acceptedAt > HTTP_MAX_DATA_WAIT) {
            _currentClient.stop();
        }
        return;
    }
    _responseHeaders = "";
    _contentLength = CONTENT_LENGTH_NOT_SET;
    _chunked = false;
    _responded = false;
    if (readRequest()) {
        Handler *found = nullptr;
        for (Handler *h = _handlers; h; h = h->next) {
            if ((h->method == HTTP_ANY || h->method == _currentMethod ||
                 (h->method == HTTP_GET && _currentMethod == HTTP_HEAD)) &&
                matches(*h, _currentUri)) {
                found = h;
                break;
            }
        }
        if (found && found->fn) {
            found->fn();
        } else if (_notFound) {
            _notFound();
        } else {
            send(404, "text/plain", String("Not found: ") + _currentUri);
        }
        if (!_responded) {
            send(500, "text/plain", "No response");
        }
    }
    finishRequest();
}

void WebServer::finishRequest()
{
    if (_chunked) {
        _currentClient.write(reinterpret_cast<const uint8_t *>("0\r\n\r\n"), 5);
        _chunked = false;
    }
    _currentClient.flush();
    /* Whatever of the request was left unread goes: closing on unread data
     * resets the connection, and the answer with it. */
    _currentClient.clear();
    _currentClient.stop();
}

bool WebServer::authenticate(const char *username, const char *password)
{
    if (!_authorization.startsWith("Basic ")) {
        return false;
    }
    return base64Decode(_authorization.substring(6)) == String(username) + ":" + password;
}

void WebServer::requestAuthentication(HTTPAuthMethod mode, const char *realm, const String &authFailMsg)
{
    (void)mode;
    sendHeader("WWW-Authenticate", String("Basic realm=\"") + (realm ? realm : "Login Required") + "\"");
    send(401, "text/html", authFailMsg);
}

void WebServer::sendHeader(const String &name, const String &value, bool first)
{
    const String line = name + ": " + value + "\r\n";
    _responseHeaders = first ? line + _responseHeaders : _responseHeaders + line;
}

String WebServer::responseCodeToString(int code)
{
    switch (code) {
    case 100: return F("Continue");
    case 101: return F("Switching Protocols");
    case 200: return F("OK");
    case 201: return F("Created");
    case 202: return F("Accepted");
    case 204: return F("No Content");
    case 206: return F("Partial Content");
    case 301: return F("Moved Permanently");
    case 302: return F("Found");
    case 303: return F("See Other");
    case 304: return F("Not Modified");
    case 307: return F("Temporary Redirect");
    case 308: return F("Permanent Redirect");
    case 400: return F("Bad Request");
    case 401: return F("Unauthorized");
    case 403: return F("Forbidden");
    case 404: return F("Not Found");
    case 405: return F("Method Not Allowed");
    case 408: return F("Request Time-out");
    case 409: return F("Conflict");
    case 411: return F("Length Required");
    case 413: return F("Payload Too Large");
    case 414: return F("URI Too Long");
    case 415: return F("Unsupported Media Type");
    case 429: return F("Too Many Requests");
    case 431: return F("Request Header Fields Too Large");
    case 500: return F("Internal Server Error");
    case 501: return F("Not Implemented");
    case 503: return F("Service Unavailable");
    default:  return String();
    }
}

void WebServer::prepareHeader(String &response, int code, const char *content_type, size_t contentLength)
{
    response.reserve(128 + _responseHeaders.length());
    response = "HTTP/1.1 ";
    response += String(code);
    response += ' ';
    response += responseCodeToString(code);
    response += "\r\n";
    if (content_type && *content_type) {
        response += "Content-Type: ";
        response += content_type;
        response += "\r\n";
    }
    if (contentLength == CONTENT_LENGTH_UNKNOWN) {
        response += "Transfer-Encoding: chunked\r\n";
        _chunked = true;
    } else {
        response += "Content-Length: ";
        response += String(static_cast<unsigned long>(contentLength));
        response += "\r\n";
    }
    if (_cors) {
        response += "Access-Control-Allow-Origin: *\r\nAccess-Control-Allow-Methods: *\r\nAccess-Control-Allow-Headers: *\r\n";
    }
    response += "Connection: close\r\n";
    response += _responseHeaders;
    response += "\r\n";
    _responseHeaders = "";
    _responded = true;
}

void WebServer::send(int code, const char *content_type, const String &content)
{
    send(code, content_type, reinterpret_cast<const uint8_t *>(content.c_str()), content.length());
}

void WebServer::send(int code, const char *content_type, const char *content)
{
    send(code, content_type, reinterpret_cast<const uint8_t *>(content), content ? strlen(content) : 0);
}

void WebServer::send(int code, const char *content_type, const uint8_t *content, size_t contentLength)
{
    if (_responded) {
        return;
    }
    const size_t length = _contentLength == CONTENT_LENGTH_NOT_SET ? contentLength : _contentLength;
    String head;
    prepareHeader(head, code, content_type, length);
    _currentClient.write(reinterpret_cast<const uint8_t *>(head.c_str()), head.length());
    if (contentLength && _currentMethod != HTTP_HEAD) {
        sendContent(reinterpret_cast<const char *>(content), contentLength);
    }
}

void WebServer::sendContent(const String &content) { sendContent(content.c_str(), content.length()); }

void WebServer::sendContent(const char *content, size_t contentLength)
{
    if (_currentMethod == HTTP_HEAD) {
        return;
    }
    if (_chunked) {
        if (!contentLength) {
            /* An empty chunk ends the body (arduino-esp32's convention). */
            _currentClient.write(reinterpret_cast<const uint8_t *>("0\r\n\r\n"), 5);
            _chunked = false;
            return;
        }
        char size[12];
        const int n = snprintf(size, sizeof(size), "%lx\r\n", static_cast<unsigned long>(contentLength));
        _currentClient.write(reinterpret_cast<const uint8_t *>(size), static_cast<size_t>(n));
    }
    _currentClient.write(reinterpret_cast<const uint8_t *>(content), contentLength);
    if (_chunked) {
        _currentClient.write(reinterpret_cast<const uint8_t *>("\r\n"), 2);
    }
}
