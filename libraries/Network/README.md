# Network

[日本語](README.ja.md)

IPv4 networking on lwIP, with the API of ESP32's Arduino core 3.x Network library (`Network`, `NetworkInterface`, `NetworkClient`, `NetworkServer`, `NetworkUDP`). The design is in [the IP stack design](../../docs/dev/network-stack.md).

`ETH` is an object of type `NetworkEthernet`, `Network` of `NetworkManager` and `MDNS` of `NetworkMdns`, one each, which the library provides (do not make others). The USB host's `usb.networkInterface()` returns a `NetworkUsbHost` (a `NetworkInterface`).

Before `begin()`, `ETH` takes `setMacAddress(mac)` (by default a locally administered address from the chip's unique ID) and, on V307 / V317, `setHseFrequency(hz)` (the crystal PLL3 makes the PHY clock from; 8 MHz by default). `linkSpeed()` (10 / 100, 0 without a link), `fullDuplex()` and the counts since `begin()` - `framesReceived()`, `framesSent()`, `receiveErrors()` (frames the MAC flagged and dropped), `receiveOverflows()` (V307: times the MAC was reset after its receive buffer overflowed), `transmitBusy()` (sends refused with every descriptor in use), `linkChanges()`, `phyResets()` (the EVT workarounds' resets), `clockRestarts()` (the PLL found off after a debugger) - show its state.

## Targets and status

- Ethernet (`ETH`) is for the chips with a MAC and a PHY: CH32V208 (not CBU6), V203RB, V307/V317, V407/V467, H417.
- The built-in 10 Mbit/s PHY of CH32V307 and CH32V208 works directly; a CH32V407 reaches 45 Mbit/s and TLS 1.3 at 200 MHz. On CH32V208 and V203RB choose a CPU Clock marked "Ethernet", 60 or 120 MHz (USB does not work there, and there is no room for TLS).
- USB NCM (`NetworkUsbNcm`, `beginNetwork()` of `CH32RVUsbDeviceNet` ...) works on every series with a USB device. The series without a MAC (X035, L103, V205, X315 ...) get a small profile (`NETWORK_LWIP_TINY`: TCP MSS 536, 4 pbufs, 1.6 KB of transmit heap, 3 TCP connections) that fits a 64 KB / 20 KB part (the UsbNcmNetwork example: about 58 KB of flash, 14.6 KB of RAM).
- Examples: [EthernetStatus](examples/EthernetStatus/README.md), [EthernetDhcp](examples/EthernetDhcp/README.md) (DHCP and a fixed address), [TcpEchoServer](examples/TcpEchoServer/README.md), [UdpEcho](examples/UdpEcho/README.md), [HttpGet](examples/HttpGet/README.md), [MdnsWebServer](examples/MdnsWebServer/README.md), [NetworkTime](examples/NetworkTime/README.md), [UsbNcmNetwork](examples/UsbNcmNetwork/README.md) over USB NCM, and [UsbHostNetwork](examples/UsbHostNetwork/README.md) as the USB host of an NCM / ECM device.

## Usage

`<Network.h>` includes the rest (`NetworkManager.h`, `NetworkInterface.h`, `NetworkClient.h`, `NetworkServer.h`,
`NetworkUdp.h`, `NetworkTime.h`, `NetworkMdns.h`, `NetworkEthernet.h`). `NetworkUsbNcm.h` and `NetworkUsbHost.h` are
included by name where a sketch needs `NetworkUsbNcm` or `NetworkUsbHost`, the types of `networkInterface()` there.
`<ETH.h>` gives a sketch `ETH` too, as on ESP32 (a build error on a chip without Ethernet). The PHY is inside the chip:
`ETH.begin()` takes no PHY type, address or pins.

```cpp
#include <Network.h>
// a driver such as ETH provides the NetworkInterface
NetworkServer server(80);

void setup() {
  ETH.begin();                 // DHCP; for a static address call ETH.config(ip, gw, mask, dns) first
  while (!ETH.hasIP()) delay(100);
  server.begin();
}

void loop() {
  NetworkClient client = server.accept();
  if (client) {
    client.print("HTTP/1.0 200 OK\r\n\r\nhello\r\n");
    client.stop();
  }
}
```

## USB NCM (as with EspUsbDevice)

```cpp
#include <CH32RVUsbDevice.h>
#include <Network.h>

CH32RVUsbDeviceNet usbnet;

void setup() {
  usbnet.dhcpServer(true);   // the PC gets 192.168.7.2 (the board is 192.168.7.1)
  USBDevice.begin();
  usbnet.beginNetwork();
}
```

- The board's end takes `CH32RVUsbDeviceNet::macAddress()` (the PC's end) with the last bit flipped.
- The link is not the board's default route unless `defaultRoute(true)`: it never takes over from Ethernet.
- Frames from the PC pass through a 4 KB queue to lwIP; when it is short of room, USB stops taking blocks and the PC waits - nothing is dropped.

## Time (SNTP) and mDNS

```cpp
configTime(9 * 3600, 0, "pool.ntp.org");   // Japan; configTzTime("JST-9", ...) is the same
struct tm t;
if (getLocalTime(&t)) { /* ... */ }

MDNS.begin("sensor");                       // sensor.local
MDNS.addService("http", "tcp", 80);         // _http._tcp, seen by browsers and Bonjour / Avahi
MDNS.addServiceTxt("http", "tcp", "path", "/");
```

- SNTP sets the core's clock (`settimeofday()`) and resyncs every hour; `time()`, `localtime_r()` and `strftime()` read it.
- mDNS answers on every interface the library has started, including later ones. Up to 4 services, 96 bytes of TXT each. `MDNS.queryHost("name")` looks up `name.local`'s IPv4 address (so does `Network.hostByName("name.local")`, by multicast DNS; no `begin()` needed). Service browsing is `MDNS.queryService("http", "tcp")` (ESP32's; after `begin()`, 3 s by default, up to 4 instances; `hostname(i)` / `IP(i)` / `port(i)` / `txt(i, key)`).
- Size (V208 at 60 MHz): using both adds about 23 KB of flash (lwIP's mDNS 12 KB, SNTP with the time and time-zone code 11 KB). Sketches that do not use them carry neither.

## Common libraries

These work unchanged:

- MQTT: PubSubClient and ArduinoMqttClient, also over TLS when given a `NetworkClientSecure`.
- HTTP client: ArduinoHttpClient, over HTTP and HTTPS.
- HTTP server: aWOT, handed the connections `NetworkServer::accept()` returns.

Over TLS, connect by host name: the certificate is checked against it.

## Behaviour

- lwIP runs without an OS (NO_SYS), after each `loop()` and inside `delay()` (the core's `ch32rv_net_task()`). A `loop()` that blocks for long stalls the network too.
- Calls that wait (`connect()`, `write()`, `Network.hostByName()`) keep the stack running. `available()`, `read()`, `peek()`, `connected()`, `parsePacket()` and `accept()` run it once when they have nothing, so `Stream`'s timed reads (`readStringUntil()`, `readBytes()` ...) keep receiving.
- Not callable from an interrupt.
- `NetworkClient` copies received data into a buffer of its own (the TCP window's size); the window opens as the sketch reads, so a slow reader slows the sender instead of losing data. The buffer comes from the heap when the first data arrives; when there is no room for it for a second, the connection is reset (`connected()` turns false).
- `write()` waits for room in the send buffer and gives up after 10 s without progress, returning what it wrote.
- The DHCP server (`dhcpServer(true, leases)`; `dhcpServerRunning()` says it runs) lends `leases` addresses after the static one, an hour each, the same one again to the same MAC. It offers a router (`dhcpAdvertiseGateway()`) and DNS (`dhcpDns()`) only when told to: a device that does not forward would otherwise take over the peer's default route.
- `NetworkUDP` queues up to four received datagrams and drops the rest; one datagram sent is at most 1472 bytes.
- IPv4 only. 127.0.0.1 and the interface's own address loop back inside the board (a gateway and its client on one chip).

## Size (CH32V208)

For a sketch using DHCP, a TCP server and client, UDP and DNS, the network adds about 44 KB of flash (lwIP about 37 KB, this library about 6 KB) and about 33 KB of static RAM (lwIP's 10 KB transmit heap, 9 KB receive pool, 9 KB of buffers for the MAC ...), plus 2.9 KB per open connection. The V407 and H41x get larger windows and pools (about 60 KB static; 12 TCP connections instead of 6), and so do the V307/V317 with 128 KB of RAM or more in the Flash / RAM Split menu, but with 20 KB of transmit heap to leave an HTTPS handshake its heap (TcpEchoServer: 37 KB of static RAM at 64 KB, 65 KB at 128 KB). The configuration is `src/lwipopts.h`.

## Calling lwIP directly

A library may use lwIP's raw API itself (`tcp_*`, `udp_*`, `pbuf_*`, `sys_timeout()` ...), as an MQTT broker or a VPN does:

- Call `Network.begin()` first (an interface's `begin()` does it too): it starts lwIP and has the core run it after each `loop()` and inside `delay()`.
- Call lwIP only in task context - `setup()`, `loop()`, and lwIP's own callbacks, `sys_timeout()`'s included, which run in that same task. Never from an interrupt: lwIP is built without an OS (NO_SYS) and is not reentrant. On H41x's two cores, only from the core that called `Network.begin()`: `loop1()` on the other core does not call the Network library or lwIP.
- What stays the same is this calling context. lwIP's version and `src/lwipopts.h` (pools, connection counts, per series and RAM) may change with a core release.

## Writing a link driver

Derive from `NetworkInterface`; everything is called in task context, never from an interrupt:

- `transmitFrame(frame, length)` sends one Ethernet frame.
- Received frames go to `frameReceived(frame, length)` - from `poll()`, which the task calls, draining what the interrupt queued.
- `setLinkUp(up)` reports the link.
- `netifStart(mac)` to start, `netifStop()` to stop.

## License

lwIP is BSD-3-Clause (`src/lwip-src/COPYING`); the vendored release and file hashes are in `vendor/lwip.lock.toml`.
