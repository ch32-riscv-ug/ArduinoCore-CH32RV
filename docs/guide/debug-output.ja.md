# デバッグ出力

[English](debug-output.md)

スケッチの文字を PC に出す方法は 4 つあります。UART の `Serial` のほかに、書き込みに使うデバッグの線をそのまま使うものが 3 つあります。

## どれを使うか

| 使うもの | 要る線 | 向き | 向いている場面 |
|---|---|---|---|
| **`Serial`** | UART の TX / RX | 双方向 | ふつうはこれ。プローブの有無に関係なく動く |
| **[`SerialDMSeq`](../../libraries/SerialDMSeq/README.ja.md)** | デバッグの線だけ | 双方向 | UART の端子が足りないとき。抜けや重複があれば分かる |
| [`SerialSDI`](../../libraries/SerialSDI/README.ja.md) | デバッグの線だけ | スケッチ → PC | RAM がいちばん少ない。ログを出すだけのとき（数を出すスケッチの RAM は、V003 で 104 バイト。`SerialDMSeq` は 160、`Serial` は 196） |
| [`SerialDMDATA`](../../libraries/SerialDMDATA/README.ja.md) | デバッグの線だけ | 双方向 | ch32fun の minichlink で読みたいとき。抜けや重複は分からない |

USB のある石では、`SerialUSB` も使えます（[USB の使い方](usb.ja.md)）。

```cpp
#include <SerialDMSeq.h>

void setup() {
  SerialDMSeq.begin(115200);   // 速さの値は使われない
  SerialDMSeq.println("hello");
}

void loop() { }
```

- デバッグの線を使う 3 つは、同じ場所を通るので、1 つのスケッチではどれか 1 つだけを使います。`Serial` とは一緒に使えます。
- `printf()` とコアのログの出力先は、`Serial.setDebugOutput(true)` と同じように、どのオブジェクトでも `setDebugOutput(true)` で選べます。

### PC が読んでいないとき

デバッグの線を使う 3 つは、PC が読んでいなければ、書いたものをすぐ捨てます。モニターを閉じても、スケッチは止まりません。
モニターを開いている間に送りきれないほど書いたときだけ、`Serial` と同じように待ちます。`begin()` の直後の 1 秒間は、モニターがつながるのを見込んで貯めておきます。

## シリアルモニターで見る

ツール → ポートで選んだ口で、読めるものが変わります。

| ポート | 出るもの |
|---|---|
| シリアルポート（WCH-LinkE や USB-UART の `COMx`、`/dev/ttyACM…`） | `Serial` だけ |
| `wchlink://…`（WCH-Link） | `Serial`（Link の TX / RX につないだとき）と、デバッグの線のもの |
| `oep://…`（OEP プローブ） | `Serial`（プローブに UART をつないだとき）と、デバッグの線のもの |

- 何も選ばなくても、スケッチが使っているものを見つけて、1 つの窓に出します。
- 開いた直後に `[ch32rv monitor] auto: …` の行が出ます。モニターが動き始めた印です。
- **`wchlink://` は、開くたびにスケッチを最初から走らせ直します。** `oep://` は走らせ直しません。その代わり、出始めるまで数秒かかることがあります。
- 窓から送った文字は、最後に出力が来た方へ送られます。
- モニターを開いたまま、同じプローブで書き込みもデバッグもできます。書き込んだ後は、新しいスケッチの出力が続きます。
- WCH-LinkUtility など、ほかの道具がプローブを開いている間は使えません。先に終了します。

### 読むものを 1 つに決める

Monitor Source という設定です。値は `auto`（既定）、`uart`、`dmseq`、`sdi`、`dmdata` です。

- **arduino-cli:** `arduino-cli monitor -p <口> --config source=dmseq`。sketch.yaml の profile では、`port_config:` の `source:` に書きます。
- **VS Code:** [Arduino CLI Wrapper](https://marketplace.visualstudio.com/items?itemName=tanakamasayuki.vscode-arduino-cli-wrapper) では、口ごとに一覧から選べます。
- **Arduino IDE 2:** 選べません。いつも `auto` で足ります。

IDE 2 は、口ごとに前の設定を覚えていて、それを使い続けることがあります（[arduino-ide#2988](https://github.com/arduino/arduino-ide/issues/2988)）。何も出なくなったら、IDE を閉じて、IDE の設定のフォルダー（Windows は `C:\Users\<ユーザー名>\.arduinoIDE`）の `pluggable-monitor-settings.json` から、その口の項目を消します。

`dmseq`、`sdi`、`dmdata` を選ぶと、走っている石に途中からつなぎます。クロックが変わることがあり（窓に `attaching may have changed the target clock` と出ます）、V103 と V205 ではスケッチがおかしくなることもあります。そのときはリセットします。`auto` は走らせ直すか、止めずに読むので、この影響はありません。

### コマンドで見る

```sh
arduino-cli monitor -p /dev/ttyACM0 --config baudrate=115200
arduino-cli monitor -p wchlink://<serial>
```

`/dev/ttyACM0` や `COM7` の番号は、抜き差しで変わります。設定に書くときは、`arduino-cli board list` に出る `wchlink://…` や `oep://…` の方が変わりません。

## うまく出ないとき

| 症状 | 確かめること |
|---|---|
| 文字が化ける | モニターのボーレートと `Serial.begin()` の値。[Clock Source](board-menus.ja.md#clock-sourceclocksrc) が `crystal` で、基板の水晶の周波数が違う |
| `Serial` が何も出ない | TX と RX が交差しているか、GND。使っている端子が [USARTn のメニュー](board-menus.ja.md#usartn--i2cn--spinpin_usart1-など) と同じか |
| `SerialDMSeq` などが出ない | ポートに `wchlink://` か `oep://` を選んだか。デバッグの端子を GPIO に使っていないか |
| `waiting: another session holds the probe` と出る | 書き込みやデバッグなど、ほかの操作が同じプローブを使っている。待てば、空いたときに自動で始まる |
| `stopped:` で始まる行が出て止まった | プローブやポートを失った（抜けた、読めなくなった）。行の理由を見て直し、モニターを開き直す |
| `warning: reading the UART only` と出る | Linux の権限が無い。[Linux の権限](getting-started.ja.md#linux-の権限) |
| 一覧に「no permission: udev rules missing」と出る | 同上 |

## WCH-LinkE の SDI の転送

WCH-LinkE には、`SerialSDI` の出力を自分のシリアルポートに流す機能があります。このコアの道具は、それを使わずに読みます。
転送を有効にしている間は Link の UART が読めなくなり、書き込むたびに切れるため、おすすめしません。
使うときは `ch32rv monitor sdi on` で有効に、`ch32rv monitor sdi off` で元に戻します（[SerialSDI の README](../../libraries/SerialSDI/README.ja.md)）。

SEGGER の RTT はありません。CH32 は、走っている石のメモリを止めずに読めないためです。
