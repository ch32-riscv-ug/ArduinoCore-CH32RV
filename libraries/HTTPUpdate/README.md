# HTTPUpdate

[日本語](README.ja.md)

Fetches a new sketch from an HTTP server and installs it. The API follows the `HTTPUpdate` of the ESP32 Arduino core. [HTTPClient](../HTTPClient/README.md) fetches the image and [Update](../Update/README.md) takes and checks it. The code is written for this core and contains none of ESP32's.

## Targets

Every board the Network library runs on (the series with an Ethernet MAC, and USB NCM). The example is [BasicHttpUpdate](examples/BasicHttpUpdate/README.md).

## Usage

```cpp
#include <Network.h>
#include <HTTPUpdate.h>

NetworkClient client;
switch (httpUpdate.update(client, "http://192.168.1.10:8000/sketch.bin", "1")) {
case HTTP_UPDATE_NO_UPDATES:   // the server answered 304
  break;
case HTTP_UPDATE_FAILED:
  Serial.println(httpUpdate.getLastErrorString());
  break;
case HTTP_UPDATE_OK:           // not reached by default (it installs and restarts)
  break;
}
```

- `update(client, url, currentVersion)`, `update(client, host, port, uri, currentVersion)`: GETs the image, feeds it to Update, checks it, installs it and restarts.
- `update(http, currentVersion)`: uses an `HTTPClient` the sketch has called `begin()` on, for its own headers and authorization.
- The version: `currentVersion` is sent as `If-None-Match: "<currentVersion>"`. A 304 from the server is `HTTP_UPDATE_NO_UPDATES`. A server that uses the image's version as its ETag answers 304 by itself. An empty string sends nothing.
- The length: Content-Length when the server gives one; without it (chunked, or until the connection closes) what arrives is taken.
- `rebootOnUpdate(false)`: returns `HTTP_UPDATE_OK` without restarting. `Update.restart()` (or `CH32RV.restart()`) then installs the image.
- `setFollowRedirects()`: whether redirects are followed (not by default; the values are HTTPClient's).
- `setLedPin(pin, on)`: lights that pin while the update runs.
- `onStart()` / `onProgress(done, all)` / `onEnd()` / `onError(error)`: progress callbacks.
- The read timeout is 8 seconds. For another, make your own object with `HTTPUpdate(ms)`.

After a failure the sketch keeps running as it was. `getLastError()` is one of these.

| Value | Meaning |
|---|---|
| `HTTP_UE_TOO_LESS_SPACE` (-100) | The image is larger than `Update.capacity()` |
| `HTTP_UE_SERVER_NOT_REPORT_SIZE` (-101) | The length is 0 |
| `HTTP_UE_SERVER_FILE_NOT_FOUND` (-102), `HTTP_UE_SERVER_FORBIDDEN` (-103) | 404, 403 |
| `HTTP_UE_SERVER_WRONG_HTTP_CODE` (-104) | A status other than 200 / 304 / 403 / 404 |
| Other negative values | HTTPClient's `HTTPC_ERROR_...` (no connection, connection lost and so on) |
| Positive values | Update's `UPDATE_ERROR_...` (an image that is no sketch, a write error and so on) |

## Notes

- The largest image is `Update.capacity()` (the flash less the running sketch). Keep a sketch that takes updates under half the flash. With Tools → Remote Update On, the file on the server is the `.bin` of a build with On as it is, and the limit and going back are as [Update](../Update/README.md#remote-update-updates-through-a-loader) says.
- The image is not checked against this board's chip. An image built for another chip is taken too, and the board does not start after it is installed. Put the `.bin` built for this board on the server.
- HTTP is neither encrypted nor authenticated. Where others can reach the board, pass a `NetworkClientSecure` for HTTPS (only on the series [NetworkClientSecure](../NetworkClientSecure/README.md) runs on).
- Losing power during the install (the copy to the start of the flash) leaves a part-written sketch (a probe or the factory bootloader repairs it).

## Differences from ESP32

- The version goes in `If-None-Match`, not `x-ESP32-version`. No `x-ESP32-*` header is sent.
- There is no `updateSpiffs()` / `updateFatfs()` and no `setMD5sum()`.

## Size

The difference from the same steps written by hand on HTTPClient and Update (the rest of the sketch is the same).

| | V307 | V208 | H417 |
|---|---|---|---|
| Flash | +1.4 KB | +1.4 KB | +1.8 KB |
| Static RAM | +64 B | +64 B | +64 B |
