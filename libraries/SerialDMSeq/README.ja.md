# SerialDMSeq

[English](README.md)

プローブのデバッグの線だけで、PC と文字をやり取りします。**UART も、空いている端子も、追加の配線も要らず**、途中で
**1 バイトも落ちず、二重にもなりません**。UART の端子が足りないときの `Serial` の代わりに向いています。選び方は
[デバッグ出力](../../docs/guide/debug-output.ja.md)にあります。

```cpp
#include <SerialDMSeq.h>

void setup() {
  SerialDMSeq.begin(115200);        // baudは無視されます(線がないので)
  SerialDMSeq.println("hello");
}
```

`SerialDMSeq` は `arduino::CH32RVSerialDMSeq` 型のオブジェクトで、ライブラリが 1 つだけ用意します（自分では作りません。参照を渡すときの型に使えます）。
`HardwareSerial` を継いだ `Stream` なので、`Serial` と同じく `available()`・`peek()`・`read()`・`write()`・`print()` / `printf()`・`flush()`・`end()` が使えます。`availableForWrite()` は送りの待ち行列の空き（ホストが居ない間は 0）、`if (SerialDMSeq)` は `begin()` が郵便受けを取ったか（ホストが聞いているかは `alive()`）、`setDebugOutput(true)` はここをログの出力にします（arduino-esp32 と同じ）。

## 読み方

Arduino IDE のシリアルモニターで、そのまま読み書きできます。ポートは `wchlink://...`（WCH-Link）か `oep://...`（OEP のプローブ）を選びます。
コマンドでは次のようにします。

```
ch32rv monitor --source dmseq
```

ch32fun の minichlink では読めません。minichlink で読むなら[SerialDMDATA](../SerialDMDATA/README.ja.md)を使います。

## SerialSDI・SerialDMDATA とは同じスケッチで使えません

3 つとも同じ 2 本のレジスタに書くので、ホストは相手の書き方 をノイズとして読みます。

| | ホストのツール | 向き | 完全性 |
|---|---|---|---|
| `SerialSDI` | ch32rv monitor --source sdi、wlink、WCH-LinkUtility | 送りのみ | なし |
| `SerialDMDATA` | minichlink、`ch32rv --source dmdata` | 双方向 | なし |
| **`SerialDMSeq`** | **`ch32rv --source dmseq`、OEP** | **双方向** | **通し番号+CRC** |

## 仕組み

使うレジスタは[SerialSDI](../SerialSDI/README.ja.md)・[SerialDMDATA](../SerialDMDATA/README.ja.md)と同じ、デバッグモジュールの
`data0` と `data1` です。両方向に通し番号、スケッチの再起動を知らせる印、すべての word に CRC-8 を付けます。1 フレームで送り 6 バイト、
受け 2 バイトです。スケッチは読まれている間も止まりません。

SerialDMDATA の約束事には通し番号がありません。プローブの返事の書き込みが落ちると、プローブは同じフレームをもう一度読み、文字が
二重に届きます。dmseq は、読み直しと、スケッチが同じ内容を 2 回出したことを区別でき、化けた word は CRC で捨てます。書き込みや接続が
レジスタに残すゴミも、これで弾かれます。

仕様は oep-spec の `docs/target-console-dmseq.ja.md`（`target.console` の framing 2）です。

## 受信とホストの番

入力は、スケッチが出したフレームへのホストの答えにしか乗りません。ライブラリは常にフレームを
出しておき(出力があればデータのフレーム、なければ空のフレーム)、呼び出しのたびに加えて
SysTick の割り込みで 1 ms ごとにも郵便受けを見るので、スケッチが何も呼ばなくても入力は届きます。
`available()`・`read()` は 16 バイトのバッファ(`CH32RV_DMSEQ_RX_BUFFER_SIZE`)から取ります。次のフレームを
置く場所がないときは受け取らず、ホストが送り直すので、落ちることはありません。

## 知っておくとよいこと

- **居ないホストを待ちません。** `write()` は 64 バイトのバッファ(`CH32RV_DMSEQ_TX_BUFFER_SIZE`)に積んで
  すぐ戻ります。ホストの答えが続いている間(最後の答えから `CH32RV_DMSEQ_PRESENT_MS`、100 ms 以内。
  待たずに時計で測るだけ)を「ホストが居る」とします。居ない間は、書き込みも積んであった分もすぐ
  捨てます。`alive()` がどちらかを返します。
- **`begin()` の直後と、target 自身が止まっていた後**(休止、halt)は、ホストが答えるか
  `CH32RV_DMSEQ_GRACE_MS`(1 秒)まで、居るとも居ないとも決めません。その間の書き込みは積み、
  待たず、時間切れで捨てます。プローブはリセットから数 ms 後に答え始め、OEP のプローブは stop モードの休止の
  後に 150〜200 ms かかります。最初の行を欠かさないための決まりです。その間 `alive()` は false です。
- **ホストが居る間にバッファがあふれたら、空くまで待ちます。** `Serial` が線の速さで待つのと
  同じで、2 ms ごとに 1 フレーム取るホストなら 64 バイトで約 20 ms です。待っている途中でホストが消えたら、
  消えたと分かった時点で待ちをやめ、残りを捨てます。居るか分からない間は待たず、残りを捨てます(印が付きます)。
- **切れた行には印が付きます。** バイトを捨てた後の最初のデータのフレームに D(ビット 6)を立て、フレームは
  捨てた所で切るので、ホストはかけらを次の行につなげずに、ちょうどそこで行を区切れます。
- `flush()` は、ホストが居る間だけ、積んだ分が出てホストが最後のデータを取るまで、ホストの速さで待ちます(`Serial.flush()` が線に出し終えるまで待つのと同じ)。居ない間と、居るか分からない間は待ちません。
- 1 ms ごとの見回りは割り込みで約 4 µs です。割り込み禁止の間は動きませんが、呼び出しそのものが
  処理を進めます。
- **SerialDMDATA より状態を多く持ちます。** CRC は小さな表 で計算します。
- **レジスタの番地は系列で違います**が、ボードが `ch32-device-data` から渡すので設定は不要です。

## 例

- **HelloDMSeq** - 1 秒ごとに印字し、打った文字を大文字にして返します。

## 例の詳しい使い方

- [HelloDMSeq](examples/HelloDMSeq/README.ja.md)：配線・操作・API の使い方と改造時の注意。
