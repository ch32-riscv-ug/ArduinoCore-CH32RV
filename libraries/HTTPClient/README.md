# HTTPClient

[日本語](README.ja.md)

An HTTP/1.1 client over the Network library's `NetworkClient`, with the API of ESP32's Arduino core `HTTPClient`. The code is written for this core and holds none of ESP32's.

## Targets

Every board the Network library runs on (the series with an Ethernet MAC, and USB NCM). The example is [BasicHttpClient](examples/BasicHttpClient/README.md).

## Use

```cpp
#include <Network.h>
#include <HTTPClient.h>

HTTPClient http;
if (http.begin("http://example.com/")) {
  int code = http.GET();            // negative: an error (HTTPC_ERROR_...)
  if (code == HTTP_CODE_OK) {
    Serial.println(http.getString());
  }
  http.end();
}
```

- Requests: `GET()`, `POST()` / `PUT()` / `PATCH()` (a `String`, or bytes and a length), `sendRequest(type, ...)` (`"DELETE"`, `"HEAD"` and others, also with the body from a `Stream*`). They return the status code, or a negative error when no answer came (`HTTPC_ERROR_CONNECTION_REFUSED` and others); `HTTPClient::errorToString()` gives its text.
- The body: `getString()` keeps all of it in RAM; stream a large one with `writeToStream(Stream*)` (chunks decoded). `getStream()` is the connection as it arrives (chunks not decoded). `getSize()` is the Content-Length, -1 when there is none.
- Headers: `addHeader(name, value)` adds one to the request. Of the response's, only those named with `collectHeaders(keys, n)` are kept for `header()` / `hasHeader()`.
- Authentication: `setAuthorization(user, password)` (Basic), or `user:password@host` in the URL. `setAuthorizationType("Bearer")` with `setAuthorization(token)` for another scheme.
- Redirects: not followed by default. `setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS)` follows 301 / 302 / 307 / 308 of a GET or HEAD; `HTTPC_FORCE_FOLLOW_REDIRECTS` every 3xx with a Location (a 303, and a 301 / 302 of another method, go on as a GET without the body). `setRedirectLimit()` caps them (10).
- Reuse: by default the connection stays open after `end()` when the server allows it, for the next request to the same host. `setReuse(false)` closes it each time.
- Time: `setConnectTimeout(ms)`, `setTimeout(ms)` (the wait while reading, 5000 ms by default).

## HTTPS

`begin(client, url)` with a `NetworkClientSecure` makes the same calls HTTPS (on the series [NetworkClientSecure](../NetworkClientSecure/README.md) runs on).

```cpp
NetworkClientSecure tls;
tls.setCACert(rootCaPem);
HTTPClient http;
http.begin(tls, "https://example.com/");
```

- The certificate is checked against the host name: put a name, not an IP address, in the URL.
- The client handed over is the sketch's: keep it alive while the `HTTPClient` uses it. The `HTTPClient` destructor does not touch it.

## Differences from ESP32

- `begin(url)` takes `http://` only; `https://` returns false (hand over a `NetworkClientSecure`). There is no `begin(url, CAcert)` taking the certificate as a string.
- A status or header line of the response is at most 1024 bytes; a longer one is `HTTPC_ERROR_TOO_LESS_RAM`.

## Size

Against the same GET written by hand without the library (the rest of the sketch the same):

| | V307 | V208 | H417 |
|---|---|---|---|
| Flash | +4.5 KB | +4.5 KB | +6.5 KB |
| Static RAM | 0 | 0 | 0 |

Each request keeps the header text, and the body for `getString()`, on the heap.
