/* The host test sketch: the Network library on a tap device, serving what
 * test_network_host.py exercises. Only the library's public API is used.
 *
 *   STACK_MODE=static  10.9.0.2/24, gateway and DNS 10.9.0.1
 *   STACK_MODE=dhcpc   DHCP (the test runs dnsmasq)
 *   STACK_MODE=dhcps   static 10.9.0.2 and a DHCP server: 10.9.0.3-6, DNS 10.9.0.53 offered, no router
 *   STACK_MODE=ncm     the same as dhcps through CH32RVUsbDeviceNet's EspUsbDevice-style calls,
 *                      on host/CH32RVUsbDevice.h's stand-in for the USB function
 *
 *   stdout "IP a.b.c.d" once there is an address
 *   UDP 7 echo; TCP 7 echo; TCP 9 discard ("DISCARD <bytes>" when the peer closes);
 *   TCP 19 sends SOURCE_BYTES of PATTERN and closes
 *   TCP 13 reads one line with Stream::readStringUntil() (timedRead: read() must keep the stack
 *   running while it waits), answers it upper-cased, and closes
 *   UDP 9999: "C <port>" connects back and sends 256 KiB of PATTERN -> "CDONE 262144" / "CFAIL"
 *             "D <name>" -> "DNS a.b.c.d" / "DNSFAIL"
 *             "R" (tap) the netif stopped and started again, as a driver's end() / begin(): "RELINK OK"
 *                 when linkUp() was false until the link was reported, "RELINK EARLY" when not
 *             "L <address>" one NetworkUDP sends "loop" to another's port 4000 at <address> (127.0.0.1, or
 *                 the interface's own address) -> "LOOP OK" / "LOOP FAIL"
 *             "T <server>" -> configTime(9 h, 0, server) -> "TIME STARTED"; the SNTP client's
 *                 settimeofday() prints "SETTIME <seconds>" (host/arduino_host.cpp)
 *             "S <host> <port> <how> <n>" NetworkClientSecure to host:port, sends "hello\n", reads one line
 *                 how: ca (TLS_CA), wrongca (TLS_CA_WRONG), bundle (TLS_BUNDLE), insecure, client
 *                 (TLS_CA plus TLS_CLIENT_CERT / TLS_CLIENT_KEY), ca12 / ca13 (TLS_CA, TLS 1.2 / 1.3 only)
 *                 -> "STLS OK <line> <version>" / "STLS FAIL <error> <flags>"; the same line again (n the
 *                 same: the driver's resend on a lossy link) gets the same reply without connecting again
 *             "K" -> the emulated link's counts, as link_stats() prints them (host/link.c)
 *   mDNS: ch32test.local, _http._tcp port 80 with TXT path=/x
 *   TLS_* in the environment name files (PEM, or the bundle's binary).
 */
#include <Network.h>
#include <NetworkClientSecure.h>
#include <NetworkUsbNcm.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host/TapInterface.h"
#include "host/link.h"

static TapInterface tap;
static CH32RVUsbDeviceNet ncm;
static NetworkInterface *ifc = &tap;
static NetworkUDP udpEcho, command;
static NetworkServer echoServer(7, 4), discardServer(9, 2), sourceServer(19, 2), lineServer(13, 1);
static NetworkClient echoClients[4];
static NetworkClient discardClient;
static uint32_t discarded;

/* A file named by an environment variable, NUL-terminated, kept for the run. */
static char *load(const char *var, size_t *size = nullptr)
{
    const char *path = getenv(var);
    FILE *f = path ? fopen(path, "rb") : nullptr;
    if (!f) {
        return nullptr;
    }
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *data = static_cast<char *>(calloc(1, (size_t)n + 1));
    if (data && fread(data, 1, (size_t)n, f) != (size_t)n) {
        free(data);
        data = nullptr;
    }
    fclose(f);
    if (size) {
        *size = (size_t)n;
    }
    return data;
}
static bool reported;

void setup()
{
    setvbuf(stdout, nullptr, _IOLBF, 0);
    const char *mode = getenv("STACK_MODE");
    if (mode && !strcmp(mode, "ncm")) {
        /* As an EspUsbDevice sketch would. */
        ncm.ipConfig(IPAddress(10, 9, 0, 2), IPAddress(10, 9, 0, 1), IPAddress(255, 255, 255, 0));
        ncm.dhcpServer(true);
        ncm.dhcpDns(IPAddress(10, 9, 0, 53));
        ncm.begin();
        if (!ncm.beginNetwork()) {
            printf("BEGIN FAIL\n");
            exit(1);
        }
        ifc = ncm.networkInterface();
        ifc->dnsIP(0, IPAddress(10, 9, 0, 1));   /* the sketch's own lookups go to the test's dnsmasq */
    } else {
        if (mode && (!strcmp(mode, "static") || !strcmp(mode, "dhcps"))) {
            tap.config(IPAddress(10, 9, 0, 2), IPAddress(10, 9, 0, 1), IPAddress(255, 255, 255, 0), IPAddress(10, 9, 0, 1));
        }
        if (mode && !strcmp(mode, "dhcps")) {
            tap.dhcpDns(IPAddress(10, 9, 0, 53));
            if (!tap.dhcpServer(true, 4)) {
                printf("DHCPS FAIL\n");
            }
        }
        static const uint8_t mac[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x02};
        if (!tap.begin("tap0", mac)) {
            printf("BEGIN FAIL\n");
            exit(1);
        }
    }
    MDNS.begin("ch32test");
    MDNS.addService("http", "tcp", 80);
    MDNS.addServiceTxt("http", "tcp", "path", "/x");
    udpEcho.begin(7);
    command.begin(9999);
    echoServer.begin();
    discardServer.begin();
    sourceServer.begin();
    lineServer.begin();
}

static void serveEcho()
{
    NetworkClient incoming = echoServer.accept();
    if (incoming) {
        for (auto &c : echoClients) {
            if (!c.connected()) {
                c = incoming;
                break;
            }
        }
    }
    uint8_t buf[1460];
    for (auto &c : echoClients) {
        if (c.available() > 0) {
            const int n = c.read(buf, sizeof buf);
            if (n > 0 && c.write(buf, (size_t)n) != (size_t)n) {
                printf("ECHO SHORT WRITE\n");
            }
        } else if (!c.connected()) {
            c.stop();
        }
    }
}

static void serveDiscard()
{
    /* Whether a connection is held, not `!discardClient`: that is connected(), false once the peer's FIN has come
     * with nothing left to read - and the FIN can come in another server's pump, after the last read here, so the
     * connection was replaced by the next accept() without its DISCARD line. */
    if (discardClient == NetworkClient()) {
        discardClient = discardServer.accept();
        discarded = 0;
        return;
    }
    uint8_t buf[1460];
    while (discardClient.available() > 0) {
        const int n = discardClient.read(buf, sizeof buf);
        if (n > 0) {
            discarded += (uint32_t)n;
        }
    }
    if (!discardClient.connected()) {
        printf("DISCARD %u\n", (unsigned)discarded);
        discardClient.stop();     /* lets go of the connection: equal to NetworkClient() again */
    }
}

static bool sendPattern(NetworkClient &c, uint32_t total)
{
    uint8_t buf[1460];
    for (uint32_t off = 0; off < total;) {
        const uint32_t n = total - off < sizeof buf ? total - off : (uint32_t)sizeof buf;
        for (uint32_t i = 0; i < n; i++) {
            buf[i] = PATTERN(off + i);
        }
        const size_t w = c.write(buf, n);
        if (w == 0) {
            return false;
        }
        off += (uint32_t)w;
    }
    return true;
}

static void serveSource()
{
    NetworkClient c = sourceServer.accept();
    if (c) {
        c.setTimeout(10000);
        if (!sendPattern(c, SOURCE_BYTES)) {
            printf("SOURCE FAIL\n");
        }
        c.stop();
    }
}

static void serveLine()
{
    NetworkClient c = lineServer.accept();
    if (c) {
        c.setTimeout(5000);
        String line = c.readStringUntil('\n');
        line.toUpperCase();
        c.print(line);
        c.print('\n');
        c.stop();
    }
}

static void reply(const char *text)
{
    command.beginPacket();
    command.write((const uint8_t *)text, strlen(text));
    command.endPacket();
}

extern bool host_no_rx_memory;   /* host/arduino_host.cpp */

static void serveCommands()
{
    if (!command.parsePacket()) {
        return;
    }
    char line[80] = {0};
    command.read((unsigned char *)line, sizeof line - 1);
    char *nl = strpbrk(line, "\r\n");
    if (nl) {
        *nl = 0;
    }
    if (line[0] == 'C') {
        NetworkClient c;
        c.setTimeout(10000);
        if (c.connect(command.remoteIP(), (uint16_t)atoi(line + 2)) && sendPattern(c, 256 * 1024)) {
            c.stop();
            reply("CDONE 262144");
        } else {
            reply("CFAIL");
        }
    } else if (line[0] == 'S') {
        /* "S <host> <port> <how> <n>": the driver resends a command the link lost (or whose reply it lost) with
         * the same n; the one already done is answered again, not connected twice. */
        static char lastLine[80], lastText[160];
        if (lastLine[0] && !strcmp(line, lastLine)) {
            reply(lastText);
            return;
        }
        char host[64] = {0}, how[16] = {0};
        unsigned port = 0;
        sscanf(line + 2, "%63s %u %15s", host, &port, how);
        static NetworkClientSecure tls;
        static char *ca = load("TLS_CA"), *wrong = load("TLS_CA_WRONG"), *cert = load("TLS_CLIENT_CERT"),
                    *key = load("TLS_CLIENT_KEY");
        static size_t bundleSize;
        static char *bundle = load("TLS_BUNDLE", &bundleSize);
        tls.setCertificate(nullptr);
        tls.setPrivateKey(nullptr);
        tls.setTlsVersions(NetworkClientSecure::TlsVersion::TLS1_2, NetworkClientSecure::TlsVersion::TLS1_3);
        if (!strcmp(how, "ca12") || !strcmp(how, "ca13")) {
            const auto v = how[3] == '2' ? NetworkClientSecure::TlsVersion::TLS1_2 : NetworkClientSecure::TlsVersion::TLS1_3;
            tls.setTlsVersions(v, v);
            tls.setCACert(ca);
        } else if (!strcmp(how, "ca")) {
            tls.setCACert(ca);
        } else if (!strcmp(how, "wrongca")) {
            tls.setCACert(wrong);
        } else if (!strcmp(how, "bundle")) {
            tls.setCACertBundle(reinterpret_cast<const uint8_t *>(bundle), bundleSize);
        } else if (!strcmp(how, "insecure")) {
            tls.setInsecure();
        } else if (!strcmp(how, "client")) {
            tls.setCACert(ca);
            tls.setCertificate(cert);
            tls.setPrivateKey(key);
        }
        char text[160];
        if (tls.connect(host, (uint16_t)port)) {
            tls.print("hello\n");
            char got[64] = {0};
            size_t n = 0;
            const uint32_t start = millis();
            while (n < sizeof got - 1 && millis() - start < 10000) {
                const int c = tls.read();
                if (c < 0) {
                    delay(1);
                    continue;
                }
                if (c == '\n') {
                    break;
                }
                got[n++] = (char)c;
            }
            const unsigned version = tls.tlsVersion();
            tls.stop();
            snprintf(text, sizeof text, "STLS OK %s 0x%04x", got, version);
        } else {
            snprintf(text, sizeof text, "STLS FAIL -0x%04x 0x%x", (unsigned)-tls.lastError(nullptr, 0), (unsigned)tls.verifyFlags());
        }
        memcpy(lastLine, line, sizeof lastLine);
        memcpy(lastText, text, sizeof lastText);
        reply(text);
    } else if (line[0] == 'Y') {
        /* "Y <port> <n>": connects with the default timeout while the link loses the first n SYNs. */
        unsigned port = 0;
        int syns = 0;
        sscanf(line + 2, "%u %d", &port, &syns);
        link_lose_syns(syns);
        NetworkClient c;
        const uint32_t start = millis();
        const bool ok = c.connect(command.remoteIP(), (uint16_t)port);
        const uint32_t took = millis() - start;
        link_lose_syns(0);
        c.stop();
        char text[40];
        snprintf(text, sizeof text, "SYN %s %u", ok ? "OK" : "FAIL", (unsigned)took);
        reply(text);
    } else if (line[0] == 'K') {
        char text[200];
        link_stats_text(text, sizeof text);
        reply(text);
    } else if (line[0] == 'T') {
        configTime(9 * 3600, 0, line + 2);
        reply("TIME STARTED");
    } else if (line[0] == 'L') {
        IPAddress to;
        to.fromString(line + 2);
        static NetworkUDP from, at;
        at.begin(4000);
        from.begin(4001);
        from.beginPacket(to, 4000);
        from.printf("%s%c", "loo", 'p');   /* printf(), as on arduino-esp32's Print */
        bool ok = from.endPacket() == 1;
        char got[8] = {0};
        const uint32_t start = millis();
        while (ok && millis() - start < 2000 && at.parsePacket() <= 0) {
            delay(1);
        }
        ok = ok && at.read((unsigned char *)got, sizeof got - 1) == 4 && !strcmp(got, "loop");
        at.stop();
        from.stop();
        reply(ok ? "LOOP OK" : "LOOP FAIL");
    } else if (line[0] == 'M') {
        host_no_rx_memory = line[2] == '1';
        reply("MEM OK");
    } else if (line[0] == 'R' && ifc == &tap) {
        reply(tap.restart() ? "RELINK EARLY" : "RELINK OK");
    } else if (line[0] == 'D') {
        IPAddress ip;
        char text[40];
        if (Network.hostByName(line + 2, ip)) {
            snprintf(text, sizeof text, "DNS %s", ip.toString().c_str());
        } else {
            snprintf(text, sizeof text, "DNSFAIL");
        }
        reply(text);
    }
}

void loop()
{
    if (!reported && ifc->hasIP()) {
        reported = true;
        printf("IP %s\n", ifc->localIP().toString().c_str());
    }
    if (udpEcho.parsePacket() > 0) {
        uint8_t buf[1500];
        const int got = udpEcho.read(buf, sizeof buf);
        udpEcho.beginPacket();
        udpEcho.write(buf, (size_t)got);
        udpEcho.endPacket();
    }
    serveEcho();
    serveDiscard();
    serveSource();
    serveLine();
    serveCommands();
}
