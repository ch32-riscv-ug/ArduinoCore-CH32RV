# SerialDMDATA

[English](README.md)

プローブのデバッグの線だけで、PC と文字をやり取りします。**UART も、空いている端子も、追加の配線も要りません。**
[ch32fun](https://github.com/cnlohr/ch32fun)の minichlink と同じ約束事なので、minichlink でも読めます。minichlink を使わないなら、
抜けや重複の分かる[SerialDMSeq](../SerialDMSeq/README.ja.md)の方が向いています。選び方は[デバッグ出力](../../docs/guide/debug-output.ja.md)にあります。

```cpp
#include <SerialDMDATA.h>

void setup() {
  SerialDMDATA.begin(115200);       // 配線が無いのでボーレートは無視されます
  SerialDMDATA.println("hello");
}
```

`SerialDMDATA` は `arduino::CH32RVSerialDMDATA` 型のオブジェクトで、ライブラリが 1 つだけ用意します（自分では作りません。参照を渡すときの型に使えます）。
`HardwareSerial` を継いだ `Stream` なので、`Serial` と同じく `available()`・`peek()`・`read()`・`write()`・`print()` / `printf()`・`flush()`・`end()` が使えます。`availableForWrite()` は送りの待ち行列の空き（ホストが居ない間は 0）、`if (SerialDMDATA)` は `begin()` が郵便受けを取ったか（ホストが聞いているかは `alive()`）、`setDebugOutput(true)` はここをログの出力にします（arduino-esp32 と同じ）。

## 読み方

Arduino IDE のシリアルモニターで、そのまま読めます。ポートは `wchlink://...`（WCH-Link）か `oep://...`（OEP のプローブ）を選びます。
コマンドでは次のようにします。

```
ch32rv monitor --source dmdata
```

minichlink で読むときは、ch32fun のリポジトリ からビルドして `minichlink -T` を実行します（このコアには同梱していません）。

## SerialSDI とは同じスケッチで使えません

同じ 2 つのレジスタに書くので、片方の書き方 で読んでいるホストにはもう片方はノイズです。
手元にあるツールで選んでください。

| | ホスト側ツール | 方向 | 代償 |
|---|---|---|---|
| `SerialSDI` | ch32rv monitor --source sdi、wlink、WCH-LinkUtility | 送信のみ | なし |
| **`SerialDMDATA`** | **ch32rv monitor --source dmdata、minichlink** | **双方向** | **なし** |


## 仕組み

使うレジスタは[SerialSDI](../SerialSDI/README.ja.md)と同じ、デバッグモジュールの `data0` と `data1` です。`data0` の最下位バイトが
状態で、ビット 7 が「スケッチが置いた」、ビット 6 が「スケッチが待ちを諦めた」、下位ビットが長さです。1 往復で送り 7 バイト・受け 3 バイトです。
スケッチは読まれている間も止まりません。公開されている約束事から実装したもので、ch32fun のコードは使っていません。

## 受信とホストの番

ホストは**レジスタから何かを取り出した後にしか**書き込みません。ライブラリは郵便受けを常に
埋めておき(積んである次のバイトか、次の 3 バイトを促す空の招待)、呼び出しのたびに加えて SysTick の
割り込みで 1 ms ごとにも見るので、スケッチが何も呼ばなくても入力は届きます。届いた分は 16 バイトの
バッファ(`CH32RV_DMDATA_RX_BUFFER_SIZE`)に置き、次のフレームを置く場所がない間はホストを止めます。
`read()` で場所が空きます。

## printf()の出力先を変える

```cpp
ch32rv_set_stdout(&SerialDMDATA);   // printf()がプローブへ
ch32rv_set_stdout(&Serial);         // UARTへ戻す
ch32rv_set_stdout(nullptr);         // 捨てる
```

動くのは**stdio だけ**です。`Serial` という名前はコンパイル時に決まるので追随せず、
`Serial.println()` はこれまでどおりの出力先に出ます。

## 知っておくとよいこと

- **居ないホストを待ちません。** `write()` は 64 バイトのバッファ(`CH32RV_DMDATA_TX_BUFFER_SIZE`)に積んで
  すぐ戻ります。ホストが置いたものを取り続けている間(最後に取ってから `CH32RV_DMDATA_PRESENT_MS`、
  100 ms 以内。待たずに時計で測るだけ)を「ホストが居る」とします。居ない間は、書き込みも積んであった
  分もすぐ捨てます。`alive()` がどちらかを返します。
- **`begin()` の直後と、target 自身が止まっていた後**(休止、halt)は、ホストが答えるか
  `CH32RV_DMDATA_GRACE_MS`(1 秒)まで、居るとも居ないとも決めません。その間の書き込みは積み、
  待たず、時間切れで捨てます。プローブはリセットから数 ms 後に答え始め、OEP のプローブは stop モードの休止の
  後に 150〜200 ms かかります。最初の行を欠かさないための決まりです。その間 `alive()` は false です。
- **ホストが居る間にバッファがあふれたら、空くまで待ちます。** `Serial` が線の速さで待つのと同じです。
  待っている途中でホストが消えたら、消えたと分かった時点で待ちをやめ、残りを捨てます。居るか分からない間は
  待たず、残りを捨てます。
- **捨てたことに印は付きません。** 番号の無い書き方なので、代わりに、捨てて途中で切れた行の残りを
  読み飛ばし、まだバッファにあるその行の頭も捨てます。ホストが読むのは行の頭からです。SerialDMSeq は捨てたことに印を付けます。
- デバッグモジュールが有効でない間(WCH-LinkE はセッションの外で手放します)は、レジスタに書いても残らず
  0 に読めます。ライブラリは置いた直後に読み返し、0 ならホストの答えではなく「ホストが居ない」と
  みなします。
- `flush()` は、ホストが居る間だけ、積んだ分が出てホストが最後のデータを取るまで、ホストの速さで待ちます(`Serial.flush()` が線に出し終えるまで待つのと同じ)。居ない間と、居るか分からない間は待ちません。1 ms ごとの見回りは割り込みで数µs です。
- **レジスタの番地は系列で違います**(V2 は `0xE00000F4`、V3 の多くは `0xE0000340`、V4 と V103 は
  `0xE0000380`)。ボードが `ch32-device-data` の `evidence/debug_data.csv` から渡すので、設定は不要です。
- 1 回のやり取りで 7 バイトなので速くはありません。トレース用で、UART の代わりにデータを流すもの
  ではありません。

## 例

- **HelloDMDATA** — 1 秒ごとに出力し、打った文字を返します。

## 例の詳しい使い方

- [HelloDMDATA](examples/HelloDMDATA/README.ja.md)：配線・操作・API の使い方と改造時の注意。
