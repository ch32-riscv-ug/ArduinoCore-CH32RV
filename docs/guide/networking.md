# Using the network

[日本語](networking.ja.md)

This guide connects a board to a network over Ethernet or USB, and goes on step by step to a web server, HTTP / HTTPS, the time, and uploading over the network.
There is no Wi-Fi on the CH32. The API follows the `Network` family of the ESP32 Arduino core; read `NetworkClient` where a sketch says `WiFiClient`.

## Which chip can do what

| Connection | Chips | Notes |
|---|---|---|
| Ethernet (10 Mbit/s, PHY built in) | V203RB, V208 (not CBU6) | CPU Clock must be one of the "Ethernet" entries, 60 or 120 MHz. USB does not work at those clocks |
| Ethernet (10 Mbit/s, PHY built in) | V307 | At the default clock. The board needs an 8 MHz crystal |
| Ethernet (10 / 100 Mbit/s, PHY built in) | V317, V407 / V467, H417 | At the default clock. The board needs a crystal (8 MHz on V317, 25 MHz on the others) |
| A network adapter over USB (CDC-NCM) | Every series with a USB device | One cable to the PC; no router and no driver |
| A USB LAN adapter or an NCM device on the USB host | The series with a USB host | [UsbHostNetwork](../../libraries/Network/examples/UsbHostNetwork/README.md) |

RAM and flash decide what fits.

| To do this | You need |
|---|---|
| TCP / UDP, a web server, HTTP | About 40 to 50 KB of flash and 33 to 37 KB of RAM. USB NCM alone takes about 14 KB of RAM and fits a 64 KB / 20 KB chip too |
| HTTPS, TLS | V307 / V317 (with 96 KB of RAM or more), V407 / V467, H41x. About 145 to 200 KB of flash |
| Upload over the network | A sketch smaller than half the flash, or a chip where [Remote Update](board-menus.md) can be turned on |

Tools > **Flash / RAM Split** sets how much of the memory is RAM (V203RB, V208, some of V303 to V317, V407, V467).

## 1. See that it connects

### Ethernet

Plug in the RJ45 and upload [EthernetStatus](../../libraries/Network/examples/EthernetStatus/README.md). `Serial` shows the link speed and the address DHCP gave.

```cpp
#include <Network.h>

void setup() {
  Serial.begin(115200);
  if (!ETH.begin()) {                  // starts it; does not wait
    Serial.println("the crystal does not run, or the PHY does not answer");
    return;
  }
  while (!ETH.hasIP()) delay(100);     // wait for DHCP
  Serial.println(ETH.localIP());
}

void loop() {}
```

- The PHY is inside the chip, so unlike on ESP32 no PHY type or pins go to `ETH.begin()`.
- For a fixed address call `ETH.config(ip, gateway, mask, dns)` before `begin()`.
- On your own board a pulse transformer has to go between the chip and the RJ45; a jack with the transformer inside is the easy way.

### USB (NCM)

Upload [UsbNcmNetwork](../../libraries/Network/examples/UsbNcmNetwork/README.md) and connect the board's USB to the PC. The PC gets one more network adapter, and `http://192.168.7.1/` opens in a browser.

The board hands out an address and nothing else, so the PC's route to the internet stays as it is.

## 2. A web server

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

- Requests are handled one at a time inside `loop()`, so do not block it for long ([How to structure a sketch](sketch-guide.md)).
- Add `MDNS.begin("sensor")` and the page opens at `http://sensor.local/` ([MdnsWebServer](../../libraries/Network/examples/MdnsWebServer/README.md)).
- More is in [WebServer](../../libraries/WebServer/README.md).

## 3. Fetching over HTTP / HTTPS

```cpp
#include <HTTPClient.h>

HTTPClient http;
http.begin("http://example.com/");
int code = http.GET();                 // 200 and so on; negative when the transfer failed
if (code == HTTP_CODE_OK) Serial.println(http.getString());
http.end();
```

For HTTPS, hand it a `NetworkClientSecure`.

```cpp
#include <NetworkClientSecure.h>

NetworkClientSecure tls;
configTime(0, 0, "pool.ntp.org");      // set the clock first, so the certificate's dates can be checked
tls.setCACert(rootCaPem);              // the root certificate of the server (PEM)
http.begin(tls, "https://example.com/");
```

- `setInsecure()` does not check who answers. Use it for trials only.
- Connecting takes a few seconds of computation. On V307 / V317 choose an entry with 96 KB of RAM or more in Flash / RAM Split; with less, `connect()` fails.
- More is in [HTTPClient](../../libraries/HTTPClient/README.md) and [NetworkClientSecure](../../libraries/NetworkClientSecure/README.md).

Common MQTT and HTTP libraries work too when you give them a `NetworkClient` or a `NetworkClientSecure` ([Common libraries](../../libraries/Network/README.md#common-libraries)).

## 4. Setting the clock

```cpp
configTzTime("JST-9", "pool.ntp.org");
struct tm now;
if (getLocalTime(&now)) Serial.println(asctime(&now));
```

What to do with the clock once it is set is in [Sleep and time](low-power-and-time.md).

## 5. Uploading over the network

| How | Library | Good for |
|---|---|---|
| Send from the Arduino IDE or `ch32rv` | [ArduinoOTA](../../libraries/ArduinoOTA/README.md) | Development. Boards on the same LAN appear in the IDE's port list |
| The board fetches from a server | [HTTPUpdate](../../libraries/HTTPUpdate/README.md) | Updating products in the field |
| Receive it your own way | [Update](../../libraries/Update/README.md) | Other routes such as a UART |

Decide three things first.

1. **Size.** By default the new sketch is received into the free flash after the running one, so keep the sketch smaller than half the flash.
2. **A power cut in the middle.** If power goes while the sketches are being swapped, the sketch is left half written. For a board you cannot reach, turn on Tools > **Remote Update**: a small loader picks the swap up where it stopped, and a new sketch that does not work can go back to the previous one. It divides the flash in three, so the largest sketch gets smaller; the menu entry shows the limit.
3. **Protection.** Use `setPassword()` with ArduinoOTA and HTTPS with HTTPUpdate. Without them anyone on the same LAN can replace the sketch.

Do not send a `.bin` built for a different chip. It is received, but does not run.

## When it does not work

| What you see | What to check |
|---|---|
| The build says "`ETH` runs only at HCLK 60 or 120 MHz" | On V203RB / V208 choose a CPU Clock entry marked "Ethernet" |
| The build does not know `ETH` | That part has no Ethernet |
| `ETH.begin()` returns false | Does the board have its crystal? On V307 / V317 with one other than 8 MHz, call `ETH.setHseFrequency(hz)` first |
| The link does not come up | The cable, the transformer, the port at the other end |
| No address | Is there a DHCP server? If not, use `ETH.config()` |
| Slow, or it drops | Does `loop()` block for long? The network runs after `loop()` and inside `delay()` |
| Only HTTPS fails | The value of `tls.lastError()`; too little RAM, the clock, the certificate; connecting by host name and not by IP address |
| Not enough RAM or flash at build time | Flash / RAM Split, [Finding what uses flash](flash-size.md) |

The details, the limits and the sizes are in [Network](../../libraries/Network/README.md).
