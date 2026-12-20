# BasicHttpClient

[日本語](README.ja.md)

With [HTTPClient](../../README.md), GET a page and POST a short text every 30 s, and print the status, the Content-Length and the body size - or, when no answer came, the kind of error.

## Operation

By default it GETs `example.com` and POSTs to `httpbin.org`:

```text
Address 192.168.1.88
GET HTTP 200, Content-Length 1256
  body 1256 bytes
POST HTTP 200, Content-Length 312
{ ...the JSON httpbin.org returns... }
```

Without the Internet, point `GET_URL` and `POST_URL` at a PC on your network; `python3 -m http.server 8000` serves the GET (a POST gets 501). A name or port with nothing behind it prints `GET failed: connection refused` and the like.

## API and adaptation

- `begin(url)` takes `http://` only. For HTTPS make a `NetworkClientSecure` and hand it to `begin(client, url)` ([the HTTPClient README](../../README.md)).
- `getString()` keeps the whole body in RAM; stream a large one with `writeToStream()`.
- `setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS)` follows a GET's redirects.

## Before running

Select a board with an Ethernet MAC (V208, V307 / V317, V407 / V467, H415-H417) and connect its RJ45 to a network with a DHCP server. Log output is hardware `Serial` at 115200 baud, 8N1: connect adapter RX to board TX, adapter TX to board RX, and common GND.

The network runs inside `delay()` and after each `loop()`. See [build rules](../../../../docs/dev/examples-build-rules.md) and [upload routes](../../../../docs/guide/upload-routes.md).
