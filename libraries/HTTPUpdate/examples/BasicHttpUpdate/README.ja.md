# BasicHttpUpdate

[English](README.md)

イーサネットのボードが、PC の HTTP サーバーに新しいスケッチがあるかを聞き、あれば取ってきて入れ替えます（[HTTPUpdate](../../README.ja.md)）。起動時に 1 回、その後は 1 分ごとに聞きます。

## 必要なものと配線

- Ethernet の MAC を持つボード（V208、V307 / V317、V407 / V467、H415〜H417）。RJ45 を DHCP のある LAN に。同じ LAN に PC。
- シリアルモニタは `Serial`、115200 baud。

## 操作と期待する結果

1. スケッチの `UPDATE_URL` を PC の IP にして、`VERSION` が `"1"` のまま書き込みます。
2. `VERSION` を `"2"` に変えてビルドし、`.bin`（Arduino の「コンパイルしたバイナリを出力」）を sketch.bin という名前で、この例の server.py と同じフォルダに置きます。同じフォルダの version.txt に `2` と書きます。
3. `python3 server.py` を動かします（8000 番）。

ボードは次に聞いたとき（長くて 1 分後、またはリセット）に入れ替わります。

```text
version 1 at 192.168.1.81
256 / 57272
...
57272 / 57272
version 2 at 192.168.1.81
no update
```

入れ替わった後は、版が同じなので `no update` になります。サーバーが止まっていれば `update failed (-1): HTTP error: connection refused`、スケッチでないファイルなら `update failed (8): Update error: Wrong Magic Byte` で、このスケッチのままです。

## API と処理の流れ

| API | この例での使い方 |
|---|---|
| `httpUpdate.update(client, url, version)` | GET して、受け取り、確かめ、入れ替えて再起動する。版は `If-None-Match` で送る。 |
| `HTTP_UPDATE_NO_UPDATES` | サーバーが 304 を返した（server.py は version.txt と同じ版に 304 を返す）。 |
| `httpUpdate.getLastError()` / `getLastErrorString()` | 失敗の理由。 |
| `httpUpdate.onProgress()` | 受け取った量を表示。 |

サーバーに置くのは、このボードの石向けにビルドした `.bin` です。別の石向けのイメージは確かめられずに入り、起動しなくなります。通信は暗号化も認証もしていません。外から届く場所で使うなら HTTPS（NetworkClientSecure）にしてください。
