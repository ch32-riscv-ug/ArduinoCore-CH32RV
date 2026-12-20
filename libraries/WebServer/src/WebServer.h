/* A small HTTP/1.1 server on the Network library's NetworkServer, with
 * arduino-esp32's WebServer API (written for this core: README). One request
 * at a time, from handleClient() in loop(). */
#pragma once

#include <Arduino.h>
#include <CH32RVCallback.h>
#include <NetworkServer.h>
#include <NetworkClient.h>

/* arduino-esp32's names (http_parser's numbers). */
enum HTTPMethod {
    HTTP_DELETE = 0,
    HTTP_GET = 1,
    HTTP_HEAD = 2,
    HTTP_POST = 3,
    HTTP_PUT = 4,
    HTTP_OPTIONS = 6,
    HTTP_PATCH = 28,
    HTTP_ANY = 255
};

enum HTTPAuthMethod {
    BASIC_AUTH,
    DIGEST_AUTH,   /* not supported here: requestAuthentication() asks for Basic */
    OTHER_AUTH
};

#define CONTENT_LENGTH_UNKNOWN ((size_t)-1)
#define CONTENT_LENGTH_NOT_SET ((size_t)-2)

/* How long a request may take to arrive, and the most it may bring. */
#ifndef HTTP_MAX_DATA_WAIT
#define HTTP_MAX_DATA_WAIT 5000
#endif
#ifndef WEBSERVER_MAX_HEADER_BYTES
#define WEBSERVER_MAX_HEADER_BYTES 2048
#endif
#ifndef WEBSERVER_MAX_BODY_BYTES
#define WEBSERVER_MAX_BODY_BYTES 4096
#endif

/* A handler's path: exact (a plain string), or with `{}` segments that
 * pathArg() returns (UriBraces, as arduino-esp32's). */
class Uri {
public:
    Uri(const char *uri) : _uri(uri) {}
    Uri(const String &uri) : _uri(uri) {}
    const String &pattern() const { return _uri; }
    bool braces() const { return _braces; }

protected:
    String _uri;
    bool _braces = false;
};

class UriBraces : public Uri {
public:
    explicit UriBraces(const char *uri) : Uri(uri) { _braces = true; }
    explicit UriBraces(const String &uri) : Uri(uri) { _braces = true; }
};

class WebServer {
public:
    typedef CH32RVCallback<void(void)> THandlerFunction;

    explicit WebServer(int port = 80);
    WebServer(IPAddress addr, int port = 80);
    ~WebServer();
    WebServer(const WebServer &) = delete;
    WebServer &operator=(const WebServer &) = delete;

    void begin();
    void begin(uint16_t port);
    void handleClient();
    void close();
    void stop();

    WebServer &on(const Uri &uri, THandlerFunction fn);
    WebServer &on(const Uri &uri, HTTPMethod method, THandlerFunction fn);
    void onNotFound(THandlerFunction fn);

    String uri() const { return _currentUri; }
    HTTPMethod method() const { return _currentMethod; }
    NetworkClient &client() { return _currentClient; }

    String pathArg(unsigned int i) const;
    String arg(const String &name) const;   /* "plain": the body as it came */
    String arg(int i) const;
    String argName(int i) const;
    int args() const;
    bool hasArg(const String &name) const;

    void collectHeaders(const char *headerKeys[], const size_t headerKeysCount);
    String header(const String &name) const;
    String header(int i) const;
    String headerName(int i) const;
    int headers() const;
    bool hasHeader(const String &name) const;
    String hostHeader() const { return _hostHeader; }

    bool authenticate(const char *username, const char *password);
    void requestAuthentication(HTTPAuthMethod mode = BASIC_AUTH, const char *realm = nullptr,
                               const String &authFailMsg = String(""));

    void send(int code, const char *content_type = nullptr, const String &content = String(""));
    void send(int code, char *content_type, const String &content) { send(code, (const char *)content_type, content); }
    void send(int code, const String &content_type, const String &content) { send(code, content_type.c_str(), content); }
    void send(int code, const char *content_type, const char *content);
    void send(int code, const char *content_type, const uint8_t *content, size_t contentLength);
    void send_P(int code, const char *content_type, const char *content) { send(code, content_type, content); }
    void send_P(int code, const char *content_type, const char *content, size_t contentLength)
    {
        send(code, content_type, reinterpret_cast<const uint8_t *>(content), contentLength);
    }

    void enableCORS(bool enable = true) { _cors = enable; }
    void enableCrossOrigin(bool enable = true) { enableCORS(enable); }
    void setContentLength(const size_t contentLength) { _contentLength = contentLength; }
    void sendHeader(const String &name, const String &value, bool first = false);
    void sendContent(const String &content);
    void sendContent(const char *content, size_t contentLength);
    void sendContent_P(const char *content) { sendContent(content, strlen(content)); }
    void sendContent_P(const char *content, size_t size) { sendContent(content, size); }

    static String urlDecode(const String &text);
    static String responseCodeToString(int code);

    /* A File of the FS library (or anything with size(), name(), read(buf, n)). */
    template <typename T> size_t streamFile(T &file, const String &contentType, const int code = 200)
    {
        setContentLength(file.size());
        send(code, contentType.c_str(), String());
        if (_currentMethod == HTTP_HEAD) {
            return 0;
        }
        uint8_t buf[256];
        size_t sent = 0;
        for (;;) {
            const size_t n = file.read(buf, sizeof(buf));
            if (!n) {
                break;
            }
            if (_currentClient.write(buf, n) != n) {
                break;
            }
            sent += n;
        }
        return sent;
    }

private:
    struct Handler {
        Handler *next;
        String uri;
        bool braces;
        HTTPMethod method;
        THandlerFunction fn;
    };
    struct Pair {
        String key;
        String value;
    };

    bool readRequest();
    void parseArguments(const String &data);
    void addArg(const String &key, const String &value);
    bool matches(const Handler &h, const String &uri);
    void prepareHeader(String &response, int code, const char *content_type, size_t contentLength);
    void finishRequest();

    NetworkServer _server;
    NetworkClient _currentClient;
    Handler *_handlers = nullptr;
    Handler **_lastHandler = &_handlers;
    THandlerFunction _notFound;

    HTTPMethod _currentMethod = HTTP_ANY;
    String _currentUri;
    String _hostHeader;
    String _authorization;
    Pair *_args = nullptr;
    int _argCount = 0;
    int _argSpace = 0;
    String *_pathArgs = nullptr;
    int _pathArgCount = 0;
    Pair *_headers = nullptr;
    size_t _headerCount = 0;

    String _responseHeaders;
    size_t _contentLength = CONTENT_LENGTH_NOT_SET;
    bool _chunked = false;
    bool _responded = false;
    bool _cors = false;
    uint32_t _acceptedAt = 0;
};
