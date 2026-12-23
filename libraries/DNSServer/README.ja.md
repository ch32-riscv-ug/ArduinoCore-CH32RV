# DNSServer

[English](README.md)

Network ライブラリの上の小さな DNS サーバーです。1 つの名前、またはすべての名前に、1 つのアドレスを答えます。API は ESP32 の Arduino コアの `DNSServer` に合わせています。コードはこのコアのために書いたもので、ESP32 のものは含みません。

## 対象

Network ライブラリが動くボード（Ethernet の MAC を持つ系列、USB の NCM）すべてです。例は [CaptivePortal](examples/CaptivePortal/README.ja.md) です。

使い道は、ボードが自分でアドレスを配る構成です（Ethernet の直結や USB のネットワークデバイスで `dhcpServer(true)`）。PC からボードのページを名前で開かせる、またはどの名前を開いてもボードのページへ導く、という形になります。DHCP で、このボードを DNS サーバーとして伝えてください（`dhcpDns()`）。

## 使い方

```cpp
#include <Network.h>
#include <DNSServer.h>

DNSServer dns;

ETH.config(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
ETH.dhcpServer(true);
ETH.dhcpDns(IPAddress(192, 168, 4, 1));
ETH.begin();
dns.start(53, "*", IPAddress(192, 168, 4, 1));   // "*": すべての名前
```

- `start(port, domainName, resolvedIP)`: `domainName` への A の問い合わせに `resolvedIP` を答えます。`"*"` はすべての名前です。名前の大文字と小文字は区別せず、先頭の `www.` は無いものとして比べます。
- `start()`: 53 番、コンストラクタに渡した名前（無ければ `"*"`）、既定のインターフェースのアドレスで始めます。
- `stop()`、`isUp()`、`isCaptive()`（`"*"` で動いているか）。
- `setTTL(seconds)`: 答えの有効時間（既定 60 秒）。
- `setErrorReplyCode(code)`: ほかの名前への答え（既定は `DNSReplyCode::NonExistentDomain`）。
- 答えは Network ライブラリの裏の処理で返します。`loop()` から呼ぶものはありません。`processNextRequest()` は、ESP32 のスケッチがそのまま通るように残してある、何もしない関数です。

## 答え方

- 答えるのは A（IPv4）の問い合わせだけです。合う名前へのほかの種類（AAAA など）には、答えなしの成功を返します。
- 問い合わせが 1 つでないもの、名前が 255 文字を超えるものには答えません。
- 再帰の問い合わせ（ほかのサーバーへの転送）はしません。

## 大きさ

DNSServer を使わない同じスケッチとの差です。

| | V307 | V208 | H417 |
|---|---|---|---|
| Flash | +1.1 KB | +1.1 KB | +1.4 KB |
| 静的な RAM | +28 B | +28 B | +28 B |

動いている間、lwIP の UDP の口を 1 つ使います。
