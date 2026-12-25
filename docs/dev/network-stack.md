# Design of the IP stack

[日本語](network-stack.ja.md)

The scope, construction and measurements of the Network library (IPv4 on lwIP) and NetworkClientSecure (TLS). Usage is
in the [Network README](../../libraries/Network/README.md).

## Scope

| Series | IP stack | Link |
|---|---|---|
| CH32V208 | Covered (the design's lower bound: 128 KB / 64 KB) | 10M MAC + internal PHY |
| CH32V307 / V317 | Covered | Internal MAC (internal 10M PHY; external PHY for 100M / 1G) |
| CH32V407 / V467 | Covered | Internal MAC + PHY |
| CH32H415-H417 | Covered | GMAC + internal 10/100 PHY |
| CH32X035 and other series without a MAC | Covered (USB NCM only) | A small configuration for `NetworkUsbNcm` (`NETWORK_LWIP_TINY`). Fits 64 KB / 20 KB chips |

- The target is the series with an Ethernet MAC. On those series, USB NCM (for a settings page from a PC, for example)
  runs on the same stack.
- Series without a MAC (X035 and others) can use IP over USB NCM. lwIP uses a small configuration (`NETWORK_LWIP_TINY`:
  TCP MSS 536, 4 receive pbufs of 592 bytes, a 1.6 KB transmit heap, 3 TCP connections with 2 listening, 4 UDP). The
  UsbNcmNetwork example (DHCP server and HTTP) is about 58 KB / 62 KB flash and 14.6 KB / 20 KB RAM on X035, so little is
  left for the application. usb-peer-net's test_usb_peer_net_ip (ARP, ping and UDP echo from a Pico peer) passes on V205,
  X315 and H417, and passed once on X035 (alongside the test sketch's 8 KB send/receive blocks it does not fit a 20 KB
  chip, so it is not in the regular tests).

## Target levels

| Level | Contents | Status |
|---|---|---|
| 2 | IPv4 with one NIC. Static addresses, DHCP client and server, UDP, TCP client and server, DNS | Built |
| 3 | mDNS, time sync (SNTP), HTTP server, MQTT / HTTP clients | Built (as libraries and examples) |
| 4 | IPv6 | Decided after level 2, by size |
| 5 | TLS | Check feasibility (needed for a sensor node to connect straight to the cloud) |
| 6-8 | Several NICs with route priorities, forwarding and NAPT, WireGuard | Only check feasibility; give up if not |

Level 1 (raw link frames) already exists in USB NCM.

## Approach

**Build the whole set with lwIP first, then measure and trim.** With the target limited to series with a MAC, lwIP's size
(about 30 KB flash and 7-20 KB RAM at level 2, depending on configuration) is not a problem.

- **lwIP 2.2.x with NO_SYS=1 (no OS) and the raw API.** Cooperative execution: timers and receiving run outside `loop()`
  (inside `yield()` / `delay()`), and callbacks are called outside interrupts.
- **Vendoring:** only the needed files from an upstream release are kept as a pinned copy in
  `libraries/Network/src/lwip/`. The version and each file's hash are recorded in `vendor/lwip.lock.toml`, and
  `tools/vendor/vendor_lwip.py` takes them in and checks them ([Policy for third-party sources](vendor-policy.md)).
- **Configuration (`lwipopts.h`):** lwIP's configuration is fixed at build time. Sketch defines are not used; the series
  macro (`CH32RV_SERIES_*`) picks a fixed configuration sized for the RAM.
- **The API follows the Network library of ESP32's Arduino core 3.x:** `Network`, `NetworkInterface`, `NetworkClient`,
  `NetworkServer`, `NetworkUDP`. ESP32 sketches run as they are or with small changes. EspUsbDevice's `ipConfig()` /
  `dhcpServer()` / `dhcpClient()` / `beginNetwork()` / `localIP()` are built on top of this too.
  - No code is copied from the ESP32 implementation (which includes LGPL parts). Only names and behaviour match.
- **The boundary with NIC drivers:** a driver has only "send one frame", "hand over a received frame" and "report link
  up/down". The Ethernet MAC, USB NCM (device) and a PC tap for testing all connect through the same interface.
- **Testing:** so work can go on without equipment, the library also builds on a PC. DHCP, DNS, TCP, UDP, packet loss
  and reordering are tested against a tap in a Linux user namespace (no root needed).

## Care points with lwIP's raw API

Found in the trial implementation.

- `tcp_write()` and `tcp_close()` fail with `ERR_MEM` when memory is short. A connection with no data in flight gets no
  `sent` callback, so waiting there for the retry hangs. Retry in the `tcp_poll()` callback.
- If the application holds on to received pbufs, the receive pool runs out, ACKs from the peer can no longer be received,
  and everything stops. The Client layer copies received data into its own buffer and returns the pbuf at once.

## What is built

1. Vendoring lwIP (lock, vendoring tool, check tests).
2. The base of the Network library: the mechanism that runs lwIP, `NetworkInterface` (static addresses, DHCP client),
   the driver boundary.
3. `NetworkUDP`, `NetworkClient`, `NetworkServer`, `Network.hostByName()`.
4. A DHCP server (our own; TinyUSB's dhserver is not used).
5. Tests on a PC tap (`tests/unit/network`).
6. Per-series `lwipopts.h` (on V208 the network part is about 44 KB flash and 22 KB static RAM).
7. USB NCM (device): `CH32RVUsbDeviceNet` has the same calls as EspUsbDevice, backed by the Network library's
   `NetworkUsbNcm`. usb-peer-net sends frames both ways on V203RB, V205, V407, L103, X035, X315 and H417; its
   test_usb_peer_net_ip checks ARP, ping and UDP on V205, X315 and H417.
8. Ethernet MAC drivers. H417 ("Ethernet (H417)" below), V307, V407, V208 and V203RB pass on hardware. V467 and V317 are
   build-only ("Other series" below).
9. Level 3: mDNS and SNTP (lwIP's apps; tested on a PC).
   - For HTTP, [HTTPClient](../../libraries/HTTPClient/README.md) and [WebServer](../../libraries/WebServer/README.md)
     with ESP32's API are bundled (written for this core, holding none of ESP32's code). The PC tap test is
     `tests/unit/network/test_http_host.py`; on hardware, case `eth-http` (tests/instrumented/eth/test_eth_http.py:
     over Ethernet, a GET's CRC, chunked, POST, and the server's routes, 404 and an idle connection).
   - Updating over HTTP is [HTTPUpdate](../../libraries/HTTPUpdate/README.md) (it joins HTTPClient and Update), and name
     lookup for a board that hands out addresses itself is [DNSServer](../../libraries/DNSServer/README.md) (both with
     ESP32's API, written for this core). DNSServer's PC tap test is `tests/unit/network/test_dns_host.py`. On
     hardware HTTPUpdate runs as cases `eth-update` and `eth-update-loader` (tests/instrumented/eth/test_eth_update.py:
     the refusals, a pending image across a reset, an update, and with Tools > Remote Update the rollback, the trial
     and its confirmation).
   - Uploading from the IDE over the network is [ArduinoOTA](../../libraries/ArduinoOTA/README.md) (arduino-esp32's
     names, this core's own UDP protocol, spoken by ch32rv). Its hardware cases are `eth-ota` and `eth-ota-loader`
     (tests/instrumented/eth/test_eth_ota.py: `ch32rv ota list`, a wrong password, `ch32rv ota flash`, arduino-cli's
     upload, and with a ch32rv that reads the sketch's state the same image skipped, an image over the capacity and,
     with Tools > Remote Update, an image that never starts).
   - MQTT is not bundled; users use an external library.
   - The following libraries were confirmed on a PC to work unmodified on `NetworkClient` / `NetworkClientSecure` /
     `NetworkServer`.

     | Library | Role | What was confirmed |
     |---|---|---|
     | PubSubClient 2.8 (MIT) | MQTT | Subscribe and publish round trip. Plain and TLS |
     | ArduinoMqttClient 0.1.8 (LGPL-2.1) | MQTT | Same |
     | ArduinoHttpClient 0.6.2 (Apache-2.0) | HTTP client | GET. HTTP and HTTPS |
     | aWOT 3.5.0 (MIT) | HTTP server | GET and POST |

     - The peers are a minimal MQTT broker written in Python and an HTTP(S) server.
     - The tests ran in a scratch area and are not in the repository, so as not to depend on external libraries.
     - Hardware: case `eth-libs` (tests/instrumented/eth/test_eth_libs.py) checks the PubSubClient and ArduinoMqttClient
       subscribe/publish round trip, ArduinoHttpClient's GET (200 KiB) and POST, and aWOT's GET and POST over Ethernet on
       V407 and V208. The library versions are pinned in run_hardware.py's `CASE_LIBRARIES` and installed only for the
       test (the repository does not depend on them). The TLS combinations remain PC tests.
   - TLS connects by host name, not IP address, to match the certificate's name, as on ESP32.
   - `NetworkClient::read()` and `peek()` run the stack once when there is no data. Without that, `Stream`'s waiting reads
     (`readStringUntil()` and the like, used by aWOT) receive nothing until they time out.

## Ethernet (H417)

`ETH` (`NetworkEthernet.h`, included by `#include <Network.h>`). As with ESP32's `ETH`, `ETH.begin()` starts DHCP.
`#include <ETH.h>` works too; the PHY is inside the chip, so `begin()` takes no PHY arguments.

- **Inside:** the internal MAC and 10/100 PHY. No interrupts: `poll()` (inside the network processing) looks at the
  receive descriptors, and the PHY is checked every 20 ms. 8 receive and 4 transmit descriptors (1536 B), about 18 KB RAM.
- **Clock:** HSE (25 MHz) → ETH PLL (bit 26 of RCC CTLR) → MAC clock. The core's `SystemInit()` runs again after a
  debugger changes the clock and turns off HSE and the ETH PLL (CTLR `&= 0x6aa6ffff`). `poll()` notices and turns them
  back on (`clockRestarts()` gives the count). A test through DMSeq's console triggers it once every time.
- **PHY:** three workarounds from the EVT (`eth_driver_100M.c`): switching P/N polarity when the link does not come up,
  a reset when a 100M link carries no traffic, and a reset after ESD. The PHY tuning write when the link comes up
  (0x4002A00C) also follows the EVT.
- **Checksums:** the MAC adds and checks IPv4, TCP, UDP and ICMP checksums (`LWIP_CHECKSUM_CTRL_PER_NETIF` stops lwIP's
  calculation for this interface only). Receiving went from 17.6 to 19.9 Mbit/s; sending unchanged.
- **MAC address:** a locally administered address made from the chip's unique ID (first byte 0x06), separate from USB
  NCM's. `setMacAddress()` changes it. The EVT uses ESIG's 6 bytes as they are, which takes the form of a global MAC and
  can collide with other vendors' OUIs.
- **Address filtering:** own MAC, broadcast, all multicast (for mDNS).
- **Covered:** H417 (ETH is on QEU6, MEU6 and WEU6). Other series below.

### Other series (ported from the EVT)

Ported from each series' EVT NetLib. Series with the same Synopsys MAC as H417 use `NetworkEthernet.cpp`; V208 / V203RB,
with a different MAC, use `NetworkEthernet10m.cpp`.

| Series | PHY | Clock | Workarounds (as in the EVT) | Notes |
|---|---|---|---|---|
| V407 / V467 | Internal 10/100 (same as H417) | HSE 25 MHz → ETH PLL (bits 22/23 of CTLR); the MAC clock is bit 14 of 0x40021014 | None (not in V407's EVT) | The core's HCLK is 20 MHz. MDC is /16. Whether DMA keeps up at 100M is not checked |
| V307 | Internal 10BASE-T | HSE → PLL3 at exactly 60 MHz (PREDIV2 and PLL3MUL computed from HSE), bit 2 of EXTEN | T/R and P/N switching, reset after 5 s, stop the PHY clock for 500 ms when the link drops, invert polarity on CRC errors after link | After its receive FIFO overflows, this MAC keeps writing each receive status one frame off (a frame gets the length of the one before, and the IP stack drops it). `poll()` sees the overflow in DMAMFBOCR and resets the MAC (the PHY and the link stay up; `receiveOverflows()` gives the count). HTTPS works for a light sketch with Flash / RAM Split 192 KB + 128 KB (ECDSA 2.58 s, RSA 1.70 s). The eth test sketch runs out of RAM with both 224k_96k and 192k_128k, and `connect()` fails for lack of memory (the test records it and skips) |
| V317 | Internal 10/100 (internal RMII) | HSE → PLL3 at 100 MHz, RMII pins (PD8, PE8-PE15) and AFIO's RMII selection | P/N (bit 12 of 0x10, bit 5 of 0x16), a sequence that speeds up link, checking the 100M link | RAM as V307 |
| V208 / V203RB | Internal 10BASE-T (a different MAC) | HCLK at 1/1 or 1/2 to make 60 MHz (ETHPRE of CFGR0) | T/R and P/N switching, 500 ms when the link drops, invert polarity on CRC errors | **Works only with HCLK at 60 / 120 MHz. Choose `120MHz` or `60MHz (Ethernet, no USB)` for CPU Clock** (APB2 is 1/2 at 120 MHz) (calling `ETH.begin()` at another clock is a build error; at 60 MHz USB's 48 MHz cannot be made). Receiving rotates 4 buffers by interrupt. No checksum offload and no address filtering (everything is received and lwIP discards). No TLS, since there is no random number generator. Design and measurements of V208 / V203RB below the table |

- The HSE frequency can be changed with `ETH.setHseFrequency()` (V307 / V317; default 8 MHz). If 60 / 100 MHz cannot be
  made exactly, `begin()` returns false.
- The test (`--case eth`) works unchanged on every series. On V208 / V203RB it skips the HTTPS stage, and on V307 / V317
  it records and skips when the HTTPS heap is short.
- TLS fits on V307 / V317 with 96 KB of RAM or more in Flash / RAM Split (a connection's heap is about 35 KB). Two settings
  make it so.
  - `MBEDTLS_PSA_ASSUME_EXCLUSIVE_BUFFERS`: the crypto layer makes no copies of a record. With them, decrypting a 16 KB
    record takes as much heap again, and running short can look like a decryption error (-0x7180).
  - NetworkClient holds in the heap only what has arrived.
  - `MBEDTLS_SSL_IN_CONTENT_LEN` stays 16 KB. At 4 KB, offering the extension that shrinks records, it does not connect to
    an OpenSSL TLS 1.3 server.
- NetworkClient does not keep the received pbufs themselves, because connections nobody reads would use up the pool and
  stop the board's whole network (the unread data of 4 connections used up V307's 16).

**V208 / V203RB:**

- As in the EVT, the link is judged only from LINKIF (and, against missed events, changes of the link bit). Taking other
  BSR bits as link loss (bit 5, negotiation complete, rises about 230 ms before link) keeps stopping the PHY clock and
  retrying.
- `begin()` resets the PHY, because the registers keep the old link even after `end()` stops the PHY clock.
  `netifStop()` also clears the link state, and when there is no link after `begin()` again, `linkUp()` is false (every
  series; checked by relink in `tests/unit/network`).
- Clock Source defaults to HSE (32 MHz on V208), since only a crystal meets 10BASE-T's ±100 ppm. The test also passes on
  HSI.
- V208: the eth test passes (DHCP, ICMP, UDP / TCP echo, TCP receive 9.3 Mbit/s and send 8.1 Mbit/s, HTTP 200 KB in
  455 ms). When a PHY reset drops the link, it comes back in 2-3 s. 32 MiB received, 16 MiB sent, 2000 TCP echoes and 5000
  UDP echoes with no errors or losses. The PHY's internal loopback is 10/10 too. Six rounds of `end()` and `begin()` get
  an address back every time (link in 0.7-2.6 s, address about 120 ms later).
- V203RB (CPU Clock 120 MHz): the eth test passes (10M full duplex, TCP receive 9.49 Mbit/s and send 9.12 Mbit/s, HTTP
  200 KB in 184 ms).

### Measured values (evaluation board, 100M full duplex, with a PC on the LAN)

| Item | Value |
|---|---|
| ping (20-300 times) | Average 0.30-0.46 ms |
| TCP 64 B echo (1000 times) | Median 0.26 ms, 99 % 1.0 ms |
| TCP receive / send | 19.6-19.9 / 23.7-27.1 Mbit/s |
| HTTP GET 100 B | 1.5 ms each |
| HTTP GET 1 MB / 200 KB | 2.4 MB/s / 246 ms |
| HTTPS handshake (TLS 1.3) | 1.72-1.80 s with ECDSA P-256, 1.25-1.29 s with RSA-2048, 1.18 s without verification |
| HTTPS 1 MB | 137-154 kB/s |
| Heap added by HTTPS | About 33 KB (37-40 KB with outside sites) |
| Outside sites (through DNS) | Connected to example.com and www.google.com (google's 93 KB at 283 kB/s) |

- Values at V3F 100 MHz. HTTPS speed is set by mbedTLS's computation.
- **Bench caution:** the bench PC is on the same subnet over both wired and Wi-Fi, and answers ARP on both
  (`arp_ignore=0`). When the board's ARP table had the PC at its Wi-Fi MAC, frames from the board to the PC were held at
  the Wi-Fi access point until each beacon (102.4 ms), delaying ping by 100-900 ms. Not a board driver problem. The test
  pins the PC's wired MAC in ARP (`etharp_add_static_entry`; `ETHARP_SUPPORT_STATIC_ENTRIES` is 1 for that).
  `arp_ignore=1` and `arp_announce=2` on the PC make it unnecessary.

### Test

`tests/run_hardware.py --case eth` (`tests/instrumented/eth/test_eth_contract.py`, sketch
`tests/sketch_support/eth/eth.ino`). Checks DHCP, ping, UDP and TCP echo, 4 MB of contents in both directions, the CRC of
an HTTP GET, and HTTPS (verifying ECDSA and RSA with a CA made per test, no verification, and refusal with a different
CA). Speeds are kept as junit properties; only the contents and a 5 Mbit/s floor decide pass/fail.

## TLS (level 5): mbedTLS compared with BearSSL

**Mbed TLS 4.1 is used.** In the comparison below, maintenance and the path to TLS 1.3 weighed more than size and speed.
The implementation is `libraries/NetworkClientSecure` (the same API as ESP32). The candidates were those whose licenses
allow use: mbedTLS (Apache-2.0) and BearSSL (MIT).

**Configuration compared:** a TLS 1.2 client with the same features on both.
- Key exchange and certificates: ECDHE, ECDSA and RSA certificates.
- Ciphers: AES-128/256-GCM, ChaCha20-Poly1305.
- Curves and hashes: P-256 / P-384 / X25519, SHA-256 / 384.
- Other: SNI, X.509 verification.
- The receive buffer is 16 KB, because few servers accept the extension that shrinks it (MFL).

The measuring tools and settings stayed in a scratch directory (not in the repository).

### Size (rv32imac, -Os, gc-sections)

| | Flash | Static RAM | Peak heap during handshake |
|---|---|---|---|
| mbedTLS 3.6.7 | 89.6 KB | 1.3 KB | 25.5-37.1 KB |
| mbedTLS 3.6.7 (fast settings: window 4, fixed-point optimisation) | 95.6 KB | 1.3 KB | +about 2 KB |
| mbedTLS 4.1.1 | 100.6 KB | 2.9 KB | 28.6-38.7 KB |
| mbedTLS 4.1.1 (fast settings) | 106.5 KB | 2.9 KB | +about 2.5 KB |
| BearSSL 0.6 (half duplex, one buffer) | 68.2 KB | 25.3 KB | Not used |
| BearSSL 0.6 (full duplex) | 68.2 KB | 41.7 KB | Not used |

- The heap was measured on a PC against openssl (64-bit, so slightly larger than on hardware). The maximum is for a chain
  root RSA-4096 → intermediate RSA-2048 → server RSA-2048.
- The maximum stack depth was 9-10.5 KB for all (PC values).
- Adding TLS 1.3 made mbedTLS 3.6.7 126 KB. BearSSL does not support TLS 1.3.
- In the adopted 4.1.1, adding 1.3 cost about 15 KB flash. The library includes 1.3 (by default it offers both 1.2 and
  1.3 and the server chooses; `setTlsVersions()` narrows it).
  - `MBEDTLS_X509_RSASSA_PSS_SUPPORT` is enabled. Without it the client does not announce support for RSA-PSS signatures,
    and cannot connect over 1.3 to servers with RSA certificates (it also makes certificates signed with RSA-PSS
    acceptable).
- mbedTLS 4.1's fast P-256 implementation (p256-m) requires disabling every curve other than P-256. P-384 and X25519 are
  needed, so it cannot be used.

### Does it connect (an openssl 3.5 server on a PC, 4 kinds of certificate)

- Tried with 4 kinds: single-level ECDSA P-256 and RSA-2048, and 3-level chains (an ECDSA chain and an RSA chain
  resembling Let's Encrypt). Both connected and verified with all of them.
- A difference appeared when the chain contained the same certificate twice (a server misconfiguration). mbedTLS accepted
  it and BearSSL refused (an issuer name mismatch error). Real servers do have such mistakes now and then.

### Speed (measured on X035 at 48 MHz; expected about 1/3 on V208 / V307 at 144 MHz)

| Operation | mbedTLS default | mbedTLS fast settings | BearSSL |
|---|---|---|---|
| X25519 (generate + shared) | 1.83 s | 1.83 s | 0.43 s |
| P-256 ECDHE (generate + shared) | 2.8 s | 1.7 s | 1.12 s |
| ECDSA P-256 verify | 3.04 s | 1.94 s | 1.20 s |
| ECDSA P-384 verify | 6.91 s | 4.25 s | 6.75 s |
| RSA-2048 verify | 0.35 s | 0.35 s | 0.38 s |
| SHA-256 | 141 KB/s | 141 KB/s | 195 KB/s |
| AES-128-GCM | 29 KB/s | 29 KB/s | 48 KB/s |
| ChaCha20-Poly1305 | Not measured | Not measured | 168 KB/s |

- mbedTLS speeds were measured with 3.6.7. 4.1's elliptic curve code is the same (`drivers/builtin`), so it is taken to
  be the same (4.1 itself was not measured).

**Total public-key computation in a handshake** (computed from the table above; expected at 144 MHz)
- **ECDSA chain** (2 P-384 verifies, 1 P-256 verify, X25519): mbedTLS default 6.2 s, mbedTLS fast settings 4.1 s,
  BearSSL 5.0 s.
- **RSA chain** (1 RSA-4096 verify, 2 RSA-2048 verifies, X25519): mbedTLS about 1.3 s, BearSSL about 0.9 s. RSA-4096 was
  not measured; it was estimated at 4 times RSA-2048.

### Certificate bundles (the equivalent of ESP32's setCACertBundle)

- On ESP32, ESP-IDF's `esp_crt_bundle` hooks into mbedTLS's verification callback. The bundle is just the root
  certificates' names (DN) and public keys, sorted by name (about 56 KB for Mozilla's 144).
- **BearSSL:** the trust anchors (`br_x509_trust_anchor`) are already an array of names and public keys. An array in
  flash can be passed as it is.
- **mbedTLS:** the callback that supplies trusted CAs on the spot (`mbedtls_ssl_conf_ca_cb()`) returns parsed
  certificates. Holding whole certificates takes about 200 KB. To get by with names and public keys only, as ESP-IDF
  does, the signature has to be checked by our own code in the verification callback.

### Maintenance

- **mbedTLS:** an Arm / TrustedFirmware project with long-term support versions.
  - 3.6 is supported until March 2027, 4.1 until March 2029. 4.1 is the one adopted.
  - Security fixes come in several releases a year.
  - Supports TLS 1.3.
- **BearSSL:**
  - A single developer. The official release is still 0.6 (2018).
  - The git mainline has 30 commits since 2019, and a receive-path bug was fixed in April 2026 (in a part unrelated to
    GCM / ChaCha20). Adopting it would mean pinning a mainline commit.
  - Does not support TLS 1.3.

## Open questions

- Whether to adopt level 4 and beyond (after measuring levels 2 and 3).
