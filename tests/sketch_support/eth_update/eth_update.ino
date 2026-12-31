/* HTTPUpdate and ArduinoOTA on this core's Ethernet, with and without the
 * Remote Update loader (tests/instrumented/eth/test_eth_update.py and
 * test_eth_ota.py). Console on CONSOLE (bench_console.h):
 *
 *   ready <nonce>          READY <nonce> <build id> <ETH.begin 0/1>
 *   ip                     IP <address>
 *   pin <ip> <mac>         PIN <0 or lwIP error>: a static ARP entry
 *   info                   INFO <tag> <state> <isTrial> <canRollBack> <capacity> <isPending>
 *                          state: ch32rv_update_state() (0 confirmed, 1 on trial, 255 nothing the loader installed)
 *   update <url> [stay]    httpUpdate.update(); a failure, a 304 or `stay` answers
 *                          UPDATE <result> <getLastError()>, otherwise the board restarts
 *   random <url>           GET into Update.beginRandomAccess() / writeAt() under a 300 ms watchdog (the
 *                          sketch feeds between pieces, not inside the calls): RANDOM <0/1> <getError()>
 *                          <bytes>, then with 1 the board restarts
 *   confirm                Update.confirm(): CONFIRM <isTrial after it>
 *   rollback               Update.rollBack(): ROLLBACK 0 when refused, otherwise the board restarts
 *   keep <0/1>             Update.keepPrevious(): KEEP <0/1>
 *   cancel                 Update.cancelPending(): CANCEL <isPending after it>
 *   mac                    the MAC's counters and registers: MAC ...
 *   ota                    ArduinoOTA's callbacks so far: OTA <onStart> <onEnd> <onError> <last error or -1>
 *                          <onProgress calls>
 *   noinit <hex>           a CH32RV_NOINIT variable: NOINIT <what it held>, and holds <hex> from now on
 *   restart                CH32RV.restart()
 *   hang                   the watchdog at 500 ms, never fed: a reset that is not a restart
 *
 * The tag is 16 characters of the image the test rewrites in the .bin it
 * serves, so an installed image tells which one it is. A tag that starts
 * with L makes updateConfirmLater() true: that image stays on trial until
 * `confirm`. One that starts with H is on trial too and never gets to its
 * console: setup() starts the watchdog and stops, so the loader brings the
 * sketch before back. One that starts with E stops in a global constructor,
 * before setup(), with no watchdog of its own.
 *
 * Always: ArduinoOTA on UDP 3232, password "bench". */
#include <Arduino.h>
#include <CH32RV.h>
#include "bench_console.h"
#include <Network.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <lwip/etharp.h>
#include <string.h>

#ifndef BENCH_BUILD_ID
#error BENCH_BUILD_ID must identify this compilation
#endif

/* Read through a volatile pointer: the compiler must not fold the text the
 * test rewrites in the image. */
__attribute__((used)) static const char update_tag[] = "UPDTAG=0000000000000000";
static const volatile char *const tag = update_tag + 7;

static struct StopsEarly {
    StopsEarly()
    {
        while (tag[0] == 'E') {
        }
    }
} stops_early;

static uint32_t across CH32RV_NOINIT;

static bool begun;
static char line[200];
static uint8_t used;

static uint16_t otaStarts, otaEnds, otaErrors, otaProgress;
static int otaLastError = -1;

bool updateConfirmLater() { return tag[0] == 'L' || tag[0] == 'H'; }

static void info()
{
    char text[17];
    for (int i = 0; i < 16; i++) {
        text[i] = tag[i];
    }
    text[16] = 0;
    CONSOLE.printf("INFO %s %u %d %d %lu %d\n", text, (unsigned)ch32rv_update_state(), Update.isTrial() ? 1 : 0,
                   Update.canRollBack() ? 1 : 0, (unsigned long)Update.capacity(), Update.isPending() ? 1 : 0);
}

static void update(const char *url, bool stay)
{
    NetworkClient client;
    httpUpdate.rebootOnUpdate(!stay);
    const t_httpUpdate_return result = httpUpdate.update(client, url, "current");
    CONSOLE.printf("UPDATE %d %d\n", (int)result, httpUpdate.getLastError());
}

/* The body in 256-byte pieces to Update.writeAt(), the watchdog fed per call. */
class PieceSink : public Stream {
public:
    uint32_t at = 0;
    uint16_t fill = 0;
    bool ok = true;
    uint8_t piece[256];
    size_t write(uint8_t b) override { return write(&b, 1); }
    size_t write(const uint8_t *p, size_t n) override
    {
        CH32RV.wdtFeed();
        for (size_t i = 0; i < n; i++) {
            piece[fill++] = p[i];
            if (fill == sizeof piece) {
                flush_piece();
            }
        }
        return n;
    }
    void flush_piece()
    {
        if (fill == 0) {
            return;
        }
        memset(piece + fill, 0xFF, sizeof piece - fill);
        ok = Update.writeAt(at, piece, sizeof piece) && ok;
        at += fill;
        fill = 0;
    }
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
};

static void random_update(const char *url)
{
    static PieceSink sink;
    HTTPClient http;
    bool ok = false;
    sink.at = 0;
    sink.fill = 0;
    sink.ok = true;
    if (http.begin(url) && http.GET() == 200 && http.getSize() > 0) {
        CH32RV.wdtEnable(300);
        /* Whole pieces only: the size rounded up, the last piece filled with 0xFF. The call erases the whole
         * size, which takes longer than 300 ms. */
        if (Update.beginRandomAccess(((size_t)http.getSize() + sizeof sink.piece - 1) & ~(sizeof sink.piece - 1))) {
            CH32RV.wdtFeed();
            http.writeToStream(&sink);
            sink.flush_piece();
            CH32RV.wdtFeed();
            ok = sink.ok && sink.at == (uint32_t)http.getSize() && Update.end();
        }
        http.end();
    }
    CH32RV.wdtFeed();
    CONSOLE.printf("RANDOM %d %d %lu\n", ok ? 1 : 0, (int)Update.getError(), (unsigned long)sink.at);
    if (ok) {
        CONSOLE.flush();
        CH32RV.wdtFeed();
        Update.restart();
    }
    for (;;) {    /* the watchdog cannot be stopped: let it reset the board */
    }
}

static void reply(char *command)
{
    char ip[20], url[96], word[8];
    int n;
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
    } else if (strcmp(command, "info") == 0) {
        info();
    } else if ((n = sscanf(command, "update %95s %7s", url, word)) >= 1) {
        update(url, n == 2 && strcmp(word, "stay") == 0);
    } else if (sscanf(command, "random %95s", url) == 1) {
        random_update(url);
    } else if (strcmp(command, "confirm") == 0) {
        Update.confirm();
        CONSOLE.printf("CONFIRM %d\n", Update.isTrial() ? 1 : 0);
    } else if (strcmp(command, "rollback") == 0) {
        CONSOLE.printf("ROLLBACK %d\n", Update.rollBack() ? 1 : 0);
    } else if (sscanf(command, "keep %d", &n) == 1) {
        Update.keepPrevious(n != 0);
        CONSOLE.printf("KEEP %d\n", n != 0);
    } else if (strcmp(command, "cancel") == 0) {
        Update.cancelPending();
        CONSOLE.printf("CANCEL %d\n", Update.isPending() ? 1 : 0);
    } else if (strcmp(command, "ota") == 0) {
        CONSOLE.printf("OTA %u %u %u %d %u\n", otaStarts, otaEnds, otaErrors, otaLastError, otaProgress);
    } else if (strcmp(command, "mac") == 0) {
        /* The MAC's state, for a transfer that stopped: frames in and out, frames the MAC flagged, MAC resets
         * after an overflow, link changes, link, then (the MAC at 0x40028000) MACCR, DMASR, DMAOMR, the
         * descriptor the DMA is at and the receive descriptors' status words. Not the missed-frame counter:
         * reading clears it, and the driver looks at it. */
        CONSOLE.printf("MAC %lu %lu %lu %lu %lu %d", (unsigned long)ETH.framesReceived(),
                       (unsigned long)ETH.framesSent(), (unsigned long)ETH.receiveErrors(),
                       (unsigned long)ETH.receiveOverflows(), (unsigned long)ETH.linkChanges(), ETH.linkUp() ? 1 : 0);
#if defined(CH32RV_SERIES_CH32V307) || defined(CH32RV_SERIES_CH32V407) || defined(CH32RV_SERIES_CH32V467)
        {
            volatile uint32_t *mac = (volatile uint32_t *)0x40028000u, *dma = (volatile uint32_t *)0x40029000u;
            const uint32_t now = dma[0x4C / 4];
            CONSOLE.printf(" %08lx %08lx %08lx %08lx :", (unsigned long)mac[0], (unsigned long)dma[0x14 / 4],
                           (unsigned long)dma[0x18 / 4], (unsigned long)now);
            const uint32_t *first = (const uint32_t *)dma[0x0C / 4], *d = first;
            for (int i = 0; i < 8 && d; i++) {
                CONSOLE.printf(" %c%08lx", (uint32_t)(uintptr_t)d == now ? '>' : ' ', (unsigned long)d[0]);
                d = (const uint32_t *)d[3];
                if (d == first) {
                    break;
                }
            }
        }
#endif
        CONSOLE.print("\n");
    } else if (strncmp(command, "noinit ", 7) == 0) {
        CONSOLE.printf("NOINIT %08lx\n", (unsigned long)across);
        across = strtoul(command + 7, nullptr, 16);
    } else if (strcmp(command, "restart") == 0) {
        CONSOLE.flush();
        CH32RV.restart();
    } else if (strcmp(command, "hang") == 0) {
        CONSOLE.flush();
        CH32RV.wdtEnable(500);
        for (;;) {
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
    if (tag[0] == 'H') {
        CH32RV.wdtEnable(500);
        for (;;) {
        }
    }
    begun = ETH.begin();
    ArduinoOTA.setPassword("bench");
    ArduinoOTA.onStart([] { otaStarts++; });
    ArduinoOTA.onEnd([] { otaEnds++; });
    ArduinoOTA.onProgress([](unsigned int, unsigned int) { otaProgress++; });
    ArduinoOTA.onError([](ota_error_t error) {
        otaErrors++;
        otaLastError = (int)error;
    });
    ArduinoOTA.begin();
}

void loop()
{
    ArduinoOTA.handle();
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
