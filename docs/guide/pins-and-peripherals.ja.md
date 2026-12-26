# 端子と周辺の基本

[English](pins-and-peripherals.md)

端子の書き方と、デジタル入出力、アナログ、PWM、割り込み、シリアル、I2C、SPI の使い方の要点です。Arduino の書き方はそのまま使えます。
ここでは、CH32 で違うところを中心に書きます。

## 端子の名前

端子は、データシートと同じ名前で書きます: `PA0`、`PC13`、`PD4`。

```cpp
const int LED = PC13;
const int BUTTON = PA0;
```

- **数字で書かないでください。** `digitalWrite(13, HIGH)` の 13 は、CH32 の Generic のボードではどの端子でもありません。番号の印刷された製品ボード（UIAPduino、XIAO など）だけは、その番号か `D0` などの名前で書けます。
- 別名もあります: アナログ入力の `A0`、`A1`…、`SDA` / `SCL`、`SCK` / `MISO` / `MOSI` / `SS`、`TX` / `RX` に当たる `PIN_SERIAL_TX` / `PIN_SERIAL_RX`。
- 選んだ型番に無い端子の名前は、ビルドのエラーになります。
- `LED_BUILTIN` は製品ボードにだけあります。

石にどの端子があるか分からないときは、例の [PinCapabilities](../../libraries/CH32RV/examples/02.GPIO/PinCapabilities/README.ja.md) を書き込むと、端子と、使える機能の一覧が出ます。

### 使う前に確かめる端子

| 端子 | 理由 |
|---|---|
| デバッグの端子（V00x は PD1、多くの系列は PA13 / PA14、X03x は PC18 / PC19、H41x は PB8 / PB9） | 書き込みの線。リセットのたびにデバッグ用に戻る。使うときは [`CH32RV.releaseDebugPins()`](../../libraries/CH32RV/README.ja.md#デバッグの端子を使うreleasedebugpins) を呼ぶ。呼んだ後は、次のリセットまでプローブがつながらない |
| リセットと兼用の端子（V002〜V006 は PD7） | 出荷時にどちらで働くかは石で違い、[Reset Pin](board-menus.ja.md#reset-pinresetpin) のメニューで変えられる。GPIO にすると、外からリセットする手段が無くなる |
| USB の端子 | USB を使うスケッチでは、USB のもの |
| 水晶の端子 | 水晶の付いた基板では、GPIO に使えない |
| H41x の高速な端子 | 起動時は 1.2 V で動く。3.3 V をつながない（[高速な端子の電源](../reference/support-status.ja.md#高速な端子の電源vio18)） |

信号の電圧は、石の電源電圧に合わせます。V00x / M007、V103、X03x は 5 V でも動かせます。ほかの系列に 5 V の信号をつなぐときは、データシートの端子表でその端子が 5 V に耐えるか（FT）を確かめます。

## デジタル入出力

```cpp
pinMode(BUTTON, INPUT_PULLUP);
pinMode(LED, OUTPUT);
digitalWrite(LED, digitalRead(BUTTON));
```

- `INPUT`、`INPUT_PULLUP`、`INPUT_PULLDOWN`、`OUTPUT`、`OUTPUT_OPENDRAIN`（`OUTPUT_OPEN_DRAIN` も同じ）が使えます。
- `digitalRead()` は、出力にした端子でも今の状態を読めます。
- 端子を定数で書くと、`digitalWrite()` は数命令になります。
- 出力の立ち上がりを緩くして雑音を減らすには `CH32RV.setPinSpeed()` があります。

LED やブザーなど、端子の許容電流を超えるものは、トランジスタを通してつなぎます。

## 割り込み

```cpp
volatile bool pressed;
void onPress() { pressed = true; }

attachInterrupt(digitalPinToInterrupt(BUTTON), onPress, FALLING);
```

- どの端子でも使えます。ただし、**番号が同じ端子は同時に 1 つだけ**です。`PA3` と `PB3` は同じ線を使うので、後から付けた方だけが動きます。
- 割り込みの中では、印を付けるだけにします（[スケッチの組み立て方](sketch-guide.ja.md#2-割り込みは合図だけ)）。

## アナログ入力

```cpp
int raw = analogRead(A1);              // 変換器の値
uint32_t mv = analogReadMilliVolts(A1); // mV
```

- 値の幅は 12 ビット（0〜4095）です。**V003 だけは 10 ビット（0〜1023）です。** `analogReadResolution(10)` などで、返す値の幅をそろえられます。
- 基準は電源電圧で、変えられません。`analogReadMilliVolts()` は、読む直前に電源電圧を測って mV に直すので、電源が 3.3 V でなくても合います。数 % の誤差があります。M030 だけは 3.3 V と仮定します。
- 端子に入れてよいのは 0 V から電源電圧までです。
- アナログ入力の番号と端子の対応は石で違います。多くの系列では `A0`〜`A7` が `PA0`〜`PA7`、`A8` が `PB0`、`A9` が `PB1` です。V003 は `A0` から順に PA2、PA1、PC4、PD2、PD3、PD5、PD6、PD4 です。

続けて速く取り込むときは [CH32RVAdcStream](../../libraries/CH32RVAdcStream/README.ja.md)、決まった瞬間に測るときは同じライブラリの `CH32RVAdcInjected`（例 [AdcTimedRounds](../../libraries/CH32RVAdcStream/examples/AdcTimedRounds/README.ja.md)）、石の温度は `analogReadTemp()`、触った端子の検出は `touchRead()` を使います。

## PWM（`analogWrite()`）

```cpp
analogWrite(LED, 64);                  // 0〜255
analogWriteFrequency(LED, 20000);      // 20 kHz にする
```

- 既定は 1 kHz、8 ビット（0〜255）です。`analogWriteResolution()` で幅を変えられます。
- `analogWriteFrequency()` は、全部の PWM の端子に効きます。
- 出せるのは、タイマーの出力がある端子だけです。無い端子に `analogWrite()` すると、0 なら Low、それより大きければ High になるだけです。
- DAC のある系列（V30x、V4x7、H41x）で本物の電圧を出すには、`analogWrite(CH32RV_DAC1_PIN, value)` を使います。
- タイマーの出力が無い端子でゆっくりした PWM を出すには [SoftPWM](../../libraries/SoftPWM/README.ja.md) があります。

### タイマーの取り合い

`tone()` と `Servo` は、それぞれタイマーを 1 本使います。タイマーの少ない系列（V00x、M007、X03x、M030）では、そのタイマーを PWM と分け合うので、音を鳴らす間やサーボを動かす間、いくつかの端子の `analogWrite()` が止まります。どの端子かは、その系列の `variants/<系列>/pins_arduino.h` に書いてあります。

`timerBegin()` などで自分のタイマーを使うときも、空いているものが割り当てられます。

## シリアル（UART）

```cpp
Serial.begin(115200);
Serial1.setPins(PA3, PA2);             // RX, TX の順（ESP32 と同じ）
Serial1.begin(9600);
```

- `Serial` が 1 本目の UART です。USB のシリアルは `SerialUSB` という別のものです（[USB の使い方](usb.ja.md)）。
- 2 本目からは `Serial1`、`Serial2`… です。本数は石で違います。
- **端子は、決まった組の中から選びます。** 石の回路で、UART ごとに出せる端子の組が決まっているためです。組に無い端子を `setPins()` に渡すと `false` が返り、何も変わりません。戻り値を確かめてください。組はデータシートの「remap」か「alternate function」の表にあり、ツール > USART1 などのメニューにも並びます。
- どの端子でも使いたいときは [SoftwareSerial](../../libraries/SoftwareSerial/README.ja.md) です。
- 受信バッファは 64 バイトです。`begin()` の前に `setRxBufferSize()` で大きくすると、DMA で受けるので、高速でも取りこぼしません。
- RS485、1 線、フロー制御などのモードもあります（[例の案内](examples.ja.md)）。

## I2C（Wire）

```cpp
#include <Wire.h>
Wire.begin(PB7, PB6);                  // SDA, SCL の順（ESP32 と同じ）
```

- 端子を省くと既定の端子です（下の表）。
- **SDA と SCL に、4.7 kΩ ほどのプルアップが要ります。** 無いと、どの通信もタイムアウトします。モジュールの基板に付いていることが多いので、確かめてください。
- 端子は UART と同じく、決まった組から選びます。どの端子でも使えるのは `SoftWire bus(PA1, PA2);` です。`Wire` と同じ型なので、ライブラリに `&bus` を渡せます。
- まず例の [I2CScanner](../../libraries/Wire/examples/I2CScanner/README.ja.md) で、相手のアドレスが見えるかを確かめると早いです。

## SPI

```cpp
#include <SPI.h>
SPI.begin(PA5, PA6, PA7);              // SCK, MISO, MOSI の順（ESP32 と同じ）
SPI.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));
```

- チップセレクトは普通の `digitalWrite()` で動かします。
- どの端子でも使えるのは `SoftSPI` です。
- 大きな転送を裏で行う `transferAsync()`、表示器に向いた使い方は [SPI](../../libraries/SPI/README.ja.md) にあります。

## 既定の端子

`begin()` に端子を渡さないときの端子です。Generic のボードと `ANY` のときの値で、端子の少ない型番では違うことがあります。正確な値は、`Serial.println(SDA)` のように書いて石に聞けます。

| 系列 | Serial TX / RX | Wire SDA / SCL | SPI SCK / MISO / MOSI |
|---|---|---|---|
| V002〜V006 | PD5 / PD6 | PC1 / PC2 | PC5 / PC7 / PC6 |
| V007 | PD5 / PD6 | PC1 / PC2 | PB1 / PB2 / PC0 |
| M007 | PD5 / PD6 | PC1 / PC2 | PD4 / PD5 / PD6 |
| V103、V203、V208、V30x、V317、V4x7、L103 | PA9 / PA10 | PB7 / PB6 | PA5 / PA6 / PA7 |
| M103 | PB6 / PB7 | PB7 / PB6 | PA5 / PA6 / PA7 |
| V205 | PB6 / PB7 | PB9 / PB8 | PB3 / PB4 / PB5 |
| X033 | PA10 / PA11 | PA11 / PA10 | PA5 / PA6 / PA7 |
| X035 | PB10 / PB11 | C8T6・R8T6: PA11 / PA10。ほか: PC17 / PC16 | PA5 / PA6 / PA7 |
| X305 / X315 | PD4 / PD5 | PD5 / PD4 | PA5 / PD3 / PA6 |
| M030 | PC1 / PC2 | PB2 / PB3 | PA1 / PC4 / PC3 |
| H415 | PB14 / PB15 | PB7 / PB6 | PF5 / PF3 / PA7 |
| H416 | PB6 / PB7 | PB7 / PB6 | PB3 / PB4 / PB5 |
| H417 | PB14 / PB15 | PB11 / PB10 | PF5 / PF3 / PD7 |

**既定の端子どうしが重なる系列があります。** M007 の Serial と SPI、M103 / X033 / X305 / X315 の Serial と Wire、X035 の USB と Wire（PC16 / PC17）、H416 の Serial と Wire です。両方使うときは、どちらかを `begin()` か `setPins()` で別の端子に移します。

## 端子が足りない、組み合わせが合わないとき

1. 使わない周辺を別の組に移す（`setPins()` か、[USARTn / I2Cn / SPIn のメニュー](board-menus.ja.md#usartn--i2cn--spinpin_usart1-など)）。
2. ソフトウェアの実装を使う（SoftWire、SoftSPI、SoftwareSerial、SoftPWM）。どの端子でも動くが、遅く、CPU を使う。
3. 端子の多い型番にする（[石の選び方](choosing-a-chip.ja.md)）。
