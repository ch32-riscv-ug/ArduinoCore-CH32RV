# SerialSDI

[English](README.md)

デバッグモジュール経由のシリアル出力です。**UARTもpinも配線も要りません。**

`data0`/`data1`の2ワードはRISC-Vデバッグモジュールのabstract data registerで、
hartのアドレス空間に見えています。番地は`hartinfo.dataaddr`がハードウェア自身で
述べている事実で、**魔法の番地ではありません**。
host（同梱のch32rv、またはWCH-LinkE自身）がデバッグの線越しにこれを読みます。
**coreは一度もhaltしません。**

番地は**familyで違います**。V2系(V003/V00x)が`0xE00000F4`、V3系の多く
(V205/V407/X315/M030)が`0xE0000340`、V4系とV103が`0xE0000380`です。
boardが`CH32RV_DM_DATA0_ADDR`として渡すので**sketch側で指定するものはありません**
(出所は`ch32-device-data`の`evidence/debug_data.csv`)。

```cpp
#include <SerialSDI.h>

void setup() {
  SerialSDI.begin(115200);          // 配線が無いのでボーレートは無視されます
  SerialSDI.println("hello");
}
```

`SerialSDI` は `arduino::CH32RVSerialSDI` 型のオブジェクトで、ライブラリが 1 つだけ用意します（自分では作りません。参照を渡すときの型に使えます）。
`HardwareSerial` を継いだ `Stream` で、送るだけです（`available()`・`peek()`・`read()` は 0 / -1）。`write()`・`print()` / `printf()`・`flush()`・`end()` は `Serial` と同じです。`availableForWrite()` は送りの待ち行列の空き（host が居ない間は 0）、`if (SerialSDI)` は `begin()` が郵便受けを取ったか（host が聞いているかは `alive()`）、`setDebugOutput(true)` はここをログの出力にします（arduino-esp32 と同じ）。

## 読み方

**Arduino IDEのシリアルモニターで、そのまま読めます。** モニターの既定のAutoが、`Serial`（UART）と一緒に
SerialSDIの出力も読みます（同梱のch32rv 0.35.0から）。portは`wchlink://...`（WCH-Link）か`oep://...`（OEPのprobe）を選びます。
ch32rvが郵便受けをデバッグの線越しに直接読むので、**probeの設定は何も変えません**。

```
ch32rv monitor --source sdi                    # SerialSDIだけを読む
ch32rv monitor --source auto                   # UARTなど、ほかの経路と一緒に読む
```

LinkEのCOM port（UARTブリッジ）だけを開いても、SerialSDIの出力は出てきません。`wchlink://...`のportを選んでください。

## LinkEの転送で読む（あまりおすすめしません）

WCH-LinkE自身に転送させる、WCH純正のやり方もあります。転送を有効にすると、LinkEは受け取った文字を**自分のUSB CDC port**へ
流します。ただ、ふつうは上の「読み方」（ch32rvが直接読む）で足ります。転送は次の点で扱いにくいので、あまりおすすめしません。

- **切れやすい:** ch32rvはLinkを開くたびに（書き込みも、Autoのモニターも）転送を切ります（LinkE 2.23は、ch32rvが最初に送る
  probe情報の問い合わせで転送を止めます）。書き込むたびに入れ直しが要ります。
- **UARTが止まる:** 転送している間は、**同じCDCにUARTの出力が届きません**（UARTブリッジが止まります）。
- **IDEでは読めない:** Arduino IDE 2ではモニターのsourceを選べず、既定のAutoが開くときに転送を切ります（Autoはデバッグの線越しに
  同じ出力を読みます）。
- **使える範囲が狭い:** WCH-LinkEだけです（初代WCH-Link(CH549)にも**WCH-LinkWにも**ありません）。系列も、probeが転送する
  V003 / V00x / V103 / V20x / V30x / V317 / X035 / L103だけです（ch32rvが直接読む方法なら、ほかの系列でも読めます）。

利点は速さだけです。WCH-Linkでは、ch32rvが直接読むより約2倍速く出せます（V307で約20 KB/sと約10 KB/s。OEPのprobeは直接読んで
約28 KB/sで、転送より速く出ます）。

**それでも転送で読むとき:** 書き込んだ後に転送を有効にし、Linkを開かないモニターの`uart`で`wchlink://...`のport（またはLinkEの
COM port）を開きます（arduino-cliの`--config source=uart`、VS CodeのArduino CLI Wrapperなど）。書き込み直したら、また有効に
します。

```
ch32rv monitor sdi on                          # 転送を有効にする（書き込んだ後に）
ch32rv monitor sdi off                         # 転送を切る（LinkEのRAMの設定なので、Linkの電源を切っても消えます）
```

WCH純正のツールでも有効にできます。

| | 対応OS | |
|---|---|---|
| **WCH-LinkUtility** | **Windowsのみ** | WCH公式。**Target**メニュー → **Enable SDI Printf** |
| **MounRiver Studio 同梱のOpenOCD** | Linux / macOS / Windows | 同じくWCH純正。`openocd -f wch-riscv.cfg -c "sdi_printf enable" -c init -c exit` |
| **[wlink](https://github.com/ch32-rs/wlink)** | Linux / macOS / Windows | `wlink sdi-print enable`（`wlink flash --enable-sdi-print --watch-serial firmware.elf`で書き込みと監視をまとめられます） |

転送を有効にしたままだと、LinkEが先に文字を取るので、ch32rvの`sdi`・`auto`では読めません（ch32rvが警告
`sdi-quiet`で`ch32rv monitor sdi off`を案内します）。
**詳しくは[docs/debug-output.ja.md](../../docs/debug-output.ja.md)にあります。**

## printf()の出力先を変える

```cpp
ch32rv_set_stdout(&SerialSDI);      // printf()がprobeへ
ch32rv_set_stdout(&Serial);         // UARTへ戻す
ch32rv_set_stdout(nullptr);         // 捨てる
```

動くのは**stdioだけ**です。`Serial`という名前はコンパイル時に決まるので追随せず、
`Serial.println()`はこれまでどおりの出力先に出ます。

## 知っておくとよいこと

- **居ないhostを待ちません。** ベンダ実装はprobeがフレームを取るまで無限に待ちますが、こちらは
  32 byteのバッファ(`CH32RV_SDI_TX_BUFFER_SIZE`)に積んですぐ戻ります。probeが前のフレームを取ったら
  次を置きます(呼び出しのたびと、SysTickの割込みで1 msごとに見ます)。hostは答えを返さないので、
  置いたものを`CH32RV_SDI_PRESENT_MS`(100 ms)以内に取っている間を「居る」とします。居ない間は
  書込みをすぐ捨て、後から来たprobeのために改行1文字のフレームを置いておきます(取られたことでprobeに気づくため。空の行が1行出ます)。捨てて途中で切れた行の残りは読み飛ばすので、hostが読むのは行の頭からです。`alive()`がどちらかを
  返します。
- **`begin()`の直後と、target自身が止まっていた後**(休止、halt)は、hostが答えるか
  `CH32RV_SDI_GRACE_MS`(1秒)(送るものがある間で数えて)まで、居るとも居ないとも決めません。その間の書込みは積み、
  待たず、時間切れで捨てます。probeはリセットから数ms後に答え始め、OEPのprobeはstopモードの休止の
  後150〜200 msかかりました。これが無いと最初の行が欠けていました。その間`alive()`はfalseです。
- **probeが取っている間にバッファがあふれたら、空くまで待ちます。** `Serial`が線の速さで待つのと
  同じです。途中でprobeが消えたら、残りを捨てます。居るか分からない間は待たず、残りと、まだバッファに
  あるその行の頭を捨てます。
- `flush()`は、hostが居る間だけ、積んだ分が出てhostが最後のデータを取るまで、hostの速さで待ちます(`Serial.flush()`が線に出し終えるまで待つのと同じ)。居ない間と、居るか分からない間は待ちません。
- debug moduleが有効でない間(WCH-LinkEはセッションの外で手放します)は、書いても残らず0に読め、
  フレームを取られたように見えます。ライブラリは置いた直後に読み返し、0なら「hostが居ない」と
  みなします。
- **送信専用です。** プロトコルにはhost→target方向もありますが、このライブラリは受けないので
  `read()`は常に-1を返します。
- 1フレーム7バイトで、速くはありません。大量出力でUARTを置き換えるものではありません。捨てたことに
  印は付きません。
- includeすると、使わなくてもinstanceとvtableがlink対象になります。

## examples

- **HelloSDI** — 最小の出力。host側のコマンドも冒頭に書いてあります。
- **PrintfToSDI** — `printf()`をprobe側へ移し、また戻します。

## サンプルの詳しい使い方

- [HelloSDI](examples/HelloSDI/README.ja.md)：配線・操作・API の使い方と改造時の注意。
- [PrintfToSDI](examples/PrintfToSDI/README.ja.md)：配線・操作・API の使い方と改造時の注意。
