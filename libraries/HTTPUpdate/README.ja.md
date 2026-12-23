# HTTPUpdate

[English](README.md)

HTTP サーバーから新しいスケッチを取ってきて入れ替えます。API は ESP32 の Arduino コアの `HTTPUpdate` に合わせています。取ってくるのは [HTTPClient](../HTTPClient/README.ja.md)、受け取って確かめるのは [Update](../Update/README.ja.md) です。コードはこのコアのために書いたもので、ESP32 のものは含みません。

## 対象

Network ライブラリが動くボード（Ethernet の MAC を持つ系列、USB の NCM）すべてです。例は [BasicHttpUpdate](examples/BasicHttpUpdate/README.ja.md) です。

## 使い方

```cpp
#include <Network.h>
#include <HTTPUpdate.h>

NetworkClient client;
switch (httpUpdate.update(client, "http://192.168.1.10:8000/sketch.bin", "1")) {
case HTTP_UPDATE_NO_UPDATES:   // サーバーが 304 を返した
  break;
case HTTP_UPDATE_FAILED:
  Serial.println(httpUpdate.getLastErrorString());
  break;
case HTTP_UPDATE_OK:           // 既定ではここに来ない（入れ替えて再起動する）
  break;
}
```

- `update(client, url, currentVersion)`、`update(client, host, port, uri, currentVersion)`: イメージを GET し、Update に流し込み、確かめてから入れ替えて再起動します。
- `update(http, currentVersion)`: スケッチが `begin()` した `HTTPClient` を使います。ヘッダーや認証を足すときの形です。
- 版の伝え方: `currentVersion` を `If-None-Match: "<currentVersion>"` として送ります。サーバーが 304 を返せば `HTTP_UPDATE_NO_UPDATES` です。イメージの版を ETag にするサーバーなら、そのまま 304 になります。空の文字列なら送りません。
- 長さ: Content-Length があればその大きさで、無いとき（chunked、または接続が閉じるまで）は届いた分を受け取ります。
- `rebootOnUpdate(false)`: 再起動せずに `HTTP_UPDATE_OK` を返します。その後 `Update.restart()`（または `CH32RV.restart()`）で入れ替わります。
- `setFollowRedirects()`: リダイレクトをたどるか（既定はたどらない。値は HTTPClient と同じ）。
- `setLedPin(pin, on)`: 更新の間、その端子を点けます。
- `onStart()` / `onProgress(done, all)` / `onEnd()` / `onError(error)`: 進み具合の通知です。
- 読む待ち時間は 8 秒です。変えるときは `HTTPUpdate(ms)` で自分のオブジェクトを作ります。

失敗したとき、スケッチは元のまま動き続けます。`getLastError()` は次のどれかです。

| 値 | 意味 |
|---|---|
| `HTTP_UE_TOO_LESS_SPACE`（-100） | イメージが `Update.capacity()` より大きい |
| `HTTP_UE_SERVER_NOT_REPORT_SIZE`（-101） | 長さが 0 |
| `HTTP_UE_SERVER_FILE_NOT_FOUND`（-102）、`HTTP_UE_SERVER_FORBIDDEN`（-103） | 404、403 |
| `HTTP_UE_SERVER_WRONG_HTTP_CODE`（-104） | 200 / 304 / 403 / 404 以外の状態コード |
| そのほかの負の値 | HTTPClient の `HTTPC_ERROR_...`（接続できない、途中で切れた など） |
| 正の値 | Update の `UPDATE_ERROR_...`（スケッチでないイメージ、書き込みの誤り など） |

## 注意

- 受け取れる大きさは `Update.capacity()`（flash − 今のスケッチ）までです。更新を受けるスケッチは flash の半分より小さくしてください。ツール → Remote Update が On のときは、サーバーに置くのは On でビルドした `.bin` そのままで、上限と巻き戻しは [Update](../Update/README.ja.md#remote-updateローダーつきの更新) のとおりです。
- イメージが、このボードの石向けかどうかは確かめません。別の石向けのイメージも受け取り、入れ替えた後に起動しなくなります。サーバーには、このボード向けにビルドした `.bin` を置いてください。
- HTTP は暗号化も認証もしません。外から届く場所では、`NetworkClientSecure` を渡して HTTPS にしてください（[NetworkClientSecure](../NetworkClientSecure/README.ja.md) が動く系列だけ）。
- 入れ替え（先頭へのコピー）の間に電源が切れると、スケッチは書きかけになります（プローブか工場のブートローダーで直せます）。

## ESP32 と違うところ

- 版は `x-ESP32-version` ではなく `If-None-Match` で送ります。`x-ESP32-*` のヘッダーは送りません。
- `updateSpiffs()` / `updateFatfs()`、`setMD5sum()` はありません。

## 大きさ

同じ処理を HTTPClient と Update で手で書いた場合との差です（ほかの部分は同じスケッチ）。

| | V307 | V208 | H417 |
|---|---|---|---|
| Flash | +1.4 KB | +1.4 KB | +1.8 KB |
| 静的な RAM | +64 B | +64 B | +64 B |
