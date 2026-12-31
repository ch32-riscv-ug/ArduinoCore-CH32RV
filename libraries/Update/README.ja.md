# Update

[English](README.md)

動いているスケッチを、受け取った新しいイメージで置き換えます。arduino-esp32 の `Update` と同じ名前・エラー番号です。
運ぶ手段（UART、USB の CDC やベンダー、ネットワーク）はスケッチが選びます。USB の DFU と UF2 のドライブは
CH32RVUsbDevice の `CH32RVUsbDeviceDfu` / `CH32RVUsbDeviceMscFirmwareDisk` が同じ仕組みで受けます。
`Update` は arduino-esp32 と同じく `UpdateClass` 型のオブジェクトで、ライブラリが 1 つ用意します。自分では作らず、これを使います。

```cpp
#include <CH32RV.h>
#include <Update.h>

if (!Update.begin(size)) { Update.printError(Serial); }
Update.write(buffer, n);          // 順に、何度でも
if (Update.end()) {
    CH32RV.restart();             // ここで入れ替わる（Update.restart() でも同じ）
}
```

## 仕組み

- イメージは flash のスケッチの後ろ（staging）に書きます。`Update.capacity()` が受け取れる最大で、ほぼ
  「flash − 今のスケッチ」です。更新を受けるスケッチは flash の半分以下にします。`CH32RV_FLASH_STORE` の領域は残ります。
- `end()` までに確かめます: 書いたページの読み返し、先頭がこのコアのリセットの入口であること、長さ、staging の
  CRC-32 が渡したバイト列と一致すること。通らなければ何も変えずに false です。
- 途中で切れたイメージは `UPDATE_ERROR_SIZE` で断ります。イメージが自分の長さを持っているので、`begin()` に切れた後の
  大きさを渡しても分かります。コア 1.0.0 以前で作ったイメージは長さを持っていないので、これは確かめません。
- **別の石のためにビルドしたイメージかどうかは確かめません。** 入れるとボードは起動しなくなり、プローブか工場ブートローダーで
  書き直すことになります。配るファイルの名前に型番を入れるなどして、取り違えないようにしてください。
- 入れ替えは再起動のとき（`CH32RV.restart()` / `Update.restart()`）に、RAM から割り込みを止めて先頭へコピーします。
  ほかの再起動（電源、ウォッチドッグ、NRST）では入れ替わらず、今のスケッチで起動します。
- コピーの間（64 KB でおよそ 1 秒）に電源が切れると、スケッチは書きかけになります。工場ブートローダーとデバッグ線は
  そのまま使えるので、そこから直せます。
- USB デバイスを使っているスケッチは、`USBDevice.end()` してから再起動します（コピーの間は応答しません）。

詳しくは [USB ガイドのファームウェア更新](../../docs/guide/usb.ja.md#ファームウェア更新dfu-のダウンロードuf2-のドライブ) と
コアの `internal/ch32rv_update.h` にあります。

## Remote Update（ローダーつきの更新）

ツール → Remote Update を On にすると、同じ書き込みでスケッチの前に小さなローダーが入り、更新が次のように変わります。
CH32V203・V208・V303・V305・V307・V317・V407・V467・H415・H416・H417 にあります。既定は Off で、上の「仕組み」のとおりに動きます。

- flash は「ローダー + スケッチ」「受け取り用」「前のスケッチ」の 3 つに同じ大きさで分かれます。スケッチの上限は
  メニューの項目に出ます（例: `On: loader + sketch up to 158 KB`）。`CH32RV_FLASH_STORE` の領域はスケッチの側の末尾に入り、
  更新しても残ります。
- 渡すイメージは、On でビルドした `.bin` そのままです（ローダーから始まります）。`Update.capacity()` がその最大です。
- 入れ替えは、再起動（`CH32RV.restart()` / `Update.restart()`）の後にローダーが行います。flash の記録をもとに進めるので、
  途中で電源が切れてもリセットされても、次の起動で続きからやり直します。入れる前に CRC-32 を確かめ直します。
- 前のスケッチを残します。新しいスケッチは `setup()` の直前に確定します。確定する前に再起動したスケッチ（電源、
  ウォッチドッグ、NRST のどれでも）は、前のスケッチに戻ります。
- 自分で確かめてから確定するスケッチは、`updateConfirmLater()` を定義して `Update.confirm()` を呼びます。

```cpp
bool updateConfirmLater() { return true; }     // setup() の直前に確定しない

void loop() {
    if (Update.isTrial() && serverAnswered()) {
        Update.confirm();                      // ここから先は、再起動しても戻らない
    }
}
```

| 関数 | 動き |
|---|---|
| `Update.isTrial()` | 入れたばかりで、まだ確定していないスケッチのとき true |
| `Update.confirm()` | 今のスケッチを確定する |
| `Update.canRollBack()` | 戻せる前のスケッチがあるとき true |
| `Update.rollBack()` | 前のスケッチに戻して再起動する（戻せないとき false） |
| `Update.keepPrevious(false)` | 次の更新で前のスケッチを残さない（入れ替えが速くなり、戻せなくなる） |

- 新しいスケッチが `setup()` より前（グローバル変数のコンストラクタなど）で止まると、約 9 秒でローダーが見切りをつけ、
  前のスケッチを書き戻します。書き戻しには、入れ替えと同じくらいの時間が別にかかります。スケッチに書くことはなく、`setup()` に入ったときにはウォッチドッグは動いていません。`setup()` に着くまでに
  使える時間は約 8 秒です。`setup()` に入った後で止まる場合は、`updateConfirmLater()` とウォッチドッグを使います。
- これはローダーの働きで、更新ではローダーは入れ替わりません。コア 1.0.0 のローダーが入ったボードは、一度プローブか
  石の工場ブートローダーで書き込む必要があります。コア 1.0.0 で作ったスケッチは、この見張りなしで起動します。
- 動いているウォッチドッグは、ローダーが入れ替えの間も叩きます。確定していないスケッチが止まってウォッチドッグで
  再起動すると、前のスケッチに戻ります。
- プローブなどでスケッチを書き込み直すと、ローダーとスケッチが置き換わります。前に残したスケッチは対応しなくなるので、
  次の更新まで `canRollBack()` は false です。
- CH32H41x では、USB の DFU のダウンロードとファームウェアのドライブも同じローダーを通ります。

## arduino-esp32 との違い

| arduino-esp32 | ここ |
|---|---|
| `begin(size, command, ledPin, ledOn, label)` | 同じ。`command` は `U_FLASH` だけ（ほかは `UPDATE_ERROR_BAD_ARGUMENT`）。`label` は区画が無いので無視 |
| `write()`、`writeStream()`、`end(evenIfRemaining)`、`abort()`、`printError()`、`errorString()`、`getError()`、`clearError()`、`hasError()`、`isRunning()`、`isFinished()`、`size()`、`progress()`、`remaining()`、`onProgress()` | 同じ |
| `setMD5()`、`md5String()` | 無い（staging の CRC-32 で確かめる。`crc32()`） |
| `canRollBack()`、`rollBack()` | Remote Update が On のとき使える。Off では前のイメージを残さないので false |
| — | Remote Update が On のとき: `isTrial()`、`confirm()`、`keepPrevious()`、`updateConfirmLater()` |
| — | `capacity()`、`beginRandomAccess()` / `writeAt()`（順不同、UF2 用）、`isPending()` / `cancelPending()`、`restart()`、`UPDATE_ERROR_VERIFY`（20） |

## 例

- [SdUpdate](examples/SdUpdate/README.ja.md): SD カードのファイルから新しいスケッチを読んで切り替えます。
- [SerialUpdate](examples/SerialUpdate/README.ja.md): UART で長さとイメージを受け取って入れ替えます。
- [HttpUpdate](examples/HttpUpdate/README.ja.md): イーサネットのボードが HTTP サーバーから新しいスケッチを取ってきて入れ替えます。
