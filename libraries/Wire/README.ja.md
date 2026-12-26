# Wire (I2C)

[English](README.md)

CH32 の I2C ペリフェラルを使う master/slave 実装です。端子は ESP32 と同じ形で
指定します: `Wire.begin(sda, scl)`、`Wire.begin(sda, scl, 400000)`。
ライブラリには `TwoWire *`(`&Wire`)で渡し、`SoftWire` もそこへ渡せます。
`TwoWire` は `Stream` で、`requestFrom()` で受けたバイトと target の `onReceive()` に来たバイトを、Arduino の Wire と同じく `available()`・`read()`・`peek()` で読みます(`flush()` は何もしません)。

```cpp
#include <Wire.h>

void setup() {
  Wire.begin(SDA, SCL);           // 実際に配線した端子を書く
  Wire.beginTransmission(0x3C);
  Wire.write(0x00);
  if (Wire.endTransmission() == 0) {
    // デバイスが応答した
  }
}
```

`Wire`・`Wire1` は `arduino::CH32RVTwoWire` 型（`TwoWire` を継いだもの。`TwoWire` は `TwoWire.h` にあり、`Wire.h` と `SoftWire.h` が読み込む）のオブジェクトで、ライブラリが I2C1・I2C2 に用意します。自分では作らず、これらを使います。

## どの端子を使うか

指定した端子を route に持つ、空いている I2C が割り当てられます。名前と I2C の番号は
結び付いていません(`Wire` に I2C2 の端子、`Wire1` に I2C1 の端子を渡してもかまいません)。
`peripheral()` で、実際に使っている I2C の番号が分かります(開いていなければ 0)。

`Wire.begin()` のように端子を省略した場合は救済として、既定の端子で開きます。
`Wire` は、ボードで有効な I2C のうち自分の端子を持つ最初のもの(ボードメニューの
I2C1・I2C2 で端子を選んだものはその端子、Auto なら既定の route)、`Wire1` はもう 1 つです。
H417 以外の系列では番号順と同じです。H417 は I2C1 に系列全体の既定 route が無い
(PB8 / PB9 は SWD、PB6 / PB7 は無いパッケージがある)ので、`Wire` が I2C2、
`Wire1` が I2C1 になり、`Wire1` は `begin(sda, scl)` で端子を指定します。

`SDA` と `SCL` は `Wire` の既定 route(データシートどおり)を指します。
系列ごとに違うので、分からなければ表示させてください。

```cpp
Serial.print(SCL); Serial.print(' '); Serial.println(SDA);
```

**既定 route が全パッケージで bond されているとは限りません。** CH32X033/X035 では
PA10/PA11 ですが、この pair を外へ出していないパッケージもあります。
ボード側に無い場合は移動させます。

```cpp
Wire.setRoute(2);                 // データシートのroute番号
Wire.setPins(PC17, PC16);         // 端子で指定してもよい(SDA, SCL)
```

どちらも、存在しない route なら**何も変えずに `false`**を返します。
`setPins()` は ESP32 と同じく SDA が先です。**別 route の SDA と SCL を混ぜた場合も拒否**します。
ハードウェアはペリフェラルごと移動するものであり、
X035 のいくつかの route は**同じ端子で SCL と SDA が入れ替わる**ので、
順序は意味を持ちますし、実際に検査しています。

`begin()` のあとに呼ぶと、古い端子を入力に戻してから新しい端子で開き直します。

## SoftWire(任意の 2 端子の I2C)

ハードウェアの I2C は route が名指す端子にしか出せません。小さい部品ではその端子が
bond されていない、あるいは別の用途で埋まっていることがよくあります。
`SoftWire` は任意の 2 端子で bit-bang する controller(と target)で、`Wire` と同じ `TwoWire` なので、
`TwoWire *` を取るライブラリがそのまま受け取れます。同じ `<Wire.h>`(または `<SoftWire.h>`)で使えます。

```cpp
#include <Wire.h>

SoftWire bus(PA1, PA2);           // SDA, SCL
Adafruit_Something device(&bus);
```

- **ソフトかハードかは、クラスで決めます。** `Wire.begin(sda, scl)` はハードウェアの
  I2C だけを選び、route に無い端子なら `false` を返します。黙ってソフトに切り替えることはしません。
- 両端子を `OUTPUT_OPENDRAIN` にします(X033 / X035 は GPIO にオープンドレインが無いので、
  入力と出力 Low の切り替えで同じことをします)。**プルアップは必要です。**
- クロックストレッチを待ちます。`endTransmission()` の戻り値と timeout API は `Wire` と同じです。
- `setClock()` のクロックを、CPU と線が許す所まで保ちます。半周期ごとに締め切りの時刻まで待つので、端子の書き込みと SCL の立ち上がりの時間は待ちの中に吸収されます。弱いプルアップでは、20 / 50 kHz はどれも 1 % 以内です。上限は X035 で約 74 kHz(オープンドレインを真似るため)、V006 で約 110 kHz、V003 で約 158 kHz、V103 で約 206 kHz、V205 で約 429 kHz、V203 で約 556 kHz、H417 で約 1.08 MHz。上限より速くは頼んでも上限で動き、頼んだより速くはなりません。`getClock()` は指定した値を返します。
- **slave(target)にもなります。** `bus.begin(0x42)`(または `bus.begin(0x42, sda, scl, 0)`)で 0x42 に応え
  (10 ビットのアドレス `0x2A5 | WIRE_10BIT` も、`setGeneralCall(true)` でアドレス 0 も)、
  契約は `Wire` の target と同じです: STOP のあと(register read では repeated START で `onRequest()` より先)に `onReceive(count)`、
  読みのアドレスで `onRequest()`、書いた分より多く読まれたら 0xFF、バッファより長い書き込みは頭を残します。
  START(SDA の立ち下がり、`attachInterrupt()`)で入った割り込みが、STOP まで両方の線を見て controller のクロックを追います:
  SCL の立ち上がりで SDA を読み、SCL が High の間の SDA の変化が repeated START / STOP です。次の Low で SDA に何をするか
  (ACK、手放す、送る次のビット)はその前の High の間に決めておき、立ち下がりを見たらすぐ書きます。コールバックの所
  (読みのアドレスの `onRequest()`、repeated START で払う `onReceive()`)では**終わるまで SCL を Low に握ります**
  (クロックストレッチ)。コールバックは時間を掛けてよく、controller はストレッチを待つ必要があります。
  間に合う必要があるのは、START の割り込みが最初のビットの Low が終わるまで(100 kHz で約 10 µs)と、
  各 Low で立ち下がりを見てから 1 回の書き込みが SCL の立ち上がりまでです。そのためビットのループは RAM で動きます
  (約 0.5 KB)。100 kHz の controller(Low は 5.5 µs)では、書き込みは立ち下がりから
  V003(24 MHz)で 2.0〜3.7 µs、X035(48 MHz)で 3.1〜4.0 µs。
  見積もりの上限は X035・V003 とも 100 kHz 台で、400 kHz は無理です。**バスが動いている間(ほかの target の転送も)
  CPU はその割り込みの中にいます。**同じか高い優先度の割り込みがその間に走るとビットを落とすことがあります。
  SCL は割り込みを使わないので、SDA と SCL が同じ EXTI の線(同じビット番号)でもかまいません。SDA の線は target が使います
  (自分の `attachInterrupt()` を重ねない)。target と EXTI の処理は `begin(address)` を呼ぶスケッチだけにリンクされます。
- **役割は 1 つずつです。** `Wire` と違い、target として始めた `SoftWire` は controller を兼ねません。
  `begin()` で controller に戻すまで `endTransmission()` は 4、`requestFrom()` は 0 です(自分の START を
  自分の割り込みが追ってしまうため)。multi-master の arbitration もありません。
- 10 ビットのアドレスと SMBus の PEC は `Wire` と同じです(下)。10 ビットのアドレスか general call の target は、別のループ
  (flash で動く。`WIRE_10BIT` を書くか `setGeneralCall()` を呼ぶスケッチだけにリンク)で線を追います。7 ビットだけの target は
  上の RAM のループのままです。flash の待ちのある石では遅くなるので、バスは 50 kHz までにしてください。
- **SDA を握ったままの target**(バイトの途中で切られた)は、START の前ごとに SDA が Low の間 SCL を最大 9 回打って
  離させます(`Wire` が失敗した転送のあとに行う bus clear と同じ)。
- `setRoute()` はありません(ハードウェアだけの機能です)。`peripheral()` は 0 を返します。`clearBus()` は `Wire` と同じ手順でバスを解放します。
- バッファは `Wire` と同じ `CH32RV_WIRE_BUFFER_SIZE`(既定 32)です。
- 開いていないバスへの `endTransmission()` は、`Wire` と同じく 4 を返します(自動では `begin()` しません)。

### ボードメニューで Wire をソフトにする

ボードメニューの**I2C1**(I2C2)で**Software**を選ぶと、その I2C に当たる名前
(`Wire`、`Wire1`)が `SoftWire` になります。`begin()` はその I2C の既定 route の端子を使い、
`begin(sda, scl)` は任意の端子を受けます。ハードウェア I2C のコードは link されません。
グローバルの `Wire` を直接使うライブラリを、ハードウェア I2C の使えない基板で動かすためのものです。
このとき `Wire.setRoute()` などハードウェアだけの関数はコンパイルエラーになります。

## 知っておくとよいこと

- **プルアップは利用者側の責任です。** コアは端子をオープンドレインにしますが、
  内蔵プルアップは I2C には弱すぎます。モジュール側に無ければ各線に 4.7k を
  3V3 へ入れてください。無いと全転送がタイムアウトします。
- **I2C が使えないことのある X035 があります。** データシートは、ロット番号の後ろから
  5 桁目が 0 の CH32X035 / X033 では I2C が使えない(ADC の ch3・7・11・15 も)としています。
  そのロットの C8T6 では、PA10 / PA11 で I2C を有効にすると SDA が high のままになり、
  どの相手も ACK できず、`endTransmission()` は 2(アドレス NACK)を返しました。
  同じロットの F8U6 では、PC16 / PC17(route 2)の I2C が通りました。使う前に刻印を確かめてください。
- **すべての待ちに上限があります。** `CH32RV_WIRE_TIMEOUT_US`(既定 25ms)で
  各ステップを打ち切るので、バスが固まってもスケッチは止まりません。
  `endTransmission()` の戻り値は 5=タイムアウト、2=アドレス NACK、
  3=データ NACK、1=書きすぎ、4=開いていないバス・ほかの controller に毎回バスを取られた(下)、0=成功です。
- **バッファは 32 バイト**(AVR と同じ)。超えると切り捨てて 1 を返します。
  `-DCH32RV_WIRE_BUFFER_SIZE=128` で増やせますが、
  送受信の両方が、インスタンスごとに増えます。
- **スレーブモードは割り込み駆動です**(`Wire` も `SoftWire` も)。`begin(address)` でスレーブを選び、
  `onReceive()` と `onRequest()` のコールバックは割り込み context で呼ばれます。
- **`Wire` は controller と target を兼ねます。** `Wire.begin(0x42)` のあとも `beginTransmission()` /
  `endTransmission()` / `requestFrom()` が使えます。転送はバスが空くのを待ち(その間にこの target へ来た転送には
  応えます)、バスを取り、終わると target の待ち受けに戻ります。待ちの上限はバスのタイムアウトです。
  `endTransmission()` のために組み立て中のメッセージは `onRequest()` で壊れません(target の返事は別のバッファ)。
  受信のバッファは共有なので、`requestFrom()` で受けたバイトは、ほかの controller がこの target に書く前に読んでください
  (`onReceive()` のメッセージで置き換わります)。
- **multi-master。** arbitration に負けた転送(転送の途中でほかの controller の START・STOP を見た、自分の START が
  出る前に target として呼ばれた、も同じ)はバスを手放し、空くのを待って最初からやり直します。やり直しは
  `CH32RV_WIRE_ARBITRATION_RETRIES`(3)回までで、それでも負ければ `endTransmission()` は 4(AVR の「その他のエラー」)、
  `requestFrom()` は 0 です。AVR・arduino-esp32・STM32duino は最初の負けを 4 で返し、やり直しはスケッチに任せます。
  BUSY が残っただけに見えるバスは、両方の線が 100 µs 続けて High のときだけ reset します(ほかの controller の転送を
  取り違えないため)。
- **10 ビットのアドレス**: `Wire.beginTransmission(0x2A5 | WIRE_10BIT)`、`Wire.requestFrom(0x2A5 | WIRE_10BIT, n)`、
  target は `Wire.begin(0x2A5 | WIRE_10BIT)`。線の上はヘッダー 11110 + ビット 9:8 + W、下位バイト、読みは repeated START と
  ヘッダー + R。target への 10 ビットの読み(アドレスだけの書き込みを折り返したもの)では `onReceive(0)` を呼びません。
  `WIRE_10BIT` は controller の 10 ビットのコードと同じ所で定義した定数で、名前を書いたスケッチだけにそのコードが
  リンクされます。コンパイル時の定数ではありません(`constexpr` や `case` のラベルには使えません)。
- **general call**: `Wire.setGeneralCall(true)` で target がアドレス 0 にも応え、そのバイトは普通の書き込みと同じく
  `onReceive()` に来ます。controller からは `beginTransmission(0)` で送れます。`getGeneralCall()` で今の設定を読めます。
- **SMBus の PEC**: `Wire.setPEC(true)` で、STOP で終わる書き込みの後ろに取引全体(アドレスのバイトを含む)の
  CRC-8(x^8 + x^2 + x + 1)を付け、`requestFrom(address, n)` は n バイトの後ろのデバイスの PEC も読みます。合わなければ
  0 を返し、何も読めません。`endTransmission(false)` で終えた書き込みは、その CRC を続く読みに持ち越します
  (SMBus の read バイト / word)。ソフトウェアで計算し、`Wire` も `SoftWire` も同じです。`setPEC()` を呼ぶスケッチだけに
  リンクされます。target が返す PEC には `TwoWire::pec(crc, data, len)` を使えます。`getPEC()` で今の設定を読めます。
- **DMA は使いません。** 転送はバッファの 32 バイトまでで、controller はポーリング、target は割り込みです。
- **スレーブはバスのオブジェクトで始めます**(`Wire.begin(0x42)`)。`TwoWire *` 越しには呼べません。
  `begin(address)` は `Wire` と `SoftWire` のクラスのもので、`TwoWire` にはありません。呼ばないスケッチには
  スレーブの割り込みの処理がリンクされません(V003 で controller だけの `Wire` のスケッチは 3364 B、644 B 小さい)。
  `TwoWire` が ArduinoCore-API の `HardwareI2C` から派生しないのも同じ理由です。
- **名前は `Wire`、`Wire1` の順**で、ボードで有効な(メニューで Off にしていない)
  I2C の数だけあります。無い名前を使うとコンパイルエラーになります。
- タイムアウトは 25ms で、`endTransmission()` は 5 を返します。**既定で有効**です
  (AVR は既定で無効で、バスが固まるとスケッチが永久に止まります)。
  `setWireTimeout(us)` で変更、`setWireTimeout(0)` で無効。arduino-esp32 と同じミリ秒の
  `setTimeOut(ms)` / `getTimeOut()` もあり、同じ設定を読み書きします。
  `getWireTimeoutFlag()` は sticky で、`clearWireTimeoutFlag()` まで残ります。
  タイムアウト後はどちらにせよペリフェラルをリセットするので、
  `reset_with_timeout` は受け取るだけで挙動を変えません。
- **target が SDA を Low に握ったまま**(reset やクロックの途切れでバイトの途中で切られた)
  だと、以後の転送はすべて失敗し、このペリフェラルを reset しても直りません
  (握っているのは相手です)。`Wire.clearBus()` はスレーブが離すまで SCL を最大 9 回打ち、
  STOP を出して、両方の線が High なら `true` を返します。controller は、転送が
  NACK 以外で失敗し、ペリフェラルを reset したあと SDA が Low・SCL が High のとき、これを
  自分で行います(そのバスはもう使えず、I2C の仕様の bus clear が戻し方です。パルスは
  `setClock()` より速くせず、最も速くて 100 kHz)。起動時に握られていたバスには自分で
  呼んでください。`begin()` の前でも後でも使え、開いていたバスは元の状態で
  開き直します。線は内蔵プルアップで解放し、SCL を High に駆動することはないので、
  クロックストレッチするスレーブは待ちます(`CH32RV_WIRE_CLEAR_STRETCH_US`、1 パルス 1 ms)。
- クロックは `setClock(100000)` で標準モード、それより速い値で fast mode(2:1)。一番遅いのは 12 ビットの CCR に入る値(I2C のクロックが 100 MHz で約 12 kHz、24 MHz で約 2.9 kHz)です。`setClock()` は arduino-esp32 と同じく `bool` を返し、0 とそれより遅い値には `false` を返して今の速さを保ちます(設定すると頼んだより速くなるため)。周辺回路の出せる一番速い速さより速い値は、その一番速い速さで動きます。SoftWire が断るのは 0 だけです。どちらも、設定した速さより速くはなりません。マスターは新しいクロックを次の取引から使います。マスターは SCL が High になったのを見てから High の時間を数えるので、立ち上がりが遅い(プルアップが弱い)と周期が延びます(弱いプルアップだけでは、400 kHz が 330〜394 kHz)。RM の I2C は標準モード(100 kHz)と高速モード(400 kHz)です。それより速い値も設定はできるので頼まれたとおりにしますが、石と線で動くかは約束しません: 1 MHz を頼むと 0.55〜0.96 MHz で動き、3.4 MHz を頼むと V006・V103・V203・V205・X035・H417 では転送がすべて時間切れ(5)になります(V003 は 2 MHz で動く)。
- **H417 のハードの I2C は、プルアップの弱い線で規格外のクロックを出すことがあります。** 45 kΩのプルアップだけ(20〜100 kHz)では、取引の約 1 割で、SCL の High が 20〜80 ns しかないクロックが混ざります(前後の Low は普通の長さ。1 を送るビットに多い。I2C の FREQ・TRISE では変わらない)。受け手によっては余分なクロックと数え、アドレスやデータを取り違えます(`endTransmission()` は 2・3・5 を返す)。H41x の端子にはオープンドレインのまま内蔵のプルアップを付ける設定が無いので、2.2〜4.7 kΩの外付けのプルアップを付けて使ってください。同じ線でも SoftWire は通ります。

## 例

- **I2CScanner** — 応答するデバイスを列挙します。
  プルアップが無くてタイムアウトした場合は、そうと分かる表示をします。
- **SoftI2CScanner** — 同じことを `SoftWire` で、選んだ 2 端子に対して行います。
- **I2COledSH1106** — SH1106（128×64 の OLED）に、Wire だけで文字とカウンタを出します。
- **I2COledSH1106U8g2** — 同じ表示を U8g2 のライブラリで（フォント・図形。U8g2 は同梱しません）。
- **I2COledSH1106TinyGFX** — 同じ表示を TinyGFX のライブラリで（内蔵の文字のフォントと図形。V003 にも入る。TinyGFX は同梱しません）。

## 例の詳しい使い方

- [I2CScanner](examples/I2CScanner/README.ja.md)：配線・操作・API の使い方と改造時の注意。
- [SoftI2CScanner](examples/SoftI2CScanner/README.ja.md)：`SoftWire` で任意の 2 端子を走査します。
- [I2COledSH1106](examples/I2COledSH1106/README.ja.md)：表示のライブラリ無しで SH1106 の OLED を動かします（WeAct X035 ではデバッグの端子で）。
- [I2COledSH1106U8g2](examples/I2COledSH1106U8g2/README.ja.md)：同じことを U8g2 で（版は sketch.yaml に固定）。
- [I2COledSH1106TinyGFX](examples/I2COledSH1106TinyGFX/README.ja.md)：同じことを TinyGFX で（版は sketch.yaml に固定）。
- [I2CRegisterRead](examples/I2CRegisterRead/README.ja.md): レジスタを選んで読み、書き込みエラーと受信長を確認します。
- [I2CSlaveRegister](examples/I2CSlaveRegister/README.ja.md): 短い割り込みコールバックで小さなレジスタを公開します。
- [I2CTimeoutRecovery](examples/I2CTimeoutRecovery/README.ja.md): NACK とタイムアウトを区別し、明示的な操作でバスを復旧します。
- [I2CEeprom](examples/I2CEeprom/README.ja.md): 24C02 型の EEPROM にページ単位で書き、ACK のポーリングで書き込み時間を待って読み戻します。
- [SoftI2CRegisterRead](examples/SoftI2CRegisterRead/README.ja.md): `SoftWire` で、どの 2 本の端子でもレジスタを読みます。
