# SerialDMDATA

[English](README.md)

プローブのデバッグの線だけで、PCと文字をやり取りします。**UARTも、空いている端子も、追加の配線も要りません。**
[ch32fun](https://github.com/cnlohr/ch32fun)のminichlinkと同じ約束事なので、minichlinkでも読めます。minichlinkを使わないなら、
抜けや重複の分かる[SerialDMSeq](../SerialDMSeq/README.ja.md)の方が向いています。選び方は[デバッグ出力](../../docs/guide/debug-output.ja.md)にあります。

```cpp
#include <SerialDMDATA.h>

void setup() {
  SerialDMDATA.begin(115200);       // 配線が無いのでボーレートは無視されます
  SerialDMDATA.println("hello");
}
```

`SerialDMDATA` は `arduino::CH32RVSerialDMDATA` 型のオブジェクトで、ライブラリが 1 つだけ用意します（自分では作りません。参照を渡すときの型に使えます）。
`HardwareSerial` を継いだ `Stream` なので、`Serial` と同じく `available()`・`peek()`・`read()`・`write()`・`print()` / `printf()`・`flush()`・`end()` が使えます。`availableForWrite()` は送りの待ち行列の空き（host が居ない間は 0）、`if (SerialDMDATA)` は `begin()` が郵便受けを取ったか（host が聞いているかは `alive()`）、`setDebugOutput(true)` はここをログの出力にします（arduino-esp32 と同じ）。

## 読み方

Arduino IDEのシリアルモニターで、そのまま読めます。ポートは`wchlink://...`（WCH-Link）か`oep://...`（OEPのプローブ）を選びます。
コマンドでは次のようにします。

```
ch32rv monitor --source dmdata
```

minichlinkで読むときは、ch32funのrepositoryからbuildして`minichlink -T`を実行します（このcoreには同梱していません）。

## SerialSDIとは同じsketchで使えません

同じ2つのレジスタに書くので、片方のframingで読んでいるhostにはもう片方はノイズです。
手元にあるツールで選んでください。

| | host側ツール | 方向 | 代償 |
|---|---|---|---|
| `SerialSDI` | ch32rv monitor --source sdi、wlink、WCH-LinkUtility | 送信のみ | なし |
| **`SerialDMDATA`** | **ch32rv monitor --source dmdata、minichlink** | **双方向** | **なし** |


## 仕組み

使うレジスタは[SerialSDI](../SerialSDI/README.ja.md)と同じ、デバッグモジュールの`data0`と`data1`です。`data0`の最下位byteが
状態で、bit 7が「スケッチが置いた」、bit 6が「スケッチが待ちを諦めた」、下位bitが長さです。1往復で送り7 byte・受け3 byteです。
スケッチは読まれている間も止まりません。公開されている約束事から実装したもので、ch32funのコードは使っていません。

## 受信とhostの番

hostは**レジスタから何かを取り出した後にしか**書き込みません。ライブラリは郵便受けを常に
埋めておき(積んである次のbyteか、次の3 byteを促す空の招待)、呼び出しのたびに加えてSysTickの
割込みで1 msごとにも見るので、sketchが何も呼ばなくても入力は届きます。届いた分は16 byteの
バッファ(`CH32RV_DMDATA_RX_BUFFER_SIZE`)に置き、次のフレームを置く場所がない間はhostを止めます。
`read()`で場所が空きます。

## printf()の出力先を変える

```cpp
ch32rv_set_stdout(&SerialDMDATA);   // printf()がprobeへ
ch32rv_set_stdout(&Serial);         // UARTへ戻す
ch32rv_set_stdout(nullptr);         // 捨てる
```

動くのは**stdioだけ**です。`Serial`という名前はコンパイル時に決まるので追随せず、
`Serial.println()`はこれまでどおりの出力先に出ます。

## 知っておくとよいこと

- **居ないhostを待ちません。** `write()`は64 byteのバッファ(`CH32RV_DMDATA_TX_BUFFER_SIZE`)に積んで
  すぐ戻ります。hostが置いたものを取り続けている間(最後に取ってから`CH32RV_DMDATA_PRESENT_MS`、
  100 ms以内。待たずに時計で測るだけ)を「hostが居る」とします。居ない間は、書込みも積んであった
  分もすぐ捨てます。`alive()`がどちらかを返します。
- **`begin()`の直後と、target自身が止まっていた後**(休止、halt)は、hostが答えるか
  `CH32RV_DMDATA_GRACE_MS`(1秒)まで、居るとも居ないとも決めません。その間の書込みは積み、
  待たず、時間切れで捨てます。probeはリセットから数ms後に答え始め、OEPのprobeはstopモードの休止の
  後に150〜200 msかかります。最初の行を欠かさないための決まりです。その間`alive()`はfalseです。
- **hostが居る間にバッファがあふれたら、空くまで待ちます。** `Serial`が線の速さで待つのと同じです。
  待っている途中でhostが消えたら、消えたと分かった時点で待ちをやめ、残りを捨てます。居るか分からない間は
  待たず、残りを捨てます。
- **捨てたことに印は付きません。** 番号の無い書き方なので、代わりに、捨てて途中で切れた行の残りを
  読み飛ばし、まだバッファにあるその行の頭も捨てます。hostが読むのは行の頭からです。SerialDMSeqは捨てたことに印を付けます。
- debug moduleが有効でない間(WCH-LinkEはセッションの外で手放します)は、レジスタに書いても残らず
  0に読めます。ライブラリは置いた直後に読み返し、0ならhostの答えではなく「hostが居ない」と
  みなします。
- `flush()`は、hostが居る間だけ、積んだ分が出てhostが最後のデータを取るまで、hostの速さで待ちます(`Serial.flush()`が線に出し終えるまで待つのと同じ)。居ない間と、居るか分からない間は待ちません。1 msごとの見回りは割込みで数µsです。
- **レジスタの番地はfamilyで違います**(V2は`0xE00000F4`、V3の多くは`0xE0000340`、V4とV103は
  `0xE0000380`)。boardが`ch32-device-data`の`evidence/debug_data.csv`から渡すので、設定は不要です。
- 1回のやり取りで7 byteなので速くはありません。トレース用で、UARTの代わりにデータを流すもの
  ではありません。

## examples

- **HelloDMDATA** — 1秒ごとに出力し、打った文字を返します。

## サンプルの詳しい使い方

- [HelloDMDATA](examples/HelloDMDATA/README.ja.md)：配線・操作・API の使い方と改造時の注意。
