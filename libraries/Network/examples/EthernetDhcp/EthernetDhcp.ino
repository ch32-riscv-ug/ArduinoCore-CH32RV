// en: DHCP with a fixed address to fall back on, switched at run time from Serial; the address is told again after
//     the cable comes back.
// ja: DHCPで起動し、答えが無ければ固定アドレスに切り替える。シリアルからDHCPと固定を切り替える。ケーブルを
//     挿し直した後のアドレスも表示する。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

/* requires: ETHERNET */

#include <Network.h>

// en: The fixed address: pick one outside the DHCP server's range on your network.
// ja: 固定アドレス。手元のネットワークのDHCPの範囲の外を選ぶ。
static const IPAddress FIXED_IP(192, 168, 1, 200);
static const IPAddress FIXED_GATEWAY(192, 168, 1, 1);
static const IPAddress FIXED_MASK(255, 255, 255, 0);
static const IPAddress FIXED_DNS(192, 168, 1, 1);
static const uint32_t DHCP_WAIT_MS = 10000;      // en: then fall back / ja: これを過ぎたら固定へ

static bool dhcp = true;
static bool wasUp;
static uint32_t shown;                            // en: the address last printed / ja: 最後に表示したアドレス
static uint32_t waitingSince;
static char line[16];
static uint8_t used;

static void useDhcp()
{
    dhcp = true;
    ETH.config();                                // en: all zero: DHCP / ja: 全部0でDHCP
    waitingSince = millis();
    Serial.println("Mode: DHCP");
}

static void useFixed()
{
    dhcp = false;
    ETH.config(FIXED_IP, FIXED_GATEWAY, FIXED_MASK, FIXED_DNS);
    Serial.println("Mode: fixed");
}

static void printAddress()
{
    Serial.print(dhcp ? "DHCP " : "Fixed ");
    Serial.print(ETH.localIP());
    Serial.print("/");
    Serial.print(ETH.subnetCIDR());
    Serial.print("  gateway ");
    Serial.print(ETH.gatewayIP());
    Serial.print("  DNS ");
    Serial.println(ETH.dnsIP());
}

static void command(const char *text)
{
    if (strcmp(text, "dhcp") == 0) {
        useDhcp();
    } else if (strcmp(text, "fixed") == 0) {
        useFixed();
    } else if (strcmp(text, "show") == 0) {
        Serial.print(ETH.linkUp() ? "Link up, " : "Link down, ");
        printAddress();
    } else {
        Serial.println("Commands: dhcp, fixed, show");
    }
}

void setup()
{
    Serial.begin(115200);
    delay(100);
    // en: The name the DHCP server sees (many routers list it); set before begin().
    // ja: DHCPサーバーに伝える名前（ルーターの一覧に出ることが多い）。begin()の前に設定する。
    ETH.setHostname("ch32rv-dhcp");
    if (!ETH.begin()) {
        Serial.println("ETH.begin() failed");
        return;
    }
    Serial.print("Host name ");
    Serial.println(ETH.getHostname());
    waitingSince = millis();
    Serial.println("Mode: DHCP (type dhcp, fixed or show)");
}

void loop()
{
    while (Serial.available()) {
        const int c = Serial.read();
        if (c == '\n' || c == '\r') {
            if (used) {
                line[used] = 0;
                used = 0;
                command(line);
            }
        } else if (used < sizeof line - 1) {
            line[used++] = (char)c;
        }
    }

    const bool up = ETH.linkUp();
    if (up != wasUp) {
        wasUp = up;
        Serial.println(up ? "Link up" : "Link down");
        waitingSince = millis();                 // en: DHCP asks again on link up / ja: リンクが戻るとDHCPが聞き直す
    }
    // en: Print each new address, whether DHCP, the fallback or a command changed it.
    // ja: アドレスが変わるたびに表示する（DHCP・切り替え・コマンドのどれで変わっても）。
    const bool ip = ETH.hasIP();
    const uint32_t now = ip ? (uint32_t)ETH.localIP() : 0;
    if (now != shown) {
        shown = now;
        if (ip) {
            printAddress();
        } else {
            Serial.println("Address lost");
        }
    }
    // en: No DHCP answer in time: fall back to the fixed address (dhcp goes back to trying).
    // ja: 期限までにDHCPの答えが無ければ固定アドレスにする（dhcpでまた試す）。
    if (dhcp && up && !ip && millis() - waitingSince > DHCP_WAIT_MS) {
        Serial.println("No DHCP answer: falling back to the fixed address");
        useFixed();
    }
    delay(10);
}
