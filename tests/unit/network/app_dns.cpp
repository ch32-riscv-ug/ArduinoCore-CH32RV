/* The host test sketch for DNSServer: the Network library on a tap device at
 * 10.9.0.2, driven by dns_driver.py.
 *
 *   UDP 53    every name ("*") -> 10.9.0.2, TTL 60 (the default)
 *   UDP 5300  "Board.Test" -> 10.9.0.7, TTL 30
 *   UDP 5301  "only.test" -> 10.9.0.8, other names Refused
 *   UDP 9999  "S": stop the server on 5300 and print "STOPPED <isUp>"
 */
#include <Network.h>
#include <DNSServer.h>
#include <stdio.h>
#include "host/TapInterface.h"

static TapInterface tap;
static DNSServer all;
static DNSServer one;
static DNSServer refusing;
static NetworkUDP command;
static bool reported;

void setup()
{
    setvbuf(stdout, nullptr, _IOLBF, 0);
    tap.config(IPAddress(10, 9, 0, 2), IPAddress(10, 9, 0, 1), IPAddress(255, 255, 255, 0), IPAddress(10, 9, 0, 1));
    static const uint8_t mac[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x02};
    if (!tap.begin("tap0", mac)) {
        printf("BEGIN FAIL\n");
        exit(1);
    }
    bool ok = all.start(53, "*", IPAddress(10, 9, 0, 2));
    one.setTTL(30);
    ok = one.start(5300, "Board.Test", IPAddress(10, 9, 0, 7)) && ok;
    refusing.setErrorReplyCode(DNSReplyCode::Refused);
    ok = refusing.start(5301, "only.test", IPAddress(10, 9, 0, 8)) && ok;
    printf("START %d captive %d %d\n", ok, all.isCaptive(), one.isCaptive());
    command.begin(9999);
}

void loop()
{
    if (!reported && tap.localIP() != IPAddress(0, 0, 0, 0)) {
        reported = true;
        printf("IP %s\n", tap.localIP().toString().c_str());
    }
    all.processNextRequest();
    if (command.parsePacket() > 0) {
        char buf[8] = {};
        command.read(buf, sizeof buf - 1);
        if (buf[0] == 'S') {
            one.stop();
            printf("STOPPED %d\n", one.isUp());
        }
    }
    delay(1);
}
