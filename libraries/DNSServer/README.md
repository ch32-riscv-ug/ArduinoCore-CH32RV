# DNSServer

[日本語](README.ja.md)

A small DNS server on the Network library. It answers one name, or every name, with one address. The API follows the `DNSServer` of the ESP32 Arduino core. The code is written for this core and contains none of ESP32's.

## Targets

Every board the Network library runs on (the series with an Ethernet MAC, and USB NCM). The example is [CaptivePortal](examples/CaptivePortal/README.md).

It is for a board that hands out addresses itself (`dhcpServer(true)` on a direct Ethernet link or the USB network device): the PC opens the board's page by name, or whatever name it opens leads to the board's page. Name this board as the DNS server in DHCP (`dhcpDns()`).

## Usage

```cpp
#include <Network.h>
#include <DNSServer.h>

DNSServer dns;

ETH.config(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
ETH.dhcpServer(true);
ETH.dhcpDns(IPAddress(192, 168, 4, 1));
ETH.begin();
dns.start(53, "*", IPAddress(192, 168, 4, 1));   // "*": every name
```

- `start(port, domainName, resolvedIP)`: answers A questions about `domainName` with `resolvedIP`. `"*"` is every name. Names are compared without case, and a leading `www.` is not looked at.
- `start()`: port 53, the name given to the constructor (`"*"` when none), the default interface's address.
- `stop()`, `isUp()`, `isCaptive()` (running with `"*"`).
- `setTTL(seconds)`: how long an answer is valid (60 seconds by default).
- `setErrorReplyCode(code)`: the answer for other names (`DNSReplyCode::NonExistentDomain` by default).
- Answers are sent in the Network library's background work. There is nothing to call from `loop()`. `processNextRequest()` is an empty function, kept so that ESP32 sketches build as they are.

## What it answers

- Only A (IPv4) questions get an address. Other types (AAAA and so on) for a matching name get a success with no answer.
- A message with other than one question, or a name longer than 255 characters, is not answered.
- It does not recurse (it forwards nothing to other servers).

## Size

The difference from the same sketch without DNSServer.

| | V307 | V208 | H417 |
|---|---|---|---|
| Flash | +1.1 KB | +1.1 KB | +1.4 KB |
| Static RAM | +28 B | +28 B | +28 B |

While it runs it takes one of lwIP's UDP endpoints.
