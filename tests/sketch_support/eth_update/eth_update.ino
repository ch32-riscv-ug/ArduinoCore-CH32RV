/* HTTPUpdate on this core's Ethernet, with and without the Remote Update
 * loader (tests/instrumented/eth/test_eth_update.py). Console on CONSOLE
 * (bench_console.h):
 *
 *   ready <nonce>          READY <nonce> <build id> <ETH.begin 0/1>
 *   ip                     IP <address>
 *   pin <ip> <mac>         PIN <0 or lwIP error>: a static ARP entry
 *   info                   INFO <tag> <state> <isTrial> <canRollBack> <capacity> <isPending>
 *                          state: ch32rv_update_state() (0 confirmed, 1 on trial, 255 nothing the loader installed)
 *   update <url> [stay]    httpUpdate.update(); a failure, a 304 or `stay` answers
 *                          UPDATE <result> <getLastError()>, otherwise the board restarts
 *   confirm                Update.confirm(): CONFIRM <isTrial after it>
 *   rollback               Update.rollBack(): ROLLBACK 0 when refused, otherwise the board restarts
 *   keep <0/1>             Update.keepPrevious(): KEEP <0/1>
 *   cancel                 Update.cancelPending(): CANCEL <isPending after it>
 *   restart                CH32RV.restart()
 *   hang                   the watchdog at 500 ms, never fed: a reset that is not a restart
 *
 * The tag is 16 characters of the image the test rewrites in the .bin it
 * serves, so an installed image tells which one it is. A tag that starts
 * with L makes updateConfirmLater() true: that image stays on trial until
 * `confirm`. */
#include <Arduino.h>
#include <CH32RV.h>
#include "bench_console.h"
#include <Network.h>
#include <HTTPUpdate.h>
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

static bool begun;
static char line[200];
static uint8_t used;

bool updateConfirmLater() { return tag[0] == 'L'; }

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
    begun = ETH.begin();
}

void loop()
{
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
