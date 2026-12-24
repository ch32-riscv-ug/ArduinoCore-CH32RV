# ArduinoOTA

[English](README.md)

動いているスケッチが、ネットワーク越しに新しいスケッチを受け取ります。Arduino IDE と arduino-cli にはネットワークのポートとして現れ、いつもの「書き込み」で入れ替わります。API の名前は ESP32 の Arduino コアの `ArduinoOTA` に合わせています。受け取って確かめるのは [Update](../Update/README.ja.md) です。コードと通信の手順はこのコアのために書いたもので、ESP32 のものは含みません。

## 対象

Network ライブラリが動くボード（Ethernet の MAC を持つ系列、USB の NCM）すべてです。例は [BasicOTA](examples/BasicOTA/README.ja.md) です。

## 使い方

```cpp
#include <Network.h>
#include <ArduinoOTA.h>

void setup() {
  ETH.begin();
  ArduinoOTA.setHostname("bench-1");     // 省略可
  ArduinoOTA.setPassword("secret");      // 省略可
  ArduinoOTA.begin();
}

void loop() {
  ArduinoOTA.handle();
}
```

- `begin()`: 待ち受けを始めます。ネットワーク（`ETH.begin()` など）はスケッチが先に始めます。アドレスが付くのを待ちません。`end()` でやめます。
- `handle()`: `loop()` からこまめに呼びます。1 回の呼び出しで扱う要求は 1 つまでなので、書き込みの途中でもスケッチの処理（とウォッチドッグ）は止まりません。呼ぶ間隔が長いと、書き込みが遅くなります。
- `setHostname(name)`: ポートの一覧に出る名前です（32 文字まで）。無ければネットワークのホスト名、それも無ければ `ch32rv` です。
- `setPassword(password)`: 書き込みにパスワードを求めます。文字列は書き換えずに持ち続けてください（コピーしません）。
- `setPort(port)`: UDP のポート（既定は 3232）。`begin()` の前に呼びます。書き込む側の道具は 3232 を使います。
- `setRebootOnSuccess(false)`: 受け取った後に再起動しません。スケッチが `Update.restart()`（または `CH32RV.restart()`）を呼んだときに入れ替わります。
- `setTimeout(ms)`: 書き込みの途中で、この時間だけ何も届かなければやめます（既定は 10000）。
- `onStart()` / `onProgress(done, all)` / `onEnd()` / `onError(error)`: 進み具合の通知です。`onEnd()` は、イメージを受け取って確かめた後、再起動の前に呼ばれます。USB デバイスを動かしているスケッチは、ここで `USBDevice.end()` を呼んでください。
- `getCommand()`: 常に `U_FLASH` です。

`onError()` に渡る値は次のどれかです。どの場合も、スケッチは元のまま動き続けます。

| 値 | 意味 |
|---|---|
| `OTA_AUTH_ERROR` | パスワードが違う |
| `OTA_BEGIN_ERROR` | イメージが `Update.capacity()` より大きい |
| `OTA_RECEIVE_ERROR` | 書き込みに失敗した、または途中で届かなくなった |
| `OTA_END_ERROR` | 受け取ったイメージが検査を通らなかった |

## 書き込む

- Arduino IDE: ツール → ポートのネットワークのポートにボードが出ます。それを選んで「書き込み」を押します。パスワードを設定したスケッチには、IDE がパスワードを聞きます。
- arduino-cli: `arduino-cli upload -p ch32rv-ota://<アドレス> --protocol ch32rv-ota -b <FQBN> --upload-field password=<パスワード> <スケッチ>`
- ch32rv: `ch32rv ota list` で答えるボードを探し、`ch32rv ota flash --device ch32rv-ota://<アドレス> <ファイル>` で書きます。パスワードは環境変数 `CH32RV_OTA_PASSWORD` で渡します。

ボードは PC と同じ LAN（ブロードキャストが届く範囲）に置きます。ネットワークのポートにシリアルモニタはありません。

## 注意

- 受け取れる大きさは `Update.capacity()`（flash − 今のスケッチ）までです。更新を受けるスケッチは flash の半分より小さくしてください。ツール → Remote Update が On のときの上限と巻き戻しは [Update](../Update/README.ja.md#remote-updateローダーつきの更新) のとおりです。
- 新しいスケッチも ArduinoOTA を動かしていないと、次からはネットワークで書けません（プローブか USB で書き直します）。
- 書く側の道具は、ボードが答えた石の名前とイメージの名前を比べ、別の石向けのイメージを書く前に断ります。ボードの側では確かめません。
- パスワードはネットワークに流れません（ボードが出す乱数とイメージの大きさ・ハッシュに、パスワードで署名します）。イメージそのものは暗号化しません。
- パスワードを設定しないスケッチには、同じ LAN の誰でも書き込めます。
- 入れ替え（先頭へのコピー）の間に電源が切れると、スケッチは書きかけになります（プローブか工場のブートローダーで直せます）。

## ESP32 と違うところ

- 通信の手順が違います。ESP32 の `espota.py` では書けません。書く側は ch32rv です。
- ボードは mDNS ではなく UDP のブロードキャストで探します。`setMdnsEnabled()` はありません。
- `setPasswordHash()`（パスワードの MD5）はありません。署名は SHA-256 です。
- `setPartitionLabel()` と、ファイルシステムの書き込み（`U_SPIFFS`）はありません。

## 通信の手順

UDP、ポート 3232、リトルエンディアンです。PC が要求を送り、ボードは要求ごとに答えます。答えの無い要求は PC が送り直します。

| 要求（`"CHO1"` op tag …） | 答え（`"CHO1"` op\|0x80 tag status …） |
|---|---|
| 0 HELLO | 受け取れる大きさ u32、flags u8（bit 0: パスワードあり）、ホスト名\0、`"<系列>/<型番>"`\0、start u32、limit u32、length u32、crc u32、state u8、rollback u8、window u8 |
| 1 BEGIN: size u32、crc u32、sha256[32]、（mac[32]） | パスワードがあって mac が無いとき status 1 と nonce[32]。そうでなければ status 0 と次のオフセット u32 |
| 2 DATA: offset u32、1024 バイトまで | 次のオフセット u32（次でない断片には答えるだけ） |
| 3 END | status 0: 検査を通った。300 ms 後に再起動する |

- status: 0 成功、1 パスワードが要る、2 パスワードが違う、3 要求が正しくない、4 flash への書き込みかイメージの検査に失敗。
- mac は HMAC-SHA256(パスワード, nonce | size | crc | sha256) です。crc は CRC-32/MPEG-2 です。
- HELLO はブロードキャストでも受け取ります。start はイメージのファイルがスケッチの前に持つ大きさ（Remote Update のローダー。無ければ 0）、limit はスケッチの上限（0 は不明）、length と crc は今動いているスケッチのもの（start から）、state は Update の記録（0 確定、1 試行中、0xFF どちらでもない）、rollback は前のスケッチに戻せるとき 1、window は一度に受け取れる断片の数（0 は言わない）です。

## 大きさ

`ETH.begin()` だけのスケッチとの差です（Update と UDP を含む）。

| | V307 | H417 |
|---|---|---|
| Flash | +5.2 KB | +7.1 KB |
| 静的な RAM | +1.1 KB | +0.6 KB |
| `setPassword()` を呼ぶと、さらに | +1.8 KB、+184 B | +2.3 KB、+184 B |
