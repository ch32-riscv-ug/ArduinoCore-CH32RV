# SPI

[English](README.md)

CH32 の SPI ペリフェラルを使う実装(ポーリング)です。controller のほか、そう頼んだ transaction では peripheral(スレーブ)になります(下)。
端子は `SPI.begin(sck, miso, mosi, ss)` で指定します。
チップセレクトは他の Arduino コアと同じく**ただの GPIO**です。

```cpp
#include <SPI.h>

void setup() {
  pinMode(SS, OUTPUT);
  digitalWrite(SS, HIGH);
  SPI.begin(SCK, MISO, MOSI, SS);   // 実際に配線した端子を書く

  SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  digitalWrite(SS, LOW);
  uint8_t reply = SPI.transfer(0x9F);
  digitalWrite(SS, HIGH);
  SPI.endTransaction();
}
```

## どの端子を使うか

指定した端子を route に持つ、空いている SPI が割り当てられます。名前と SPI の番号は
結び付いていません。`peripheral()` で、実際に使っている SPI の番号が分かります。

`SPI.begin()` のように端子を省略した場合は救済として、ボードで有効な SPI の
何番目かに当たるもの(`SPI` は 1 つ目、`SPI1` は 2 つ目、`SPI2` は 3 つ目)を既定の端子で
開きます。ボードメニューの SPI1〜SPI3 で端子を選んだものはその端子、Auto なら既定の route です。

`SCK` / `MISO` / `MOSI` が 1 本目の SPI の既定 route です。
`SS` は device-data が NSS 端子を持っている系列でのみ定義されます。
ドライバは NSS を使いませんが(CS は GPIO なので)、配線図に出てくるのはこの端子です。

移動させるとき:

```cpp
SPI.setRoute(1);
SPI.setPins(PB3, PB4, PB5);       // SCK, MISO, MOSI。すべて同じrouteから
```

存在しない route なら**何も変えずに `false`**。
`setPins()` は 3 本が同じ route に属さない場合も拒否します。

## SoftSPI(任意の 3 端子の SPI)

ハードウェアの SPI は route が名指す端子にしか出せません。`SoftSPI` は任意の 3 端子で
bit-bang する controller で、`SPI` と同じ `SPIClass` なので、`SPIClass *` を取るライブラリが
そのまま受け取れます。同じ `<SPI.h>`(または `<SoftSPI.h>`)で使えます。

```cpp
#include <SPI.h>

SoftSPI bus(PA1, PA4, PA2);       // SCK, MISO, MOSI (SPI.begin()の順)
Adafruit_Something device(&bus);
```

- **ソフトかハードかは、クラスで決めます。** `SPI.begin(sck, miso, mosi)` はハードウェアの
  SPI だけを選び、route に無い端子なら `false` を返します。
- MISO は `NOT_A_PIN`(`begin()` なら-1)にでき、書き込み専用のバスになります(`transfer()` は 0 を返す)。
- **クロック周波数を持ちません。** `SPISettings` の周波数は受け取って無視します。速度を変えるのは
  `setHalfPeriodUs()`(半周期の**下限**)だけです。
- 4 つのモードと `MSBFIRST` / `LSBFIRST` に対応します。`transfer16()` / `transfer32()` は
  `SPI` と同じく、`LSBFIRST` では下位バイトから送ります。
- CS はありません(`SPI` と同じく普通の GPIO です)。`SPI` と同じく、そう頼んだ transaction では peripheral になります(下)。
  SCK をポーリングで追うので、controller のクロックの半周期より長い割り込みが入るとビットを落とします。
  `setRoute()` はありません。`peripheral()` は 0 を返します。

### SoftSPISlave(チップセレクトで区切るスレーブ、任意の端子)

`SoftSPISlave` は[CH32RVSPISlave](../CH32RVSPISlave/README.ja.md)と同じ API を任意の 4 端子で動かします:
`begin(sck, miso, mosi, cs, mode, order)`、`queue()`、`poll()` / `onTransfer()`、`transfer()`、`setFill()`、
`missed()`、`overruns()`。

```cpp
#include <SPI.h>                  // または <SoftSPISlave.h>

SoftSPISlave slave;
static uint8_t tx[4] = {0xA5, 1, 2, 3}, rx[4];

void setup() {
  slave.begin(PC5, PC7, PC6, PC4);      // SCK, MISO, MOSI, CS
  slave.queue(tx, rx, sizeof rx);       // 次のチップセレクトに備える
}

void loop() {
  SoftSPISlave::Result r;
  if (slave.poll(r)) {                  // r.length バイト(整数バイト)がクロックされた
    slave.queue(tx, rx, sizeof rx);
  }
}
```

- **1 ビットが 1 回の割り込みです。** CS は両方の縁、SCK はそのモードがサンプルする縁で端子変化の割り込みを取り、
  MOSI を読んで MISO に次のビットを出します。どれも縁からクロックの半周期のうちに走る必要があり、controller は
  CS が下がってから最初のクロックまでと、最後のクロックから CS が上がるまでに同じだけ空ける必要があります。
  縁を落とすと、クロックが整数バイトにならないチップセレクトとして `overruns()` に数えます。
- **SCK と CS は別の EXTI の線に**(端子のビット番号。PA1 と PB1 は同じ線 1。`begin()` は `false`)。
  その線はスレーブが使います。MISO は-1(受信だけ)、MOSI は-1(送信だけ)にできます。
- MISO は CS が Low の間だけ駆動するので、ほかの機器とバスを共有できます。

### ボードメニューで SPI をソフトにする

ボードメニューの**SPI1**(SPI2、SPI3)で**Software**を選ぶと、その SPI に当たる名前
(`SPI`、`SPI1`、`SPI2`)が `SoftSPI` になります。`begin()` はその SPI の既定 route の端子を使い、
`begin(sck, miso, mosi)` は任意の端子を受けます。ハードウェア SPI のコードは link されません。
グローバルの `SPI` を直接使うライブラリを、ハードウェア SPI の使えない基板で動かすためのものです。

## UsartSPI(USART の SPI)

`UsartSPI`(`<UsartSPI.h>`)は、USART の同期モードを SPI のコントローラーにします(AVR の「USART の SPI モード」と同じ考え)。
USART の route の CK が SCK、TX が MOSI、RX が MISO です。SPI のペリフェラルが埋まっているとき、またはその端子が
パッケージに出ていないときに、もう 1 つのハードウェアのバスとして使えます。`SPIClass` の派生なので、
`SPIClass *` を受けるライブラリにそのまま渡せます。

```cpp
#include <UsartSPI.h>

UsartSPI bus(Serial1);            // Serial1のUSARTとroute: CK、RX、TX
bus.begin();                      // またはbus.begin(sck, miso, mosi)
bus.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
```

`begin(sck, miso, mosi)` の MISO と MOSI はその Serial の route(RX と TX)を選び、SCK はその route の CK でなければなりません。
クロックは SPISettings の値以下に丸め、上限は USART のクロック÷16 です(実際の値は `clockHz()`、閉じている間は 0)。USART は下位ビットから送るので、
MSBFIRST はライブラリがビットを反転します。ペリフェラルのモード(SPI_PERIPHERAL)はありません。
開いている間、その Serial は UART ではありません(`bus.end()` の後の `Serial1.begin()` で戻ります)。
CK の端子は variant の `CH32RV_SERIALn_CK_ROUTES` にあります。V00x・M007 には同期モードが無く(CTLR2 に CLKEN が無い)、
`begin()` が false を返します。下の層は `Serial.beginSynchronous()`・`transferSynchronous()`・`endSynchronous()` です。

## `SPIClass`

`SPIClass` はこのライブラリのクラス(`<SPIClass.h>`)で、ハードウェアのバス(`CH32RVSPIClass`)と
`SoftSPI`、`UsartSPI` の共通の型です。ArduinoCore-API の `typedef HardwareSPI SPIClass` ではないので、
`class SPIClass;` の前方宣言が通ります。`SPI` の型は `CH32RVSPIClass` なので、
`extern SPIClass SPI;` や、ESP32 の `SPIClass spi(bus)` の書き方は通りません。

## バッファの転送と非同期の転送(DMA)

`transfer(buf, n)`、`transferBytes(out, in, n)`、`writeBytes(out, n)`(ESP32 の名前)は、
ハードウェアのバスでは、データレジスタを直接回す 1 本のループで送ります。送るだけ
(`writeBytes`、`transferBytes` の `in` が null)のときは、次のバイトをすぐ入れるので、バイトの間が空きません。
`SPIClass *` で受け取るライブラリ(表示器のドライバなど)にも効きます。
`readBytes(in, n)` は、`0xFF` を送りながら `n` バイト受けます(`transferBytes(nullptr, in, n)` と同じバイト)。ハードウェアのバスでは 16 バイトから DMA で受け、受け終わるまで待ちます(V203 で 4096 バイト、36 MHz で 913 µs。`transferBytes` のループは 2116 µs)。peripheral モード、3 線、DMA のチャネルがほかの利用者にあるときは `transferBytes` と同じループで受けます。受信だけのモード(RXONLY)は使いません。クロックが止まらないので、止めるのが遅れると相手に余分なクロックが出るためです。DMA のコードは `readBytes()` を呼ぶスケッチだけにリンクされます。
1 語だけ送って受け取りを捨てるときは `write()` / `write16()` / `write32()`(ESP32 の名前。`transfer()` / `transfer16()` / `transfer32()` の戻り値を捨てる形)です。

`transferAsync()`(arduino-pico の名前)は、DMA で送ってすぐ戻ります。転送のあいだもスケッチは動きます:

```cpp
SPI.beginTransaction(SPISettings(36000000, MSBFIRST, SPI_MODE0));
digitalWrite(CS, LOW);
SPI.transferAsync(pixels, nullptr, sizeof pixels);   // false: 始まらなかった
// ... 次の行を描く ...
while (!SPI.finishedAsync()) {}                       // 終わるとDMAのチャネルを返す
digitalWrite(CS, HIGH);
SPI.endTransaction();
```

- `send` が null なら `0xFF` を送り、`recv` が null なら受けたものを捨てます。`finishedAsync()` が `true` を返すまで、
  2 つのバッファを変えず、そのバスでほかの転送をしないでください。
- `false` になるのは、バスが閉じている・peripheral モード・転送中、または、この SPI の DMA チャネルを
  ほかの利用者(`HardwareSerial` の DMA バッファなど)が持っているときです。V20x の SPI1 は USART3 と
  同じチャネルです。チャネルは `transferAsync()` から終わりまでだけ借ります。
- 1 回で 65535 バイトを超えると、何回かに分けて送ります。次の回は、前の回の終わりを見た
  `finishedAsync()` が始めます。
- `abortAsync()` は、線の上のバイトを送り終えたところで止めます。
- `SoftSPI` の `transferAsync()` は、戻る前に送り終えます(DMA が無い)。メニューで SPI を Software にしても、
  同じスケッチがそのまま動きます。
- DMA のコードは `transferAsync()` を呼ぶスケッチだけにリンクされます。

V203(144 MHz)で 4096 バイトを送った時間:

| SCK | 1 バイトずつ `transfer()` | `writeBytes` | `transferBytes`(送受信) | `transferAsync` |
|---|---|---|---|---|
| 18 MHz | 3707 µs | 1823 µs | 3018 µs | 1823 µs |
| 36 MHz | 2802 µs | 915 µs | 2116 µs | 913 µs(送受信も同じ) |

LVGL の flush は、`transferAsync()` で送り、`lv_display_set_flush_wait_cb()` で `finishedAsync()` を待つ形にできます。

## CRC(setCRC / transferCRC)

SPI の中の CRC の回路を使います(Arduino に相当するものはありません)。8 ビットの枠の CRC-8 で、MSB から、反転なし、初期値 0 です:

```cpp
SPI.setCRC(0x07);                       // 多項式(0で外す)
digitalWrite(cs, LOW);
bool ok = SPI.transferCRC(buf, n);      // nバイトの後にCRCを1バイト。返ってきたCRCが合えばtrue
digitalWrite(cs, HIGH);
uint8_t sent = SPI.crcSent(), got = SPI.crcReceived();
```

- `transferCRC()` は `transfer(buf, n)` と同じく送受信し、続けて送ったバイトの CRC を送ります。そのとき返ってきたバイトを、
  受け取ったバイトの CRC と SPI が比べます。ほかの転送には影響しません。
- SoftSPI にはありません。

## 3 線(setThreeWire / receive)

データ線 1 本で送受信する半二重の形です(ESP-IDF の SPI_DEVICE_3WIRE。Arduino に相当するものはありません)。線は MOSI の端子です:

```cpp
SPI.setThreeWire(true);
digitalWrite(cs, LOW);
SPI.transfer(cmd, 2);        // 送るだけ(戻り値は0)
SPI.receive(reply, 4);       // 線の向きを変えて、ちょうど4バイトのクロックで受ける
digitalWrite(cs, HIGH);
SPI.setThreeWire(false);
```

- `receive()` は線を放してから SCK の 4 周期待ち(ターンアラウンド)、頼んだバイト数でクロックを止めます(割り込みを止めて数える)。
- `threeWire()` で今 3 線かどうかを読めます。
- 3 線の間の `transferAsync()` は送るだけです(受け取りのバッファを渡すと false)。SoftSPI にはありません。

## ハードウェアのチップセレクト(setHwCs)

arduino-esp32 の `SPI.setHwCs(true)` と同じく、SPI がその経路の NSS の端子を自分で動かします:

```cpp
SPI.begin(PA5, PA6, PA7, PA4);   // ssは経路のNSSの端子(省略すると経路のNSS)
SPI.setHwCs(true);
SPI.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));   // ここでNSSがLow
SPI.transfer(buf, n);
SPI.endTransaction();                                              // 最後のバイトを送ってからHigh
```

- NSS は `beginTransaction()` から `endTransaction()` まで Low です(SPE の入り切り)。トランザクションを使わない転送では、
  `begin()` から Low のままです。ESP32 は転送ごとに上げ下げするので、そこは違います。
- 使えるのは経路の NSS の端子だけです(variant の `CH32RV_SPIn_NSS_PADS`)。`ss` が別の端子のときや、経路に NSS が無い
  系列(X033 / X035)では効かず、`hwCs()` が `false` です。
- コードは `setHwCs()` を呼ぶスケッチだけにリンクされます。バスに残るのは判定と端子の番号だけです(V003 で SPI を使う
  スケッチが 24 B 増える)。

## 知っておくとよいこと

- **クロックは切り上げず、必ず切り下げます。** 48MHz の部品で
  `SPISettings(1000000, ...)` と書くと 750kHz になります。
  分周は 2 のべき乗しか作れず、**上振れはデバイスを壊す側の誤差**だからです。
- **`begin()` が MISO をプルアップします。** 未接続でもノイズではなく `0xFF` が
  読めるので、「デバイスが居ない」が「たまに化ける」に見えません。
- **`transfer16()` は 8bit×2 で送ります**(ビット順は尊重します)。
  16bit フレームへ切り替えないので、`transfer()` と混ぜても設定が半端になりません。
- **`usingInterrupt()` は何もしません**(`notUsingInterrupt()`、`attachInterrupt()`、`detachInterrupt()` も)。この実装は割り込みからバスを触らないので
  守るべき共有状態がありません。スケッチが自分の ISR から SPI を使う場合は、
  スケッチ側で面倒を見る必要があります。
- **ArduinoCore-API の決めた peripheral(スレーブ)モード**(`SPIBusMode`。ArduinoCore-zephyr の SPI が手本)を
  `SPI` と `SoftSPI` の両方で持ち、`SPI_HAS_PERIPHERAL_MODE` を定義しています:

  ```cpp
  SPI.beginTransaction(SPISettings(0, MSBFIRST, SPI_MODE0, SPI_PERIPHERAL));
  uint8_t in = SPI.transfer(out);       // controller のクロックを待つ
  SPI.endTransaction();                 // controller に戻る
  ```

  クロックは controller のもので(設定の周波数は使いません)、`transfer()` は手本と同じく時間切れなしで待ちます。
  この API にはチップセレクトがありません: `beginTransaction()` から `endTransaction()` まで選ばれたままで
  MISO を駆動し続け、バイトの区切りは `transfer()` の呼び出しだけで決まり、controller はバイトの間に
  `transfer()` から次の `transfer()` までの時間を空ける必要があります(ハードウェアの SPI は `transfer()` が
  渡したときにそのバイトを入れます)。CS で区切り、先に用意して割り込みで動かす転送は
  [CH32RVSPISlave](../CH32RVSPISlave/README.ja.md)(ハードウェアの SPI)か `SoftSPISlave`(任意の端子)を使います。
  peripheral のコードは `SPI_PERIPHERAL` の `SPISettings` を作るスケッチだけにリンクされます(ArduinoCore-API の
  `SPISettings` への変更。`tools/vendor/check_api_sync.py`)。バスに残るのはフラグの判定だけです。
  `SoftSPI` を mode 0 / 2(CPHA 0)で 1 バイトずつ `transfer()` すると、次のバイトの最初のビットは controller の
  半周期のうち、関数から戻って次の `transfer()` が始まるまでの残りで出すことになります(V006 の 48 MHz で約 6.5 µs、
  50 kHz の半周期 10 µs の残り約 3.5 µs)。そこに割り込みが入ると 1 ビット違います(コンソールの割り込み 1 回で約 14 µs)。`transfer(buf, n)`(`transferBytes` も)は、前のバイトの最後の
  後縁の直後に次の最初のビットを出すので、境目もバイトの中と同じ余裕です。続くバイトは 1 回で渡してください。
- **名前は `SPI`、`SPI1`、`SPI2` の順**で、ボードで有効な SPI の数だけあります。
  無い名前を使うとコンパイルエラーになります。
- 旧 API の `setBitOrder()` / `setDataMode()` / `setClockDivider()` も用意しています。
  呼ぶライブラリがまだ多いためです。

## 例

- **SPILoopback** — MOSI と MISO をジャンパ 1 本で繋ぐだけで、
  クロック・データ線・フレーミングをまとめて確認できます。
- **SoftSPILoopback** — 同じことを `SoftSPI` で、選んだ 3 端子に対して行います。
- **SpiAsyncDisplay** — ST7789 の表示器に、DMA(`transferAsync()`)で送る間に次の行を描きます。
- **SpiDisplayTinyGFX** — 同じ ST7789 の表示器に、TinyGFX のライブラリで文字（Google Fonts のフォント）と図形を描きます。

## 例の詳しい使い方

- [SPILoopback](examples/SPILoopback/README.ja.md)：配線・操作・API の使い方と改造時の注意。
- [SoftSPILoopback](examples/SoftSPILoopback/README.ja.md)：`SoftSPI` で任意の 3 端子の往復を確かめます。
- [SpiFlashId](examples/SpiFlashId/README.ja.md): 外部 SPI Flash を消去・書き換えせず JEDEC ID を読みます。
- [SpiAsyncDisplay](examples/SpiAsyncDisplay/README.ja.md): `transferAsync()` で送る間に描く、ST7789 の表示器。LVGL の flush での使い方も。
- [SpiDisplayTinyGFX](examples/SpiDisplayTinyGFX/README.ja.md): TinyGFX で描く、ST7789 の表示器。フレームバッファなしで RAM が少ない。
- [SoftSpiDevice](examples/SoftSpiDevice/README.ja.md): `SoftSPI` で、どの端子でも SPI Flash の JEDEC ID を読みます。
- [SpiSharedBus](examples/SpiSharedBus/README.ja.md): 1 本の SPI に 2 つの機器。CS・速さ・モードを機器ごとに `beginTransaction()` で。
