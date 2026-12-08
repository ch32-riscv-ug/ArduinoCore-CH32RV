# SerialDMSeq

[English](README.md)

debug moduleのデータレジスタを通る双方向の端末です。**UARTもピンも配線も不要**で、
しかも途中で**1 byteも落ちず、二重にもなりません**。

[SerialDMDATA](../SerialDMDATA/README.ja.md)・[SerialSDI](../SerialSDI/README.ja.md)と同じ
`data0`/`data1`(hartのアドレス空間に見えるdebug moduleのレジスタ)を、**dmseq**のframingで
使います。両方向に通し番号、target再起動を知らせるSYN bit、すべてのwordにCRC-8。
1フレームで**送り6 byte**、**受け2 byte**。**coreを止めることはありません。**

```cpp
#include <SerialDMSeq.h>

void setup() {
  SerialDMSeq.begin(115200);        // baudは無視されます(線がないので)
  SerialDMSeq.println("hello");
}
```

`SerialDMSeq` は `arduino::CH32RVSerialDMSeq` 型のオブジェクトで、ライブラリが 1 つだけ用意します（自分では作りません。参照を渡すときの型に使えます）。
`HardwareSerial` を継いだ `Stream` なので、`Serial` と同じく `available()`・`peek()`・`read()`・`write()`・`print()` / `printf()`・`flush()`・`end()` が使えます。`availableForWrite()` は送りの待ち行列の空き（host が居ない間は 0）、`if (SerialDMSeq)` は `begin()` が郵便受けを取ったか（host が聞いているかは `alive()`）、`setDebugOutput(true)` はここをログの出力にします（arduino-esp32 と同じ）。

## SerialDMDATAではだめな理由

SerialDMDATAはminichlinkのframingで、通し番号がありません。probeの答えの書込みが黙って
落ちる(飛び線で起きます)と、probeは同じフレームをもう一度読み、byteが二重に届きます。
それを答えの書き直しで救おうとすると、sketchが同じ内容を2回出したのと区別できず、今度は
文字を落とします。
dmseqはこの二つを区別でき、CRCで化けたwordを捨てます。attachやflashが`data0`に残すゴミも
これで弾かれます。

仕様はoep-specの`docs/target-console-dmseq.ja.md`(`target.console`のframing 2)です。

## hostでの読み方

```
ch32rv monitor --source dmseq
```

またはOEP probeの`target.console`をframing 2で。**minichlinkでは読めません**
(あちらはSerialDMDATAのframingです)。

## SerialSDI・SerialDMDATAとは同じsketchで使えません

3つとも同じ2本のレジスタに書くので、hostは他方のframingをノイズとして読みます。

| | hostのtool | 向き | 完全性 |
|---|---|---|---|
| `SerialSDI` | ch32rv monitor --source sdi、wlink、WCH-LinkUtility | 送りのみ | なし |
| `SerialDMDATA` | minichlink、`ch32rv --source dmdata` | 双方向 | なし |
| **`SerialDMSeq`** | **`ch32rv --source dmseq`、OEP** | **双方向** | **通し番号+CRC** |

## 受信とhostの番

入力は、sketchが出したフレームへのhostの答えにしか乗りません。ライブラリは常にフレームを
出しておき(出力があればデータのフレーム、なければ空のフレーム)、呼び出しのたびに加えて
SysTickの割込みで1 msごとにも郵便受けを見るので、sketchが何も呼ばなくても入力は届きます。
`available()`・`read()`は16 byteのバッファ(`CH32RV_DMSEQ_RX_BUFFER_SIZE`)から取ります。次のフレームを
置く場所がないときは受け取らず、hostが送り直すので、落ちることはありません。

## 知っておくとよいこと

- **居ないhostを待ちません。** `write()`は64 byteのバッファ(`CH32RV_DMSEQ_TX_BUFFER_SIZE`)に積んで
  すぐ戻ります。hostの答えが続いている間(最後の答えから`CH32RV_DMSEQ_PRESENT_MS`、100 ms以内。
  待たずに時計で測るだけ)を「hostが居る」とします。居ない間は、書込みも積んであった分もすぐ
  捨てます。`alive()`がどちらかを返します。
- **`begin()`の直後と、target自身が止まっていた後**(休止、halt)は、hostが答えるか
  `CH32RV_DMSEQ_GRACE_MS`(1秒)まで、居るとも居ないとも決めません。その間の書込みは積み、
  待たず、時間切れで捨てます。probeはリセットから数ms後に答え始め、OEPのprobeはstopモードの休止の
  後150〜200 msかかりました。これが無いと最初の行が欠けていました。その間`alive()`はfalseです。
- **hostが居る間にバッファがあふれたら、空くまで待ちます。** `Serial`が線の速さで待つのと
  同じで、2 msごとに1フレーム取るhostなら64 byteで約20 msです。待っている途中でhostが消えたら、
  消えたと分かった時点で待ちをやめ、残りを捨てます。居るか分からない間は待たず、残りを捨てます(印が付きます)。
- **切れた行には印が付きます。** byteを捨てた後の最初のデータのフレームにD(bit 6)を立て、フレームは
  捨てた所で切るので、hostはかけらを次の行につなげずに、ちょうどそこで行を区切れます。
- `flush()`は、hostが居る間だけ、積んだ分が出てhostが最後のデータを取るまで、hostの速さで待ちます(`Serial.flush()`が線に出し終えるまで待つのと同じ)。居ない間と、居るか分からない間は待ちません。
- 1 msごとの見回りは割込みで約4 µsです。割込み禁止の間は動きませんが、呼び出しそのものが
  処理を進めます。
- **SerialDMDATAより状態を多く持ちます。** CRCは小さなtableで計算します。
- **レジスタの番地はfamilyで違います**が、boardが`ch32-device-data`から渡すので設定は不要です。

## examples

- **HelloDMSeq** - 1秒ごとに印字し、打った文字を大文字にして返します。

## サンプルの詳しい使い方

- [HelloDMSeq](examples/HelloDMSeq/README.ja.md)：配線・操作・API の使い方と改造時の注意。
