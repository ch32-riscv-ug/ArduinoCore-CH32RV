/* The bundled HTTPClient and WebServer on this core's Ethernet
 * (tests/instrumented/eth/test_eth_http.py). Console on CONSOLE
 * (bench_console.h):
 *
 *   ready <nonce>                 READY <nonce> <build id> <ETH.begin 0/1>
 *   ip                            IP <address>
 *   pin <ip> <mac>                PIN <0 or lwIP error>: a static ARP entry
 *   hget <url>                    GET, the body through writeToStream():
 *                                 HGET <status> <Content-Length> <body bytes> <CRC-32 hex>
 *   hpost <url> <body>            POST text/plain: HPOST <status> <response body>
 *
 * Always: WebServer on TCP 80, GET /hello -> "hello from ch32rv",
 * POST /echo -> the body, GET /users/{} -> "user <the {}>", anything else 404. */
#include <Arduino.h>
#include <CH32RV.h>
#include "bench_console.h"
#include <Network.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <lwip/etharp.h>
#include <string.h>

#ifndef BENCH_BUILD_ID
#error BENCH_BUILD_ID must identify this compilation
#endif

static bool begun;
static char line[200];
static uint8_t used;

static WebServer server(80);

/* Counts what writeToStream() hands over and keeps its CRC-32. */
class CrcSink : public Stream {
public:
    uint32_t bytes = 0;
    uint32_t crc = 0;
    size_t write(uint8_t b) override { return write(&b, 1); }
    size_t write(const uint8_t *p, size_t n) override
    {
        uint32_t c = ~crc;
        for (size_t i = 0; i < n; i++) {
            c ^= p[i];
            for (int k = 0; k < 8; k++) {
                c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
            }
        }
        crc = ~c;
        bytes += (uint32_t)n;
        return n;
    }
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
};

static void hget(const char *url)
{
    HTTPClient http;
    CrcSink sink;
    int status = HTTPC_ERROR_CONNECTION_REFUSED;
    int size = -1;
    if (http.begin(url)) {
        status = http.GET();
        size = http.getSize();
        if (status > 0) {
            http.writeToStream(&sink);
        }
        http.end();
    }
    CONSOLE.printf("HGET %d %d %lu %08lx\n", status, size, (unsigned long)sink.bytes, (unsigned long)sink.crc);
}

static void hpost(const char *url, const char *body)
{
    HTTPClient http;
    int status = HTTPC_ERROR_CONNECTION_REFUSED;
    String answer;
    if (http.begin(url)) {
        http.addHeader("Content-Type", "text/plain");
        status = http.POST(body);
        if (status > 0) {
            answer = http.getString();
        }
        http.end();
    }
    CONSOLE.printf("HPOST %d %s\n", status, answer.length() ? answer.c_str() : "-");
}

static void reply(char *command)
{
    char ip[20], url[96];
    if (strncmp(command, "ready ", 6) == 0) {
        CONSOLE.printf("READY %s %s %d\n", command + 6, BENCH_BUILD_ID, begun ? 1 : 0);
    } else if (strcmp(command, "ip") == 0) {
        CONSOLE.print("IP ");
        CONSOLE.println(ETH.hasIP() ? ETH.localIP().toString() : String("0.0.0.0"));
    } else if (strncmp(command, "pin ", 4) == 0) {
        unsigned m[6];
        IPAddress a;
        if (sscanf(command + 4, "%19s %x:%x:%x:%x:%x:%x", ip, &m[0], &m[1], &m[2], &m[3], &m[4], &m[5]) != 7 ||
            !a.fromString(ip)) {
            CONSOLE.println("ERROR ARGS");
            return;
        }
        ip4_addr_t i4;
        ip4_addr_set_u32(&i4, (uint32_t)a);
        struct eth_addr e;
        for (int k = 0; k < 6; k++) {
            e.addr[k] = (uint8_t)m[k];
        }
        CONSOLE.print("PIN ");
        CONSOLE.println((int)etharp_add_static_entry(&i4, &e));
    } else if (sscanf(command, "hget %95s", url) == 1) {
        hget(url);
    } else if (strncmp(command, "hpost ", 6) == 0) {
        int at = 0;
        if (sscanf(command, "hpost %95s %n", url, &at) == 1 && at > 0) {
            hpost(url, command + at);
        } else {
            CONSOLE.println("ERROR ARGS");
        }
    } else {
        CONSOLE.println("ERROR UNKNOWN");
    }
}

void setup()
{
    CONSOLE_BEGIN(115200);
    CONSOLE.print("STARTUP ");
    CONSOLE.println(CH32RV.getResetReasonName());
    begun = ETH.begin();
    server.on("/hello", HTTP_GET, [] { server.send(200, "text/plain", "hello from ch32rv"); });
    server.on("/echo", HTTP_POST, [] { server.send(200, "text/plain", server.arg("plain")); });
    server.on(UriBraces("/users/{}"), HTTP_GET, [] { server.send(200, "text/plain", "user " + server.pathArg(0)); });
    server.onNotFound([] { server.send(404, "text/plain", "missing " + server.uri()); });
    server.begin();
}

void loop()
{
    server.handleClient();
    while (CONSOLE.available()) {
        const int c = CONSOLE.read();
        if (c == '\n') {
            line[used] = 0;
            used = 0;
            reply(line);
        } else if (c != '\r' && used < sizeof line - 1) {
            line[used++] = (char)c;
        }
    }
}
