# ネットワークの使い方

[English](networking.md)

Ethernet か USB でネットワークにつなぎ、Web サーバー、HTTP / HTTPS、時刻合わせ、ネットワーク越しの書き込みまでを順に試すためのガイドです。
CH32 に Wi-Fi はありません。API は ESP32 の Arduino コアの `Network` 系に合わせてあり、`WiFiClient` を使うスケッチは `NetworkClient` に読み替えます。

## どの石で何ができるか

| つなぎ方 | 石 | 備考 |
|---|---|---|
| Ethernet（10 Mbit/s、PHY 内蔵） | V203RB、V208（CBU6 を除く） | CPU Clock は「Ethernet」と付いた 60 MHz か 120 MHz。このクロックでは USB を使えない |
| Ethernet（10 Mbit/s、PHY 内蔵） | V307 | 既定のクロックのまま。基板に 8 MHz の水晶が要る |
| Ethernet（10 / 100 Mbit/s、PHY 内蔵） | V317、V407 / V467、H417 | 既定のクロックのまま。基板に水晶が要る（V317 は 8 MHz、ほかは 25 MHz） |
| USB でネットワークの口になる（CDC-NCM） | USB デバイスのある全系列 | ケーブル 1 本で PC とつながる。ルーターもドライバーも要らない |
| USB ホストで USB の LAN アダプターや NCM の機器につなぐ | USB ホストのある系列 | [UsbHostNetwork](../../libraries/Network/examples/UsbHostNetwork/README.ja.md) |

使える機能は、RAM と flash の量で決まります。

| したいこと | 必要なもの |
|---|---|
| TCP / UDP、Web サーバー、HTTP | flash に約 40〜50 KB、RAM に約 33〜37 KB。USB の NCM だけなら、RAM は約 14 KB で、64 KB / 20 KB の石にも入る |
| HTTPS、TLS | V307 / V317（RAM を 96 KB 以上にする）、V407 / V467、H41x。flash は約 145〜200 KB |
| ネットワーク越しの書き込み | スケッチが flash の半分より小さいか、[Remote Update](board-menus.ja.md) を On にできる石 |

RAM の割り当ては、ツール → **Flash / RAM Split** で選べます（V203RB、V208、V303〜V317 の一部、V407、V467）。

## 1. つながることを確かめる

### Ethernet

RJ45 をつないで [EthernetStatus](../../libraries/Network/examples/EthernetStatus/README.ja.md) を書き込みます。リンクの速さと、DHCP でもらったアドレスが `Serial` に出ます。

```cpp
#include <Network.h>

void setup() {
  Serial.begin(115200);
  if (!ETH.begin()) {                  // 始めるだけで、待たない
    Serial.println("水晶が動かないか、PHY が答えない");
    return;
  }
  while (!ETH.hasIP()) delay(100);     // DHCP を待つ
  Serial.println(ETH.localIP());
}

void loop() {}
```

- PHY は石に入っているので、ESP32 のように PHY の種類や端子を `ETH.begin()` に渡しません。
- 固定アドレスにするときは、`begin()` の前に `ETH.config(ip, gateway, mask, dns)` を呼びます。
- 自分の基板では、石と RJ45 の間にパルストランスが要ります（トランス入りの RJ45 を使うのが簡単です）。

### USB（NCM）

[UsbNcmNetwork](../../libraries/Network/examples/UsbNcmNetwork/README.ja.md) を書き込み、ボードの USB を PC につなぎます。PC にネットワークの口が 1 つ増え、ブラウザで `http://192.168.7.1/` が開きます。

ボードは、アドレスだけを PC に配ります。PC のインターネットへの経路は変わりません。

## 2. Web サーバーを作る

```cpp
#include <Network.h>
#include <WebServer.h>

WebServer server(80);

void setup() {
  ETH.begin();
  server.on("/", [] { server.send(200, "text/plain", "hello"); });
  server.on("/led", [] {
    digitalWrite(PC13, server.arg("on") == "1");
    server.send(200, "text/plain", "ok");
  });
  pinMode(PC13, OUTPUT);
  server.begin();
}

void loop() {
  server.handleClient();
}
```

- 要求は `loop()` の中で 1 つずつ処理します。`loop()` を長く止めないでください（[スケッチの組み立て方](sketch-guide.ja.md)）。
- `MDNS.begin("sensor")` を足すと、`http://sensor.local/` で開けます（[MdnsWebServer](../../libraries/Network/examples/MdnsWebServer/README.ja.md)）。
- 詳しくは [WebServer](../../libraries/WebServer/README.ja.md) にあります。

## 3. HTTP / HTTPS で取りに行く

```cpp
#include <HTTPClient.h>

HTTPClient http;
http.begin("http://example.com/");
int code = http.GET();                 // 200 など。負の値は通信の失敗
if (code == HTTP_CODE_OK) Serial.println(http.getString());
http.end();
```

HTTPS は、`NetworkClientSecure` を渡します。

```cpp
#include <NetworkClientSecure.h>

NetworkClientSecure tls;
configTime(0, 0, "pool.ntp.org");      // 証明書の期限を確かめるため、先に時計を合わせる
tls.setCACert(rootCaPem);              // 相手のサーバーの根の証明書（PEM）
http.begin(tls, "https://example.com/");
```

- `setInsecure()` は相手を確かめません。試すときだけにしてください。
- 接続のときの計算に数秒かかります。V307 / V317 では、Flash / RAM Split で RAM が 96 KB 以上の項目を選びます。足りないと `connect()` が失敗します。
- 詳しくは [HTTPClient](../../libraries/HTTPClient/README.ja.md) と [NetworkClientSecure](../../libraries/NetworkClientSecure/README.ja.md) にあります。

MQTT や HTTP の一般のライブラリも、`NetworkClient` か `NetworkClientSecure` を渡せば動きます（[よく使われるライブラリ](../../libraries/Network/README.ja.md#よく使われるライブラリ)）。

## 4. 時計を合わせる

```cpp
configTzTime("JST-9", "pool.ntp.org");
struct tm now;
if (getLocalTime(&now)) Serial.println(asctime(&now));
```

合わせた時計の使い方は [休止と時刻](low-power-and-time.ja.md) にあります。

## 5. ネットワーク越しに書き込む

| やり方 | ライブラリ | 向いている使い方 |
|---|---|---|
| Arduino IDE や `ch32rv` から送る | [ArduinoOTA](../../libraries/ArduinoOTA/README.ja.md) | 開発中。同じ LAN のボードが、IDE のポートの一覧に出る |
| ボードがサーバーへ取りに行く | [HTTPUpdate](../../libraries/HTTPUpdate/README.ja.md) | 配った製品の更新 |
| 自分の手順で受け取る | [Update](../../libraries/Update/README.ja.md) | UART など、ほかの経路 |

始める前に、次の 3 つを決めます。

1. **大きさ。** 何もしなければ、新しいスケッチは今のスケッチの後ろの空きに受け取ります。スケッチは flash の半分より小さくしてください。
2. **途中で電源が切れたら。** 入れ替えの間に電源が切れると、スケッチは書きかけになります。直しに行けない所に置くボードでは、ツール → **Remote Update** を On にします。小さなローダーが続きからやり直し、新しいスケッチが動かなければ前のスケッチに戻せます。flash を 3 つに分けるので、スケッチの上限は小さくなります（項目に出ます）。
3. **守り。** ArduinoOTA は `setPassword()` を、HTTPUpdate は HTTPS を使います。どちらも使わないと、同じ LAN の誰でも書き換えられます。

別の石向けにビルドした `.bin` を渡さないでください。受け取っても動きません。

## うまくいかないとき

| 症状 | 確かめること |
|---|---|
| ビルドで「`ETH` runs only at HCLK 60 or 120 MHz」と出る | V203RB / V208 の CPU Clock を、「Ethernet」と付いた項目にする |
| ビルドで `ETH` が見つからない | その型番に Ethernet が無い |
| `ETH.begin()` が false | 基板に水晶があるか。V307 / V317 で 8 MHz でない水晶なら、先に `ETH.setHseFrequency(hz)` |
| リンクが上がらない | ケーブル、トランス、相手のポート |
| アドレスが付かない | DHCP サーバーがあるか。無ければ `ETH.config()` |
| 通信が遅い、切れる | `loop()` が長く止まっていないか。通信は `loop()` の後と `delay()` の中で進む |
| HTTPS だけ失敗する | `tls.lastError()` の値。RAM の不足、時計、証明書。IP アドレスでなくホスト名で接続しているか |
| ビルドで RAM や flash が足りない | Flash / RAM Split、[Flash 使用量の調べ方](flash-size.ja.md) |

ライブラリの細かい動き、上限、大きさは [Network](../../libraries/Network/README.ja.md) にあります。
