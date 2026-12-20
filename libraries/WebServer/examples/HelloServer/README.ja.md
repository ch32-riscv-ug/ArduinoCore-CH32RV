# HelloServer

[English](README.md)

[WebServer](../../README.ja.md) の小さな例です。ページ、クエリの引数、パスの引数（`UriBraces`）、POST の本文、404 のページに答えます。

## 操作

起動すると `Open http://<アドレス>/` と出ます。ブラウザーか curl で開きます。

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

## API と改造時の注意

- 道は `on()` で登録し、`loop()` で `handleClient()` を呼び続けます。要求は 1 度に 1 つで、道の関数の中で時間をかけると、その間ほかの要求は待たされます。
- `arg()` はクエリとフォームの本文を同じように読みます。`arg("plain")` は届いたままの本文で、上限は `WEBSERVER_MAX_BODY_BYTES`（4096 バイト）です。
- 長いページは `setContentLength(CONTENT_LENGTH_UNKNOWN)` と `sendContent()` で分けて送れます（[WebServer の README](../../README.ja.md)）。

## 実行前の準備

Ethernet の MAC を持つボードを選び（V208、V307 / V317、V407 / V467、H415〜H417）、RJ45 を DHCP サーバーのあるネットワークにつなぎます。ログはハードウェア `Serial` の 115200 baud・8N1 です。アダプタ RX をボード TX、アダプタ TX をボード RX へ接続し、GND を共通にします。

[ビルド規則](../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../docs/guide/upload-routes.ja.md)も参照してください。
