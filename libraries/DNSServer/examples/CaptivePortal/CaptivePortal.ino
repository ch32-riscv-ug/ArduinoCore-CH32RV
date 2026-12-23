// en: A board that a PC plugs straight into: it hands out addresses (DHCP), answers every DNS name with its own
//     address (DNSServer) and serves one page (WebServer), so any http:// name typed on the PC opens that page.
// ja: PC を直接つなぐボード。アドレスを配り（DHCP）、どの DNS 名にも自分のアドレスを答え（DNSServer）、ページを
//     1 つ出す（WebServer）。PC でどの http:// の名前を開いても、そのページになる。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

/* requires: ETHERNET */

#include <Network.h>
#include <DNSServer.h>
#include <WebServer.h>

static const IPAddress ADDRESS(192, 168, 4, 1);
static const IPAddress SUBNET(255, 255, 255, 0);

DNSServer dns;
WebServer server(80);

static void handlePage()
{
    String page = "<!DOCTYPE html><html><body><h1>CH32RV</h1><p>You asked for ";
    page += server.hostHeader();
    page += server.uri();
    page += "</p><p>Up ";
    page += millis() / 1000;
    page += " s</p></body></html>";
    server.send(200, "text/html", page);
}

void setup()
{
    Serial.begin(115200);
    delay(100);
    // en: A static address, and a DHCP server that names this board as the DNS server.
    // ja: 固定のアドレスと、このボードを DNS サーバーとして伝える DHCP サーバー。
    ETH.config(ADDRESS, ADDRESS, SUBNET);
    ETH.dhcpServer(true);
    ETH.dhcpDns(ADDRESS);
    if (!ETH.begin()) {
        Serial.println("ETH.begin() failed");
        return;
    }
    // en: "*": every name. A name instead ("board.lan") answers only that one (and www. of it).
    // ja: "*" はすべての名前。名前を書けば（"board.lan"）、その名前（と www. 付き）だけに答える。
    if (!dns.start(53, "*", ADDRESS)) {
        Serial.println("dns.start() failed");
    }
    server.onNotFound(handlePage);
    server.begin();
    Serial.print("Plug a PC in and open any http:// name; this board is ");
    Serial.println(ADDRESS);
}

void loop()
{
    // en: The DNS server answers in the Network library's background work: nothing to call for it.
    // ja: DNS サーバーは Network ライブラリの裏の処理で答える。ここで呼ぶものは無い。
    server.handleClient();
}
