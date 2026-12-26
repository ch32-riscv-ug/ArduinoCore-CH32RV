# SerialSDI

[English](README.md)

プローブのデバッグの線だけで、スケッチから PC へ文字を送ります。**UART も、空いている端子も、追加の配線も要りません。**
RAM の使用量が `Serial` やほかの 2 つ（[SerialDMSeq](../SerialDMSeq/README.ja.md)、[SerialDMDATA](../SerialDMDATA/README.ja.md)）より少ないので、
ログを出すだけのときに向いています。PC からの入力も要るときは SerialDMSeq を使います。選び方は[デバッグ出力](../../docs/guide/debug-output.ja.md)にあります。

```cpp
#include <SerialSDI.h>

void setup() {
  SerialSDI.begin(115200);          // 配線が無いのでボーレートは無視されます
  SerialSDI.println("hello");
}
```

`SerialSDI` は `arduino::CH32RVSerialSDI` 型のオブジェクトで、ライブラリが 1 つだけ用意します（自分では作りません。参照を渡すときの型に使えます）。
`HardwareSerial` を継いだ `Stream` で、送るだけです（`available()`・`peek()`・`read()` は 0 / -1）。`write()`・`print()` / `printf()`・`flush()`・`end()` は `Serial` と同じです。`availableForWrite()` は送りの待ち行列の空き（ホストが居ない間は 0）、`if (SerialSDI)` は `begin()` が郵便受けを取ったか（ホストが聞いているかは `alive()`）、`setDebugOutput(true)` はここをログの出力にします（arduino-esp32 と同じ）。

## 読み方

**Arduino IDE のシリアルモニターで、そのまま読めます。** モニターの既定の Auto が、`Serial`（UART）と一緒に
SerialSDI の出力も読みます。ポートは `wchlink://...`（WCH-Link）か `oep://...`（OEP のプローブ）を選びます。
ch32rv が郵便受けをデバッグの線越しに直接読むので、**プローブの設定は何も変えません**。

```
ch32rv monitor --source sdi                    # SerialSDIだけを読む
ch32rv monitor --source auto                   # UARTなど、ほかの経路と一緒に読む
```

LinkE の COM ポート（UART ブリッジ）だけを開いても、SerialSDI の出力は出てきません。`wchlink://...` のポートを選んでください。

## LinkE の転送で読む（あまりおすすめしません）

WCH-LinkE 自身に転送させる、WCH 純正のやり方もあります。転送を有効にすると、LinkE は受け取った文字を**自分の USB CDC ポート**へ
流します。ただ、ふつうは上の「読み方」（ch32rv が直接読む）で足ります。転送は次の点で扱いにくいので、あまりおすすめしません。

- **切れやすい:** ch32rv は Link を開くたびに（書き込みも、Auto のモニターも）転送を切ります（LinkE 2.23 は、ch32rv が最初に送る
  プローブ情報の問い合わせで転送を止めます）。書き込むたびに入れ直しが要ります。
- **UART が止まる:** 転送している間は、**同じ CDC に UART の出力が届きません**（UART ブリッジが止まります）。
- **IDE では読めない:** Arduino IDE 2 ではモニターの source を選べず、既定の Auto が開くときに転送を切ります（Auto はデバッグの線越しに
  同じ出力を読みます）。
- **使える範囲が狭い:** WCH-LinkE だけです（初代 WCH-Link(CH549)にも**WCH-LinkW にも**ありません）。系列も、プローブが転送する
  V003 / V00x / V103 / V20x / V30x / V317 / X035 / L103 だけです（ch32rv が直接読む方法なら、ほかの系列でも読めます）。

利点は速さだけです。WCH-Link では、ch32rv が直接読むより約 2 倍速く出せます（V307 で約 20 KB/s と約 10 KB/s。OEP のプローブは直接読んで
約 28 KB/s で、転送より速く出ます）。

**それでも転送で読むとき:** 書き込んだ後に転送を有効にし、Link を開かないモニターの `uart` で `wchlink://...` のポート（または LinkE の
COM ポート）を開きます（arduino-cli の `--config source=uart`、VS Code の Arduino CLI Wrapper など）。書き込み直したら、また有効に
します。

```
ch32rv monitor sdi on                          # 転送を有効にする（書き込んだ後に）
ch32rv monitor sdi off                         # 転送を切る（LinkEのRAMの設定なので、Linkの電源を切っても消えます）
```

WCH 純正のツールでも有効にできます。

| | 対応 OS | |
|---|---|---|
| **WCH-LinkUtility** | **Windows のみ** | WCH 公式。**Target**メニュー → **Enable SDI Printf** |
| **MounRiver Studio 同梱の OpenOCD** | Linux / macOS / Windows | 同じく WCH 純正。`openocd -f wch-riscv.cfg -c "sdi_printf enable" -c init -c exit` |
| **[wlink](https://github.com/ch32-rs/wlink)** | Linux / macOS / Windows | `wlink sdi-print enable`（`wlink flash --enable-sdi-print --watch-serial firmware.elf` で書き込みと監視をまとめられます） |

転送を有効にしたままだと、LinkE が先に文字を取るので、ch32rv の `sdi`・`auto` では読めません（ch32rv が警告
`sdi-quiet` で `ch32rv monitor sdi off` を案内します）。
**詳しくは[デバッグ出力](../../docs/guide/debug-output.ja.md)にあります。**

## printf()の出力先を変える

```cpp
ch32rv_set_stdout(&SerialSDI);      // printf()がプローブへ
ch32rv_set_stdout(&Serial);         // UARTへ戻す
ch32rv_set_stdout(nullptr);         // 捨てる
```

動くのは**stdio だけ**です。`Serial` という名前はコンパイル時に決まるので追随せず、
`Serial.println()` はこれまでどおりの出力先に出ます。

## 仕組み

デバッグモジュールの 2 つのレジスタ（`data0` と `data1`）に文字を置き、PC 側（同梱の ch32rv か、WCH-LinkE 自身）がデバッグの線越しに
読みます。スケッチは読まれている間も止まりません。レジスタの番地は系列で違いますが、ボードの定義が決めるので、設定するものは
ありません。

## 知っておくとよいこと

- **居ないホストを待ちません。** ベンダ実装はプローブがフレームを取るまで無限に待ちますが、こちらは
  32 バイトのバッファ(`CH32RV_SDI_TX_BUFFER_SIZE`)に積んですぐ戻ります。プローブが前のフレームを取ったら
  次を置きます(呼び出しのたびと、SysTick の割り込みで 1 ms ごとに見ます)。ホストは答えを返さないので、
  置いたものを `CH32RV_SDI_PRESENT_MS`(100 ms)以内に取っている間を「居る」とします。居ない間は
  書き込みをすぐ捨て、後から来たプローブのために改行 1 文字のフレームを置いておきます(取られたことでプローブに気づくため。空の行が 1 行出ます)。捨てて途中で切れた行の残りは読み飛ばすので、ホストが読むのは行の頭からです。`alive()` がどちらかを
  返します。
- **`begin()` の直後と、target 自身が止まっていた後**(休止、halt)は、ホストが答えるか
  `CH32RV_SDI_GRACE_MS`(1 秒)(送るものがある間で数えて)まで、居るとも居ないとも決めません。その間の書き込みは積み、
  待たず、時間切れで捨てます。プローブはリセットから数 ms 後に答え始め、OEP のプローブは stop モードの休止の
  後に 150〜200 ms かかります。最初の行を欠かさないための決まりです。その間 `alive()` は false です。
- **プローブが取っている間にバッファがあふれたら、空くまで待ちます。** `Serial` が線の速さで待つのと
  同じです。途中でプローブが消えたら、残りを捨てます。居るか分からない間は待たず、残りと、まだバッファに
  あるその行の頭を捨てます。
- `flush()` は、ホストが居る間だけ、積んだ分が出てホストが最後のデータを取るまで、ホストの速さで待ちます(`Serial.flush()` が線に出し終えるまで待つのと同じ)。居ない間と、居るか分からない間は待ちません。
- デバッグモジュールが有効でない間(WCH-LinkE はセッションの外で手放します)は、書いても残らず 0 に読め、
  フレームを取られたように見えます。ライブラリは置いた直後に読み返し、0 なら「ホストが居ない」と
  みなします。
- **送信専用です。** プロトコルにはホスト→target 方向もありますが、このライブラリは受けないので
  `read()` は常に-1 を返します。
- 1 フレーム 7 バイトで、速くはありません。大量出力で UART を置き換えるものではありません。捨てたことに
  印は付きません。
- include すると、使わなくてもオブジェクトと vtable がリンクされます。

## 例

- **HelloSDI** — 最小の出力。ホスト側のコマンドも冒頭に書いてあります。
- **PrintfToSDI** — `printf()` をプローブ側へ移し、また戻します。

## 例の詳しい使い方

- [HelloSDI](examples/HelloSDI/README.ja.md)：配線・操作・API の使い方と改造時の注意。
- [PrintfToSDI](examples/PrintfToSDI/README.ja.md)：配線・操作・API の使い方と改造時の注意。
