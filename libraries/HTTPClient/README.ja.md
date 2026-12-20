# HTTPClient

[English](README.md)

Network ライブラリの `NetworkClient` の上の HTTP/1.1 クライアントです。API は ESP32 の Arduino コアの `HTTPClient` に合わせています。コードはこのコアのために書いたもので、ESP32 のものは含みません。

## 対象

Network ライブラリが動くボード（Ethernet の MAC を持つ系列、USB の NCM）すべてです。例は [BasicHttpClient](examples/BasicHttpClient/README.ja.md) です。

## 使い方

```cpp
#include <Network.h>
#include <HTTPClient.h>

HTTPClient http;
if (http.begin("http://example.com/")) {
  int code = http.GET();            // 負の値は誤り（HTTPC_ERROR_...）
  if (code == HTTP_CODE_OK) {
    Serial.println(http.getString());
  }
  http.end();
}
```

- 要求: `GET()`、`POST()` / `PUT()` / `PATCH()`（`String` か、バイト列と長さ）、`sendRequest(type, ...)`（`"DELETE"`、`"HEAD"` などのほか、`Stream*` から本文を送る形もあります）。戻り値は状態コードです。答えが得られなかったときは負の誤り（`HTTPC_ERROR_CONNECTION_REFUSED` など）で、`HTTPClient::errorToString()` で文にできます。
- 本文の受け取り: `getString()` は本文を全部 RAM に持ちます。大きい本文は `writeToStream(Stream*)` で流してください（chunked は解いて渡します）。`getStream()` は届いたままの接続です（chunked は解きません）。`getSize()` は Content-Length で、無いときは -1 です。
- ヘッダー: `addHeader(name, value)` で要求に足します。答えのヘッダーは、`collectHeaders(keys, n)` で名前を挙げたものだけを `header()` / `hasHeader()` で読めます。
- 認証: `setAuthorization(user, password)`（Basic）。URL の `user:password@host` も使えます。`setAuthorizationType("Bearer")` と `setAuthorization(token)` で、Basic 以外の方式にもできます。
- リダイレクト: 既定ではたどりません。`setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS)` で GET / HEAD の 301 / 302 / 307 / 308 を、`HTTPC_FORCE_FOLLOW_REDIRECTS` で Location の付いた 3xx すべてをたどります（303 と、GET 以外の 301 / 302 は本文なしの GET で続けます）。上限は `setRedirectLimit()`（既定 10）です。
- 接続の再利用: 既定では、サーバーが許せば `end()` の後も接続を残し、同じホストへの次の要求で使います。`setReuse(false)` で毎回閉じます。
- 時間: `setConnectTimeout(ms)`、`setTimeout(ms)`（読むときの待ち。既定 5000 ms）。

## HTTPS

`NetworkClientSecure` を渡す `begin(client, url)` で、同じ呼び出しのまま HTTPS になります（[NetworkClientSecure](../NetworkClientSecure/README.ja.md) が動く系列だけ）。

```cpp
NetworkClientSecure tls;
tls.setCACert(rootCaPem);
HTTPClient http;
http.begin(tls, "https://example.com/");
```

- 証明書はホスト名と照らし合わせます。URL には IP アドレスでなくホスト名を書いてください。
- 渡したクライアントはスケッチのものです。`HTTPClient` を使っている間は残しておいてください。`HTTPClient` のデストラクタは、渡されたクライアントには触りません。

## ESP32 と違うところ

- `begin(url)` は `http://` だけです。`https://` は false を返します（`NetworkClientSecure` を渡す形を使います）。`begin(url, CAcert)` のように、証明書を文字列で渡す形はありません。
- 答えの状態行とヘッダーは、1 行 1024 バイトまでです。超えると `HTTPC_ERROR_TOO_LESS_RAM` になります。

## 大きさ

ライブラリを使わずに同じ GET を手で書いた場合との差です（ほかの部分は同じスケッチ）。

| | V307 | V208 | H417 |
|---|---|---|---|
| Flash | +4.5 KB | +4.5 KB | +6.5 KB |
| 静的な RAM | 0 | 0 | 0 |

要求ごとに、ヘッダーの文字列と本文（`getString()` のとき）をヒープに持ちます。
