# EthernetDhcp

[日本語](README.ja.md)

How the Ethernet address is chosen: DHCP at start, a fixed address when no answer comes in time, and switching between the two from Serial while running. The DHCP server is told the host name `ch32rv-dhcp`. For the link and the address alone, see [EthernetStatus](../EthernetStatus/README.md).

## Operation

Send commands from the serial monitor with a newline at the end:

| Command | What it does |
|---|---|
| `dhcp` | DHCP (gives the address up and asks again) |
| `fixed` | The fixed address (`FIXED_IP` and the rest) |
| `show` | Prints the link and the current address |

```text
Host name ch32rv-dhcp
Mode: DHCP (type dhcp, fixed or show)
Link up
DHCP 192.168.1.82/24  gateway 192.168.1.1  DNS 192.168.1.1
fixed
Mode: fixed
Fixed 192.168.1.200/24  gateway 192.168.1.1  DNS 192.168.1.1
dhcp
Mode: DHCP
Address lost
DHCP 192.168.1.82/24  gateway 192.168.1.1  DNS 192.168.1.1
```

- When the DHCP server has not answered in 10 s (`DHCP_WAIT_MS`), it prints `No DHCP answer: falling back to the fixed address` and takes the fixed address; `dhcp` tries DHCP again.
- Unplugging the cable prints `Link down`. Under DHCP the address goes (`Address lost`) and is asked for again when the cable is back; a fixed address stays as it was.

## API and adaptation

- `ETH.config(ip, gateway, mask, dns)` makes the address fixed, `ETH.config()` (all zero) DHCP. Either works before or after `begin()`; after it, the running interface changes its address at once.
- Choose a free `FIXED_IP` outside the range your DHCP server hands out. An address another device has disturbs both.
- Call `ETH.setHostname()` before `begin()`. The name goes in DHCP option 12, and many routers list it among the connected devices.

## Before running

Select a board with an Ethernet MAC (V208, V307 / V317, V407 / V467, H415-H417) and connect its RJ45 to your network. The serial is hardware `Serial` at 115200 baud, 8N1: connect adapter RX to board TX, adapter TX to board RX, and common GND.

See [build rules](../../../../docs/dev/examples-build-rules.md) and [upload routes](../../../../docs/guide/upload-routes.md).
