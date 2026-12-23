# CaptivePortal

[日本語](README.ja.md)

A board a PC plugs straight into. It hands out addresses (the DHCP server), answers every DNS name with its own address ([DNSServer](../../README.md)) and serves one page (WebServer). Whatever `http://` name the PC opens, it gets the board's page.

## What you need and the wiring

- A board with an Ethernet MAC (V208, V307 / V317, V407 / V467, H415 to H417), its RJ45 straight to the PC (not on a LAN with a DHCP server: this board hands out addresses too, and they would mix).
- That port of the PC set to get its address automatically (DHCP).
- The serial monitor is `Serial` at 115200 baud.

## Operation and what to expect

1. Upload and plug the PC in. The PC gets an address from 192.168.4.2 on, and the DNS server 192.168.4.1.
2. Open any name in the PC's browser, such as `http://anything.example/some/path`.

```text
Plug a PC in and open any http:// name; this board is 192.168.4.1
```

The browser shows `You asked for anything.example/some/path` and the seconds since start. `https://` names do not open (no certificate matches). A PC that reaches the internet through another port may use that port's DNS; to check, `nslookup anything.example 192.168.4.1` returns 192.168.4.1.

## API and flow

| API | Use in this example |
|---|---|
| `ETH.config()` / `ETH.dhcpServer(true)` / `ETH.dhcpDns()` | A static address, handing out addresses, naming itself as the DNS server. |
| `dns.start(53, "*", address)` | Answers every name with `address`. Nothing to call in `loop()`. |
| `server.onNotFound()` | The same page for every path. `hostHeader()` is the name that was opened. |

For one name only, `dns.start(53, "board.lan", address)`: it answers that name (and `www.board.lan`) and says "no such name" for the others.
