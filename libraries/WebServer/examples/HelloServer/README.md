# HelloServer

[日本語](README.ja.md)

A small [WebServer](../../README.md) example: a page, a query argument, a path argument (`UriBraces`), a POST body and a 404 page.

## Operation

At start it prints `Open http://<address>/`; open it in a browser or with curl:

```text
$ curl http://192.168.1.88/hello?name=CH32
Hello, CH32!
$ curl http://192.168.1.88/square/12
12 squared is 144
$ curl -d 'some text' -H 'Content-Type: text/plain' http://192.168.1.88/echo
some text
$ curl http://192.168.1.88/nothing
Not found: /nothing
```

## API and adaptation

- Routes are registered with `on()`, and `loop()` keeps calling `handleClient()`. One request at a time: while a route's function takes time, other requests wait.
- `arg()` reads the query and a form body alike; `arg("plain")` is the body as it came, up to `WEBSERVER_MAX_BODY_BYTES` (4096 bytes).
- A long page can go in pieces with `setContentLength(CONTENT_LENGTH_UNKNOWN)` and `sendContent()` ([the WebServer README](../../README.md)).

## Before running

Select a board with an Ethernet MAC (V208, V307 / V317, V407 / V467, H415-H417) and connect its RJ45 to a network with a DHCP server. Log output is hardware `Serial` at 115200 baud, 8N1: connect adapter RX to board TX, adapter TX to board RX, and common GND.

See [build rules](../../../../docs/dev/examples-build-rules.md) and [upload routes](../../../../docs/guide/upload-routes.md).
