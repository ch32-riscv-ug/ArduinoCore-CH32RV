# WebServer

[English](README.md)

Network ライブラリの `NetworkServer` の上の、小さな HTTP/1.1 サーバーです。API は ESP32 の Arduino コアの `WebServer` に合わせています。コードはこのコアのために書いたもので、ESP32 のものは含みません。

## 対象

Network ライブラリが動くボード（Ethernet の MAC を持つ系列、USB の NCM）すべてです。例は [HelloServer](examples/HelloServer/README.ja.md) です。

## 使い方

```cpp
#include <Network.h>
#include <WebServer.h>

WebServer server(80);

void setup() {
  // ETH などでつないだあと
  server.on("/", [] { server.send(200, "text/plain", "hello"); });
  server.on(UriBraces("/users/{}"), HTTP_GET, [] { server.send(200, "text/plain", server.pathArg(0)); });
  server.onNotFound([] { server.send(404, "text/plain", "not found"); });
  server.begin();
}

void loop() {
  server.handleClient();
}
```

- 道の登録: `on(uri, fn)`、`on(uri, method, fn)`、`onNotFound(fn)`。`fn` は関数か、小さくキャプチャするラムダです（[CH32RVCallback](../../docs/reference/public-api.ja.md)）。道は完全一致か、`UriBraces` の `{}` です（`{}` の中身は `pathArg(i)`）。`HTTP_GET` の道は HEAD にも答えます（本文は送りません）。
- 要求を読む: `uri()`、`method()`、`arg(name)` / `arg(i)` / `argName(i)` / `args()` / `hasArg()`。クエリとフォーム（`application/x-www-form-urlencoded`）の本文を同じように読めます。`arg("plain")` は届いたままの本文です。ヘッダーは、`collectHeaders(keys, n)` で名前を挙げたものを `header()` で読めます。`hostHeader()` は Host です。
- 答える: `send(code, type, content)`（`String`、文字列、バイト列と長さ）、`sendHeader()`、`enableCORS()`。長さが先に分からない答えは、`setContentLength(CONTENT_LENGTH_UNKNOWN)` と `send(code, type, "")` の後に `sendContent()` を重ねます（chunked で送り、道の関数から戻ると終わりの印を送ります）。`streamFile(file, type)` は FS ライブラリの `File` を送ります。
- 認証: `authenticate(user, password)` が Basic の照合、`requestAuthentication()` が 401 の答えです。
- 道の関数が何も答えなかったときは 500 を返します。

## 動きの決まり

- 要求は 1 度に 1 つで、`loop()` の `handleClient()` の中で処理します。答えのたびに接続を閉じます（`Connection: close`）。
- 受け付けたまま何も送らない接続は、`HTTP_MAX_DATA_WAIT`（5000 ms）で切ります。その間に来た接続は待たされ、切った後に処理します。
- 上限: ヘッダーは `WEBSERVER_MAX_HEADER_BYTES`（2048 バイト）、本文は `WEBSERVER_MAX_BODY_BYTES`（4096 バイト）までです。超えると 431 / 413 を返します。読めない要求行には 400 を返します。どれも `build_opt.h` の `-D`（例: `-DWEBSERVER_MAX_BODY_BYTES=16384`）で変えられます。

## ESP32 と違うところ

- 同時に扱う要求は 1 つで、接続を残しません（keep-alive なし）。
- ファイルのアップロード（multipart）、`serveStatic()`、Digest 認証、`HTTPUpload` はありません。`requestAuthentication()` はいつも Basic を求めます。
- 要求の大きさに上限があります（上の「上限」）。

## 大きさ

ライブラリを使わずに、同じように答えるサーバーを手で書いた場合との差です（3 つの道。ほかの部分は同じスケッチ）。

| | V307 | V208 | H417 |
|---|---|---|---|
| Flash | +7.0 KB | +6.9 KB | +9.2 KB |
| 静的な RAM | +136 B | +136 B | +152 B |

要求ごとに、引数・ヘッダー・本文をヒープに持ちます（本文は上限まで）。
