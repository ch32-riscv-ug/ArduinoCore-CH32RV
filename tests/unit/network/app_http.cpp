/* The host test sketch for HTTPClient and WebServer: the Network library on a
 * tap device at 10.9.0.2 (gateway 10.9.0.1), driven by http_driver.py.
 *
 *   WebServer on port 80:
 *     GET  /            "hello"
 *     ANY  /echo        method, args (name=value;...) and the body: "M <method> A <args> B <plain>"
 *     GET  /users/{}/x  "user <pathArg(0)>"        (UriBraces)
 *     GET  /auth        Basic "admin:secret", otherwise 401 with WWW-Authenticate
 *     GET  /chunked     three chunks through sendContent(), CONTENT_LENGTH_UNKNOWN
 *     GET  /header      the X-Test request header (collectHeaders)
 *     GET  /cors        enableCORS
 *     else 404 "nope <uri>" (onNotFound)
 *   UDP 9999 "C <case>": one HTTPClient case against http://10.9.0.1:8080 -> one line on stdout,
 *     "HC <case> <result>" (see run_case()).
 */
#include <Network.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <NetworkClientSecure.h>
#include <stdio.h>
#include <string.h>
#include "host/TapInterface.h"

static TapInterface tap;
static WebServer server(80);
static NetworkUDP command;
static bool reported;

static const char *BASE = "http://10.9.0.1:8080";

static String methodName(HTTPMethod m)
{
    switch (m) {
    case HTTP_GET: return "GET";
    case HTTP_POST: return "POST";
    case HTTP_PUT: return "PUT";
    case HTTP_PATCH: return "PATCH";
    case HTTP_DELETE: return "DELETE";
    case HTTP_HEAD: return "HEAD";
    case HTTP_OPTIONS: return "OPTIONS";
    default: return "?";
    }
}

/* A body as a short summary: its length and a sum of its bytes. */
static String summary(const String &s)
{
    uint32_t sum = 0;
    for (size_t i = 0; i < s.length(); i++) {
        sum = sum * 31u + (uint8_t)s[i];
    }
    char out[40];
    snprintf(out, sizeof out, "len=%u sum=%08x", (unsigned)s.length(), (unsigned)sum);
    return out;
}

static String run_case(const String &name)
{
    HTTPClient http;
    if (name == "get") {
        http.begin(String(BASE) + "/plain");
        const int code = http.GET();
        return String(code) + " " + summary(http.getString());
    }
    if (name == "chunked") {
        http.begin(String(BASE) + "/chunked");
        const int code = http.GET();
        return String(code) + " " + (http.getTransferEncoding() == HTTPC_TE_CHUNKED ? "te=chunked " : "te=identity ") +
               summary(http.getString());
    }
    if (name == "close") {
        http.begin(String(BASE) + "/close");
        const int code = http.GET();
        return String(code) + " size=" + String(http.getSize()) + " " + summary(http.getString());
    }
    if (name == "post") {
        http.begin(String(BASE) + "/echo");
        http.addHeader("Content-Type", "text/plain");
        const int code = http.POST("posted body");
        return String(code) + " " + http.getString();
    }
    if (name == "put") {
        http.begin(String(BASE) + "/echo");
        const int code = http.PUT("put body");
        return String(code) + " " + http.getString();
    }
    if (name == "delete") {
        http.begin(String(BASE) + "/echo");
        const int code = http.sendRequest("DELETE");
        return String(code) + " " + http.getString();
    }
    if (name == "headers") {
        const char *keys[] = {"X-Reply", "Content-Type"};
        http.collectHeaders(keys, 2);
        http.begin(String(BASE) + "/headers");
        http.addHeader("X-Ask", "question");
        http.setUserAgent("ua-test");
        const int code = http.GET();
        String out = String(code) + " reply=" + http.header("X-Reply") + " type=" + http.header("content-type") +
                     " has=" + (http.hasHeader("X-Reply") ? "1" : "0") + " n=" + String(http.headers()) + " " +
                     http.getString();
        return out;
    }
    if (name == "auth") {
        http.begin(String(BASE) + "/auth");
        http.setAuthorization("user", "pass");
        const int code = http.GET();
        return String(code) + " " + http.getString();
    }
    if (name == "authurl") {
        http.begin("http://user:pass@10.9.0.1:8080/auth");
        const int code = http.GET();
        return String(code) + " " + http.getString();
    }
    if (name == "noredirect") {
        http.begin(String(BASE) + "/redirect");
        const int code = http.GET();
        return String(code) + " location=" + http.getLocation();
    }
    if (name == "redirect") {
        http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
        http.begin(String(BASE) + "/redirect");
        const int code = http.GET();
        return String(code) + " " + summary(http.getString());
    }
    if (name == "redirectpost") {
        /* STRICT does not follow a 302 of a POST; FORCE goes on as a GET. */
        http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
        http.begin(String(BASE) + "/redirect");
        const int strict = http.POST("x");
        http.getString();
        http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
        const int forced = http.POST("x");
        return String(strict) + " " + String(forced) + " " + summary(http.getString());
    }
    if (name == "reuse") {
        /* Three requests on one connection: the server counts its connections. */
        http.begin(String(BASE) + "/conn");
        String out;
        for (int i = 0; i < 3; i++) {
            const int code = http.GET();
            out += String(code) + ":" + http.getString() + " ";
        }
        http.end();
        return out;
    }
    if (name == "noreuse") {
        http.setReuse(false);
        http.begin(String(BASE) + "/conn");
        String out;
        for (int i = 0; i < 2; i++) {
            const int code = http.GET();
            out += String(code) + ":" + http.getString() + " ";
        }
        return out;
    }
    if (name == "stream") {
        http.begin(String(BASE) + "/plain");
        const int code = http.GET();
        struct Sum : public Stream {
            String text;
            int available() override { return 0; }
            int read() override { return -1; }
            int peek() override { return -1; }
            size_t write(uint8_t b) override { text += (char)b; return 1; }
        } sink;
        const int n = http.writeToStream(&sink);
        return String(code) + " n=" + String(n) + " " + summary(sink.text);
    }
    if (name == "head") {
        http.begin(String(BASE) + "/plain");
        const int code = http.sendRequest("HEAD");
        const int size = http.getSize();
        const String body = http.getString();
        const int again = http.GET();
        return String(code) + " size=" + String(size) + " body=" + String(body.length()) + " then=" + String(again) +
               " " + summary(http.getString());
    }
    if (name == "refused") {
        http.begin("http://10.9.0.1:8081/");
        const int code = http.GET();
        return String(code) + " " + HTTPClient::errorToString(code);
    }
    if (name == "timeout") {
        http.setTimeout(500);
        http.begin(String(BASE) + "/stall");
        const int code = http.GET();
        return String(code) + " " + HTTPClient::errorToString(code);
    }
    if (name == "longline") {
        http.begin(String(BASE) + "/longheader");
        const int code = http.GET();
        return String(code) + " " + HTTPClient::errorToString(code);
    }
    if (name == "notfound") {
        http.begin(String(BASE) + "/missing");
        const int code = http.GET();
        return String(code) + " " + http.getString();
    }
    if (name == "https") {
        return String(http.begin("https://10.9.0.1/") ? "began" : "refused");
    }
    if (name == "tls") {
        // HTTPS: the same calls on a NetworkClientSecure (no check: the test's certificate names no host).
        NetworkClientSecure tls;
        tls.setInsecure();
        if (!http.begin(tls, "https://10.9.0.1:8443/plain")) {
            return "begin failed";
        }
        const int code = http.GET();
        String out = String(code) + " " + summary(http.getString());
        http.end();
        return out;
    }
    if (name == "big") {
        http.begin(String(BASE) + "/big");
        const int code = http.GET();
        struct Count : public Stream {
            uint32_t n = 0, sum = 0;
            int available() override { return 0; }
            int read() override { return -1; }
            int peek() override { return -1; }
            size_t write(uint8_t b) override { sum = sum * 31u + b; n++; return 1; }
            size_t write(const uint8_t *p, size_t len) override { for (size_t i = 0; i < len; i++) write(p[i]); return len; }
        } sink;
        const int n = http.writeToStream(&sink);
        char out[64];
        snprintf(out, sizeof out, "%d n=%d len=%u sum=%08x", code, n, (unsigned)sink.n, (unsigned)sink.sum);
        return out;
    }
    return "unknown";
}

void setup()
{
    setvbuf(stdout, nullptr, _IOLBF, 0);
    tap.config(IPAddress(10, 9, 0, 2), IPAddress(10, 9, 0, 1), IPAddress(255, 255, 255, 0), IPAddress(10, 9, 0, 1));
    static const uint8_t mac[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x02};
    if (!tap.begin("tap0", mac)) {
        printf("BEGIN FAIL\n");
        exit(1);
    }
    static const char *keys[] = {"X-Test"};
    server.collectHeaders(keys, 1);
    server.on("/", [] { server.send(200, "text/plain", "hello"); });
    server.on("/echo", [] {
        String a;
        for (int i = 0; i < server.args(); i++) {
            if (server.argName(i) == "plain") {
                continue;
            }
            a += server.argName(i) + "=" + server.arg(i) + ";";
        }
        server.send(200, "text/plain", "M " + methodName(server.method()) + " A " + a + " B " + server.arg("plain"));
    });
    server.on(UriBraces("/users/{}/x"), HTTP_GET, [] { server.send(200, "text/plain", "user " + server.pathArg(0)); });
    server.on("/auth", HTTP_GET, [] {
        if (!server.authenticate("admin", "secret")) {
            server.requestAuthentication(BASIC_AUTH, "test");
            return;
        }
        server.send(200, "text/plain", "welcome");
    });
    server.on("/chunked", HTTP_GET, [] {
        server.setContentLength(CONTENT_LENGTH_UNKNOWN);
        server.send(200, "text/plain", "");
        server.sendContent("one,");
        server.sendContent("two,");
        server.sendContent("three");
        server.sendContent("");
    });
    server.on("/header", HTTP_GET, [] { server.send(200, "text/plain", "x-test=" + server.header("X-Test")); });
    server.on("/cors", HTTP_GET, [] {
        server.enableCORS(true);
        server.send(200, "text/plain", "cors");
        server.enableCORS(false);
    });
    server.onNotFound([] { server.send(404, "text/plain", "nope " + server.uri()); });
    server.begin();
    command.begin(9999);
}

void loop()
{
    if (!reported && tap.localIP() != IPAddress(0, 0, 0, 0)) {
        reported = true;
        printf("IP %s\n", tap.localIP().toString().c_str());
    }
    server.handleClient();
    if (command.parsePacket() > 0) {
        char buf[64] = {};
        command.read(buf, sizeof buf - 1);
        if (buf[0] == 'C' && buf[1] == ' ') {
            const String name = String(buf + 2);
            printf("HC %s %s\n", name.c_str(), run_case(name).c_str());
        }
    }
}
