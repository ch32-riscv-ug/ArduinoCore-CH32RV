/* HTTP/1.1 client on the Network library's NetworkClient, with arduino-esp32's
 * HTTPClient API (written for this core: README). HTTPS is the same calls with
 * a NetworkClientSecure handed to begin(client, url). */
#pragma once

#include <Arduino.h>
#include <NetworkClient.h>

/* Negative results of the request calls (arduino-esp32's numbers). */
#define HTTPC_ERROR_CONNECTION_REFUSED  (-1)
#define HTTPC_ERROR_SEND_HEADER_FAILED  (-2)
#define HTTPC_ERROR_SEND_PAYLOAD_FAILED (-3)
#define HTTPC_ERROR_NOT_CONNECTED       (-4)
#define HTTPC_ERROR_CONNECTION_LOST     (-5)
#define HTTPC_ERROR_NO_STREAM           (-6)
#define HTTPC_ERROR_NO_HTTP_SERVER      (-7)
#define HTTPC_ERROR_TOO_LESS_RAM        (-8)
#define HTTPC_ERROR_ENCODING            (-9)
#define HTTPC_ERROR_STREAM_WRITE        (-10)
#define HTTPC_ERROR_READ_TIMEOUT        (-11)

#define HTTPCLIENT_DEFAULT_TCP_TIMEOUT  (5000)

typedef enum {
    HTTP_CODE_CONTINUE = 100,
    HTTP_CODE_SWITCHING_PROTOCOLS = 101,
    HTTP_CODE_PROCESSING = 102,
    HTTP_CODE_OK = 200,
    HTTP_CODE_CREATED = 201,
    HTTP_CODE_ACCEPTED = 202,
    HTTP_CODE_NON_AUTHORITATIVE_INFORMATION = 203,
    HTTP_CODE_NO_CONTENT = 204,
    HTTP_CODE_RESET_CONTENT = 205,
    HTTP_CODE_PARTIAL_CONTENT = 206,
    HTTP_CODE_MULTI_STATUS = 207,
    HTTP_CODE_ALREADY_REPORTED = 208,
    HTTP_CODE_IM_USED = 226,
    HTTP_CODE_MULTIPLE_CHOICES = 300,
    HTTP_CODE_MOVED_PERMANENTLY = 301,
    HTTP_CODE_FOUND = 302,
    HTTP_CODE_SEE_OTHER = 303,
    HTTP_CODE_NOT_MODIFIED = 304,
    HTTP_CODE_USE_PROXY = 305,
    HTTP_CODE_TEMPORARY_REDIRECT = 307,
    HTTP_CODE_PERMANENT_REDIRECT = 308,
    HTTP_CODE_BAD_REQUEST = 400,
    HTTP_CODE_UNAUTHORIZED = 401,
    HTTP_CODE_PAYMENT_REQUIRED = 402,
    HTTP_CODE_FORBIDDEN = 403,
    HTTP_CODE_NOT_FOUND = 404,
    HTTP_CODE_METHOD_NOT_ALLOWED = 405,
    HTTP_CODE_NOT_ACCEPTABLE = 406,
    HTTP_CODE_PROXY_AUTHENTICATION_REQUIRED = 407,
    HTTP_CODE_REQUEST_TIMEOUT = 408,
    HTTP_CODE_CONFLICT = 409,
    HTTP_CODE_GONE = 410,
    HTTP_CODE_LENGTH_REQUIRED = 411,
    HTTP_CODE_PRECONDITION_FAILED = 412,
    HTTP_CODE_PAYLOAD_TOO_LARGE = 413,
    HTTP_CODE_URI_TOO_LONG = 414,
    HTTP_CODE_UNSUPPORTED_MEDIA_TYPE = 415,
    HTTP_CODE_RANGE_NOT_SATISFIABLE = 416,
    HTTP_CODE_EXPECTATION_FAILED = 417,
    HTTP_CODE_MISDIRECTED_REQUEST = 421,
    HTTP_CODE_UNPROCESSABLE_ENTITY = 422,
    HTTP_CODE_LOCKED = 423,
    HTTP_CODE_FAILED_DEPENDENCY = 424,
    HTTP_CODE_UPGRADE_REQUIRED = 426,
    HTTP_CODE_PRECONDITION_REQUIRED = 428,
    HTTP_CODE_TOO_MANY_REQUESTS = 429,
    HTTP_CODE_REQUEST_HEADER_FIELDS_TOO_LARGE = 431,
    HTTP_CODE_INTERNAL_SERVER_ERROR = 500,
    HTTP_CODE_NOT_IMPLEMENTED = 501,
    HTTP_CODE_BAD_GATEWAY = 502,
    HTTP_CODE_SERVICE_UNAVAILABLE = 503,
    HTTP_CODE_GATEWAY_TIMEOUT = 504,
    HTTP_CODE_HTTP_VERSION_NOT_SUPPORTED = 505,
    HTTP_CODE_VARIANT_ALSO_NEGOTIATES = 506,
    HTTP_CODE_INSUFFICIENT_STORAGE = 507,
    HTTP_CODE_LOOP_DETECTED = 508,
    HTTP_CODE_NOT_EXTENDED = 510,
    HTTP_CODE_NETWORK_AUTHENTICATION_REQUIRED = 511
} t_http_codes;

typedef enum {
    HTTPC_TE_IDENTITY,
    HTTPC_TE_CHUNKED
} transferEncoding_t;

/* Which redirects GET() and the others follow (arduino-esp32's):
 * STRICT only 301 / 302 / 307 / 308 of a GET or HEAD, FORCE every 3xx with a
 * Location (303 and a 301 / 302 of another method go on as a GET without the body). */
typedef enum {
    HTTPC_DISABLE_FOLLOW_REDIRECTS,
    HTTPC_STRICT_FOLLOW_REDIRECTS,
    HTTPC_FORCE_FOLLOW_REDIRECTS
} followRedirects_t;

class HTTPClient {
public:
    HTTPClient();
    ~HTTPClient();
    HTTPClient(const HTTPClient &) = delete;
    HTTPClient &operator=(const HTTPClient &) = delete;

    /* A plain http:// URL on the client's own NetworkClient: false for
     * https:// (hand a NetworkClientSecure to begin(client, url)). */
    bool begin(const String &url);
    bool begin(const String &host, uint16_t port, const String &uri = "/");
    /* On the sketch's client: a NetworkClientSecure for https://. */
    bool begin(NetworkClient &client, const String &url);
    bool begin(NetworkClient &client, const String &host, uint16_t port, const String &uri = "/", bool https = false);
    /* Closes the connection unless it is kept for the next request (setReuse()). */
    void end();
    bool connected();

    void setReuse(bool reuse);
    void setUserAgent(const String &userAgent);
    void setAuthorization(const char *user, const char *password);
    void setAuthorization(const char *auth);          /* user:password already base64-encoded */
    void setAuthorizationType(const char *authType);  /* "Basic" unless changed ("Bearer" ...) */
    void setConnectTimeout(int32_t connectTimeout);
    void setTimeout(uint16_t timeout);                /* read timeout, ms */
    void setFollowRedirects(followRedirects_t follow);
    void setRedirectLimit(uint16_t limit);
    void useHTTP10(bool usehttp10 = true);
    bool setURL(const String &url);                   /* the next request's path (same host) */

    int GET();
    int POST(const uint8_t *payload, size_t size);
    int POST(const String &payload);
    int PUT(const uint8_t *payload, size_t size);
    int PUT(const String &payload);
    int PATCH(const uint8_t *payload, size_t size);
    int PATCH(const String &payload);
    int sendRequest(const char *type, const String &payload);
    int sendRequest(const char *type, const uint8_t *payload = nullptr, size_t size = 0);
    int sendRequest(const char *type, Stream *stream, size_t size = 0);

    void addHeader(const String &name, const String &value, bool first = false, bool replace = true);
    /* The response headers header() returns: only these are kept. */
    void collectHeaders(const char *headerKeys[], const size_t headerKeysCount);
    String header(const char *name);
    String header(size_t i);
    String headerName(size_t i);
    int headers();
    bool hasHeader(const char *name);

    int getSize();                                    /* Content-Length, -1 when not given */
    const String &getLocation();                      /* the last redirect's target */
    NetworkClient &getStream();                       /* the body as it arrives (chunks undecoded) */
    NetworkClient *getStreamPtr();
    int writeToStream(Stream *stream);                /* the whole body, chunks decoded: bytes, or an error */
    String getString();
    transferEncoding_t getTransferEncoding() const { return _encoding; }

    static String errorToString(int error);

private:
    struct Header {
        String key;
        String value;
    };
    bool parseUrl(const String &url, bool &https);
    bool connect();
    bool sendHeader(const char *type, size_t size);
    int handleHeaderResponse();
    int returnError(int error);
    void noBody(const char *type);
    void clearResponse();
    int readBodyTo(Stream *stream, String *text);
    void disconnect(bool preserveClient = false);

    NetworkClient *_client = nullptr;
    NetworkClient _own;
    bool _https = false;
    String _host;
    uint16_t _port = 0;
    String _uri;
    String _base64Auth;
    String _authType = "Basic";
    String _userAgent = "CH32RV HTTPClient";
    String _headers;
    String _location;
    bool _reuse = true;
    bool _useHTTP10 = false;
    bool _canReuse = false;
    bool _bodyDone = false;
    bool _keepAlive = false;
    int32_t _connectTimeout = -1;
    uint16_t _tcpTimeout = HTTPCLIENT_DEFAULT_TCP_TIMEOUT;
    followRedirects_t _follow = HTTPC_DISABLE_FOLLOW_REDIRECTS;
    uint16_t _redirectLimit = 10;
    int _returnCode = 0;
    int _size = -1;
    transferEncoding_t _encoding = HTTPC_TE_IDENTITY;
    Header *_collected = nullptr;
    size_t _collectedCount = 0;
};
