# WebServer

[日本語](README.ja.md)

A small HTTP/1.1 server over the Network library's `NetworkServer`, with the API of ESP32's Arduino core `WebServer`. The code is written for this core and holds none of ESP32's.

## Targets

Every board the Network library runs on (the series with an Ethernet MAC, and USB NCM). The example is [HelloServer](examples/HelloServer/README.md).

## Use

```cpp
#include <Network.h>
#include <WebServer.h>

WebServer server(80);

void setup() {
  // after ETH or another interface is up
  server.on("/", [] { server.send(200, "text/plain", "hello"); });
  server.on(UriBraces("/users/{}"), HTTP_GET, [] { server.send(200, "text/plain", server.pathArg(0)); });
  server.onNotFound([] { server.send(404, "text/plain", "not found"); });
  server.begin();
}

void loop() {
  server.handleClient();
}
```

- Routes: `on(uri, fn)`, `on(uri, method, fn)`, `onNotFound(fn)`. `fn` is a function or a lambda with a small capture ([CH32RVCallback](../../docs/reference/public-api.md)). A route is an exact path or a `UriBraces` with `{}` (what they matched: `pathArg(i)`). An `HTTP_GET` route also answers HEAD (without the body).
- The request: `uri()`, `method()`, `arg(name)` / `arg(i)` / `argName(i)` / `args()` / `hasArg()`, which read the query and a form (`application/x-www-form-urlencoded`) body alike; `arg("plain")` is the body as it came. Headers named with `collectHeaders(keys, n)` are read with `header()`; `hostHeader()` is the Host.
- The answer: `send(code, type, content)` (a `String`, a string, or bytes and a length), `sendHeader()`, `enableCORS()`. For an answer whose length is not known first, `setContentLength(CONTENT_LENGTH_UNKNOWN)` and `send(code, type, "")`, then `sendContent()` as often as needed (sent chunked; the end mark goes when the route's function returns). `streamFile(file, type)` sends a `File` of the FS library.
- Authentication: `authenticate(user, password)` checks Basic; `requestAuthentication()` answers 401.
- A route's function that answers nothing gets a 500 sent for it.

## Behaviour

- One request at a time, handled inside `handleClient()` in `loop()`. The connection closes after each answer (`Connection: close`).
- A connection accepted that sends nothing is dropped after `HTTP_MAX_DATA_WAIT` (5000 ms); connections arriving meanwhile wait and are served after.
- Limits: the header up to `WEBSERVER_MAX_HEADER_BYTES` (2048 bytes), the body up to `WEBSERVER_MAX_BODY_BYTES` (4096 bytes); past them the answer is 431 / 413. A request line that cannot be read gets 400. Each can be changed with a `-D` in `build_opt.h` (for example `-DWEBSERVER_MAX_BODY_BYTES=16384`).

## Differences from ESP32

- One request at a time, and no connection is kept (no keep-alive).
- No file upload (multipart), `serveStatic()`, Digest authentication or `HTTPUpload`. `requestAuthentication()` always asks for Basic.
- Requests have the size limits above.

## Size

Against a server written by hand that answers the same way (three routes; the rest of the sketch the same):

| | V307 | V208 | H417 |
|---|---|---|---|
| Flash | +7.0 KB | +6.9 KB | +9.2 KB |
| Static RAM | +136 B | +136 B | +152 B |

Each request keeps its arguments, headers and body (up to the limit) on the heap.
