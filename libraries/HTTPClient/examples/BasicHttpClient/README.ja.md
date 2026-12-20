# BasicHttpClient

[English](README.md)

[HTTPClient](../../README.ja.md) で、30 秒ごとにページを GET し、短い文を POST します。状態コード、Content-Length、本文の大きさを表示します。答えが得られなかったときは、誤りの種類を表示します。

## 操作

既定では `example.com` を GET し、`httpbin.org` に POST します。

```text
Address 192.168.1.88
GET HTTP 200, Content-Length 1256
  body 1256 bytes
POST HTTP 200, Content-Length 312
{ ...httpbin.org が返す JSON... }
```

インターネットにつながない環境では、`GET_URL` と `POST_URL` を手元の PC にします。たとえば `python3 -m http.server 8000` で GET を試せます（POST には 501 が返ります）。存在しない名前やポートでは、`GET failed: connection refused` などと出ます。

## API と改造時の注意

- `begin(url)` は `http://` だけです。HTTPS にするときは、`NetworkClientSecure` を作り、`begin(client, url)` に渡します（[HTTPClient の README](../../README.ja.md)）。
- `getString()` は本文を全部 RAM に持ちます。大きい本文は `writeToStream()` で流してください。
- `setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS)` で、GET のリダイレクトをたどります。

## 実行前の準備

Ethernet の MAC を持つボードを選び（V208、V307 / V317、V407 / V467、H415〜H417）、RJ45 を DHCP サーバーのあるネットワークにつなぎます。ログはハードウェア `Serial` の 115200 baud・8N1 です。アダプタ RX をボード TX、アダプタ TX をボード RX へ接続し、GND を共通にします。

通信の処理は `delay()` の中と各 `loop()` の後で進みます。[ビルド規則](../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../docs/guide/upload-routes.ja.md)も参照してください。
