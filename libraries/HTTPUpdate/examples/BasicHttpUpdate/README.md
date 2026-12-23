# BasicHttpUpdate

[日本語](README.ja.md)

An Ethernet board asks an HTTP server on the PC whether there is a newer sketch, and fetches and installs it when there is ([HTTPUpdate](../../README.md)). It asks once at start and then every minute.

## What you need and the wiring

- A board with an Ethernet MAC (V208, V307 / V317, V407 / V467, H415 to H417), its RJ45 on a LAN with DHCP, and a PC on the same LAN.
- The serial monitor is `Serial` at 115200 baud.

## Operation and what to expect

1. Set the sketch's `UPDATE_URL` to the PC's IP and upload it with `VERSION` left at `"1"`.
2. Change `VERSION` to `"2"`, build, and put the `.bin` (Arduino's "Export Compiled Binary") as sketch.bin in the folder of this example's server.py. Write `2` into version.txt in the same folder.
3. Run `python3 server.py` (port 8000).

The board changes over the next time it asks (a minute at most, or a reset).

```text
version 1 at 192.168.1.81
256 / 57272
...
57272 / 57272
version 2 at 192.168.1.81
no update
```

After the change the versions are the same, so it prints `no update`. With the server stopped it prints `update failed (-1): HTTP error: connection refused`, and for a file that is no sketch `update failed (8): Update error: Wrong Magic Byte`; this sketch keeps running.

## API and flow

| API | Use in this example |
|---|---|
| `httpUpdate.update(client, url, version)` | GETs, takes, checks, installs and restarts. The version goes in `If-None-Match`. |
| `HTTP_UPDATE_NO_UPDATES` | The server answered 304 (server.py does for the version in version.txt). |
| `httpUpdate.getLastError()` / `getLastErrorString()` | Why it failed. |
| `httpUpdate.onProgress()` | Prints how much has arrived. |

Put the `.bin` built for this board's chip on the server. An image for another chip is not recognized as such: it goes in and the board does not start. The link is neither encrypted nor authenticated; where others can reach it, use HTTPS (NetworkClientSecure).
