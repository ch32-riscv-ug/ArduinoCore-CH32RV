# CH32RVSoftUsbDevice（実験的）

[English](README.md)

USB の線を GPIO につないだ CH32V003 と CH32V00x（V002 / V004 / V005 / V006 / V007、M007）で、USB の低速デバイスを
ソフトウェアで動かします。載せられるのは、シリアルの口（`SerialSoftUSB`）と、HID のクラス（キーボード・マウス・ゲームパッド・メディアキー・システム制御・自分の報告の記述子）です。
どれもドライバーの要らない HID です。シリアルは [HID シリアル](../../docs/hid-serial.ja.md) で話し、PC 側は同梱の ch32rv の
`monitor --source hid` が読みます。

```cpp
#include <SerialSoftUSB.h>

void setup()
{
    SerialSoftUSB.begin();   // D+ PD3、D- PD4、D- のプルアップを PD5 から（違う配線なら先に setPins()）
}
void loop()  { while (SerialSoftUSB.available()) SerialSoftUSB.write(SerialSoftUSB.read()); }
```

**実験的です。** 約束事（フレームの形）や API は、ch32rv の受け側と合わせて変わることがあります。

形は CH32RVUsbDevice と同じです。USB デバイスそのもの（標準の要求・記述子・ピン）が `SoftUsbDevice`（`CH32RVSoftUsbDevice` 型、
`CH32RVSoftUsbDevice.h`）で、その上に機能を宣言して載せます。機能は 1 つが 1 つのインターフェースで、宣言した順に番号が付きます。
`SerialSoftUSB`（`CH32RVSoftUsbDeviceHidSerial` 型）はライブラリが用意する 1 つで、スケッチが名前を使ったときだけリンクされます。
`SerialSoftUSB.begin()` が `SoftUsbDevice` を始めます。シリアルを使わないスケッチは `SoftUsbDevice.begin()` を呼びます。

## 例

- [SoftUsbEcho](examples/SoftUsbEcho/README.ja.md): 送ったものがそのまま返る、最小の例。
- [SoftUsbOledMonitor](examples/SoftUsbOledMonitor/README.ja.md): 送った行を SH1106 の OLED に出し、数を棒グラフにする
  （ライブラリ TinyGFX を使う）。
- [SoftUsbKeyboard](examples/SoftUsbKeyboard/README.ja.md): 端子を GND に落とすと文字を打つキーボード。Caps Lock を LED に出す。
- [SoftUsbSerialKeyboard](examples/SoftUsbSerialKeyboard/README.ja.md): HID シリアル（echo）と、KEY で 1 行打つキーボードの 2 つを載せる（WeAct CH32V006F8U6 CoreBoard の KEY と LED）。
- [SoftUsbBootloader](examples/SoftUsbBootloader/README.ja.md): 板の HID ブートローダー（UIAPduino のもの、rv003usb のもの）を、デバッグプローブなしで基板だけで入れ替える。

## 使える板と条件

- CH32V003・V002・V004・V005・V006・V007・M007、CPU Clock 48 MHz。ほかの系列・クロックでは `begin()` が false を返します。
- D+ と D- は同じポートの 0〜7 番の 2 本です。D- は 1.5 kΩ で 3.3 V へプルアップします（固定の抵抗か、端子から: dpu を High に
  してつなぐ）。端子は、`setPins(dp, dm, dpu)`、板の定義（variant の `PIN_USB_DP` / `PIN_USB_DM` / `PIN_USB_DPU`。UIAPduino は
  PD3 / PD4）、ライブラリの既定の順に決まります。既定は rv003usb の配線（D+ PD3、D- PD4、D- のプルアップを PD5 から）で、
  [rv003usb のブートローダー](../../bootloaders/rv003usb/README.ja.md) と同じです。build_opt.h の `CH32RV_SOFTUSB_DEFAULT_DP` /
  `_DM` / `_DPU` で変えられます。PD3 などが無い package では、`setPins()` を先に呼びます。
- host との通信が動く板: UIAPduino（V003、PD3 / PD4、D- のプルアップは固定）と WeAct CH32V006F8U6 CoreBoard（V006、既定の端子。
  [WeActCH32V006F8U6Basic](../CH32RV/examples/08.Boards/WeActCH32V006F8U6/WeActCH32V006F8U6Basic/README.ja.md)）。M007・V002・V004・V005・V007 は
  ビルドのみ（V006 と同じ受信・送信の処理）。
- EXTI の 7..0 のベクタを SerialSoftUSB が持ちます。同じベクタのほかの端子の `attachInterrupt()` は、USB の割り込みの終わりに
  コアの配りへ渡すので使えます（USB の処理の分だけ遅れます）。
- USB の ID は既定で pid.codes の試験用（`1209:0001`）です。製品では自分の ID を `begin(vid, pid)` で渡してください。
- 書き込みは、板の HID のブートローダーか、SWIO のデバッグプローブです。デバイスは既定で DFU ランタイムのインターフェース
  （下の「ブートローダーへの移行」）を持つので、ソフトウェアの USB を動かしているスケッチには、IDE がボタンなしで書き込めます。

## API

`Stream` です（`available()`・`read()`・`peek()`・`write()`・`print()` など）。arduino-esp32 と同じ `printf()` もあります。

| 関数 | 内容 |
|---|---|
| `setPins(dp, dm, dpu = -1)` | D+・D-（同じポートの 0..7）と、D- のプルアップを端子から取るならその端子。`begin()` の前。違えば false |
| `begin(vid = 0x1209, pid = 0x0001)` | USB をつなぐ（`SoftUsbDevice.begin(vid, pid)`。D+・D- を 300 ms Low に押さえてから放す）。対応しない系列・クロック、端子が無ければ false |
| `end()` | USB を切る（D+・D- を Low に押さえる） |
| `connected()` | host が `CH32RV_SOFTUSB_PRESENT_MS`（既定 100 ms）以内に問い合わせた |
| `flush()` | host が居る間、送りに積んだ分が取られるまで待つ |
| `read(buffer, size)` | 届いている分を最大 size バイト、待たずにまとめて読む（arduino-esp32 の HardwareSerial と同じ）。読んだ数 |

1 バイトずつより、`read(buffer, size)` と `write(buffer, size)` でまとめて扱うほうが速く済みます（V003 で 59 バイトの折り返しが
約 112 µs。1 バイトずつは約 3.6 µs / バイト）。host の SET から次の GET までは約 190 µs なので、その間に読み書きを済ませると、
次のフレームにそのまま載ります。

host が居ない間の `write()` は待たずに捨て、次のデータのフレームに D（捨てた印）を立てます。居る間に送りの置き場が
あふれたら、空くまで待ちます（SerialDMSeq と同じ）。

## デバイスの名前と ID

`SoftUsbDevice.begin(config)` に `CH32RVSoftUsbDeviceConfig` を渡すと、USB の ID と文字列を変えられます。項目と既定は
CH32RVUsbDevice の `CH32RVUsbDeviceConfig` と同じです。

| 項目 | 既定 |
|---|---|
| `vid` / `pid` | `0x1209` / `0x0001`（pid.codes の試験用。製品では自分の ID） |
| `deviceVersion` | `0x0100` |
| `manufacturer` | `"ch32-riscv-ug"` |
| `product` | 型番（`"CH32V003F4U6"` など。Part Number が ANY なら系列） |
| `serialNumber` | なし |
| `maxPowerMilliamps` | 100 |
| `dfuRuntime` | true（DFU ランタイムのインターフェースを最後に足す。下の「ブートローダーへの移行」） |

```cpp
CH32RVSoftUsbDeviceConfig config;
config.product = "My Keyboard";
config.serialNumber = "0001";
SoftUsbDevice.begin(config);   // SerialSoftUSB を載せていても、こちらで始めてよい
```

文字列は ASCII で、デバイスが動いている間残るもの（文字列の定数など）を渡します（`begin()` はポインタを持つ）。

## ブートローダーへの移行

`begin()` は、宣言した機能の後に DFU ランタイムのインターフェースを 1 つ足します（エンドポイントなし、名前は `CH32RV`。
CH32RVUsbDevice の DFU ランタイムと同じ）。host がこれに DFU_DETACH を送ると、状態の段を返した後、D- を約 10 ms Low に
してから、0x20000780 に 0xB007B007 を置いて BOOT 領域へ再起動します（アプリの頼みで留まるブートローダー:
[UIAPduino の softreboot](../../bootloaders/uiapduino/README.ja.md)、[rv003usb のもの](../../bootloaders/rv003usb/README.ja.md)）。
IDE の `ch32rv-hid://` の口への書き込みは、ch32rv がこれを送ってから、同じ位置に出たブートローダーへ書きます（ブートローダーごとの違いは [USB のブートローダー](../../bootloaders/README.ja.md)）。スケッチの
機能に関係なく（キーボードだけでも）効きます。

- Windows には、Microsoft OS 2.0 の記述子で WinUSB を付けます（デバイスは USB 2.01 として BOS を返す）。ドライバーの
  インストールは要りません。`DeviceInterfaceGUIDs` に DFU ランタイムの GUID（`CH32RV_USB_DFU_RUNTIME_GUID`）を載せ、
  ch32rv はそれでインターフェースを開きます。
- 費用は V003 で flash 632 バイト、RAM 16 バイト。`CH32RVSoftUsbDeviceConfig::dfuRuntime = false` でインターフェースを
  外せます（コードは残る）。
- 出荷時のブートローダーのように、アプリの頼みで留まらないものでは、スケッチが起動し直すだけです。

## HID のクラス

`#include <CH32RVSoftUsbDeviceHid.h>` で使います。関数の名前・報告の型・定数（`CH32RV_USB_HID_KEY_A`、
`CH32RV_USB_DEVICE_MOD_LEFT_SHIFT`、`CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP` など）は CH32RVUsbDevice と同じで、
型の名前の `CH32RVUsbDevice` を `CH32RVSoftUsbDevice` に変えれば同じスケッチが動きます。

```cpp
#include <CH32RVSoftUsbDeviceHid.h>

CH32RVSoftUsbDeviceHidKeyboard keyboard;   // 宣言で SoftUsbDevice に載る

void setup() { SoftUsbDevice.begin(); pinMode(PC0, INPUT_PULLUP); }
void loop()
{
    if (digitalRead(PC0) == LOW) {
        keyboard.write("hello\n");
        delay(500);
    }
}
```

| クラス | 関数 | 報告 |
|---|---|---|
| `CH32RVSoftUsbDeviceHidKeyboard` | `sendReport`・`pressUsage`・`releaseUsage`・`releaseAll`・`tapUsage`・`pressKey`・`tapKey`・`write(text)`・`setLayout`・`ledState()` | boot キーボード（修飾 1・予約 1・キー 6 バイト）。BIOS でも使える |
| `CH32RVSoftUsbDeviceHidMouse` | `sendReport`・`move`・`wheel`・`press`・`release`・`releaseAll`・`click`・`buttons()` | boot マウス＋ホイール（ボタン 5 つ） |
| `CH32RVSoftUsbDeviceHidGamepad` | `sendReport`・`send(x, y, z, rz, rx, ry, hat, buttons)`・`releaseAll` | 6 軸・ハット・ボタン 12 個の 8 バイト |
| `CH32RVSoftUsbDeviceHidConsumerControl` | `press`・`release`・`click`・`sendUsage`・`usage()` | メディアキー（Consumer のページの usage 0〜0x3FF、2 バイト） |
| `CH32RVSoftUsbDeviceHidSystemControl` | `press`・`release`・`click`・`sendUsage`・`usage()` | 電源断・スタンバイ・起こす（`CH32RV_USB_DEVICE_SYSTEM_CONTROL_*`、1 バイト） |
| `CH32RVSoftUsbDeviceHidCustom` | コンストラクタに報告の記述子、`sendReport(data, length, reportId = 0)` | 自分の記述子。報告 ID を含めて 8 バイトまで |

共通: `protocol()`（1 は report、0 は boot。BIOS が選ぶ）、`ready()`（前の報告を host が取った）、`begin()`（何もしない。デバイスが
始める）。

- 機能はそれぞれ自分のインターフェースと割り込み IN のエンドポイントを持ち、報告に ID を付けません（CH32RVUsbDevice の
  `enableOwnInterface()` の形）。低速のデバイスが持てる割り込みのエンドポイントは EP0 のほかに 2 本なので、1 つのデバイスに
  載るのは 2 つまでです: `SerialSoftUSB` とクラス 1 つ、またはクラス 2 つ。3 つ目に割り込みのエンドポイントがあると、
  `begin()` が false を返します。
- 1 つの報告は 8 バイトまで（低速の 1 パケット）です。なのでゲームパッドのボタンは 12 個です（CH32RVUsbDevice は 32 個）。
  CH32RVUsbDevice の NKRO（29 バイト）は入らないので、ありません。ベンダーのデータの口（`HidVendor`）は `SerialSoftUSB` が
  その役です。
- host が報告を取りに来るのは 8〜10 ms ごとです。送る関数は、前の報告が取られるまで `timeoutMs`（既定 100 ms）まで待ちます。
  取られないまま時間が来たか、まだ設定されていない（`SoftUsbDevice.configured()` が false）と false を返します。
- `write()`・`tapKey()`・`pressKey()` の文字からキーへの変換は、キーボードの配列の表（1 つ約 1 KB の flash、名指しした配列だけ
  リンク）を使います。既定は US です。
- `ledState()` は host が最後に送った LED（Num・Caps・Scroll・Compose・Kana）です。

## 大きさ

UIAPDUINO_V003_V14（V003、Clang、-Oz LTO）で、端子 1 本を読む最小のスケッチを組んだときの値です。RAM はグローバル変数で、RAM に置く
USB の受信・送信のコード 584 B を含みます（スタックは別）。何も載せないスケッチは 992 B / 16 B です。

| 載せたもの | flash | RAM |
|---|---|---|
| `SerialSoftUSB`（echo） | 8268 B | 880 B |
| キーボード（`tapUsage`） | 6956 B | 852 B |
| キーボード（`write(text)`、US の配列の表を含む） | 8116 B | 852 B |
| マウス | 6856 B | 844 B |
| ゲームパッド | 6884 B | 848 B |
| `SerialSoftUSB` ＋キーボード（`write(text)`） | 10396 B | 932 B |
| キーボード＋マウス | 7172 B | 896 B |
| メディアキー＋カスタム | 7140 B | 924 B |
| システム制御 | 6880 B | 844 B |

## RAM と速さ（build_opt.h）

既定は RAM が一番少ない組み合わせです（echo は約 1.7 KB/s。115200 baud の UART の 7 分の 1 ほど）。速さが要るときは、
スケッチのフォルダの `build_opt.h` に、1 行に 1 つ書いて変えます。ライブラリの C++ とアセンブリの両方に効きます（設定の正本は
`src/internal/softusb_config.h`）。たとえば一番速くするなら（RAM は約 150 B と RAM のコード 48 B 増える）:

```
-DCH32RV_SOFTUSB_OUT_SLOTS=2
-DCH32RV_SOFTUSB_IN_SLOTS=2
-DCH32RV_SOFTUSB_INWAIT_FLASH=0
-DCH32RV_SOFTUSB_RX_BUFFER_SIZE=64
-DCH32RV_SOFTUSB_TX_BUFFER_SIZE=64
```

| 設定 | 既定 | RAM | 速さ |
|---|---|---|---|
| `CH32RV_SOFTUSB_OUT_SLOTS` | 1 | 1 つ 20 B（1・2・4） | 2 で約 5 % 上がる |
| `CH32RV_SOFTUSB_IN_SLOTS` | 1 | 1 つ 20 B（1〜3） | 2 で約 5 % 上がる |
| `CH32RV_SOFTUSB_INWAIT_FLASH` | 1 | 0 で RAM のコード +48 B | 0 で約 8 % 上がる（IN の ACK に早く気づく） |
| `CH32RV_SOFTUSB_GET_BITS` | 0 | 1 で +26 B | IN の受け皿が 2 つでは差がほとんど無い |
| `CH32RV_SOFTUSB_RX_BUFFER_SIZE` / `_TX_BUFFER_SIZE` | 8 / 8 | 2 の累乗（128 まで） | 倍にするたびに速さもほぼ倍（1 フレームが運ぶ量が増える。1 フレームは置き場より 1 つ少ない数まで） |

UIAPduino（V003）で測った値（2026-12-02 と、8 / 8・4 / 4 はベンチの softusb の試験で 2026-12-04。echo、スタック 512 B は別）:

| 組み合わせ | グローバル変数 | RAM のコード | echo |
|---|---|---|---|
| 上の一番速い例（2026-12-03 までの既定） | 376 B | 632 B | 約 15 KB/s |
| OUT 1・IN 1 | 336 B | 632 B | 約 14 KB/s |
| ＋ACK 待ちを flash | 336 B | 584 B | 約 13 KB/s |
| ＋待ち行列 32 / 32 | 272 B | 584 B | 約 7〜8 KB/s |
| ＋待ち行列 16 / 16 | 240 B | 584 B | 約 3.5〜4 KB/s |
| ＋待ち行列 8 / 8（既定） | 224 B | 584 B | 約 1.7 KB/s |
| ＋待ち行列 4 / 4 | 216 B | 584 B | 約 0.7 KB/s |

4 / 4 でも動きますが、減る RAM は 8 B で速さは半分以下になるので、既定は 8 / 8 にしています。

ライブラリが使うスタックの深さは約 276 B（1 バイトずつの echo で測った）です。

## 仕組み

- 受信: D- の立ち下がりで EXTI の割り込みに入り、SYNC の変化の時刻から各ビットの中央を SysTick の絶対時刻で読みます
  （命令の数で 32 サイクルを作るループは、コードの配置で周期がずれた）。
- 判定（割り込みの中、パケットの順に）: トークンのアドレスを確かめ、データのトグル（DATA0 / DATA1）を追い、SETUP に番号を
  付けます。OUT の DATA は 4 つの受け皿の輪に積み（トグルが前と同じなら ACK だけ返して捨てる）、IN には 3 つの受け皿の
  用意できたものを返し、ACK で次へ進みます。NAK は、受け皿が一杯か空のときだけです。
- 作業（一段低いソフトウェア割り込み）: CRC・要求の処理・返事の 8 バイトを受け皿に置くことを、受け皿が空き次第先回りして
  行います。CRC はバイトの表（flash 512 B）で、フレームの 8 バイトは 1 回の走査でフレームの CRC と USB の CRC を作って
  4 語に詰めます（1 チャンク約 900 サイクル）。RV32EC には乗算の命令も無く、受け皿の番地の ×20 や ×5 がコンパイラーに
  `__mulsi3` の呼び出しへ戻されていたので、最適化の壁を挟んだシフトにしました。
- 送信: 受け皿は SYNC から CRC までの 12 バイトで、NRZI と詰め物は送りながら作ります（rv003usb と同じ。前は作業が 8 バイトを
  セルに組み立てていて 1 チャンク約 2000 サイクルかかり、host の次の IN に間に合わず NAK が続いた）。1 セルの仕事は 0 も 1 も
  7 命令で、6 つ目の 1 の後はビットの列に 0 を 1 つ差し込み、次のセルで普通の 0 として出します。返事は、host のパケットの
  EOP を見た時刻から 118 サイクル後に送り始め、セルを SysTick で 32 サイクルごとに出します。各セルは、待ちを抜けた行き過ぎ
  （0〜7 サイクル）の分だけ NOP を減らして、毎回同じサイクルに書きます。待ちのループの 0〜4 サイクルの揺れが残っていたときは、
  ハブの TT が約 3% のパケットを取りこぼし、揺れを 2 サイクル増やすと列挙もできませんでした（2026-12-02）。1 セルの仕事が
  10 命令だった試作では、0 が続くとセルが 1.9% 長くなりました。EOP の SE0 と J も同じ書き方です（普通の待ちの後に書くと、
  最後のセルが 1〜5 サイクル短くなり、ハブの先の host がほとんどのパケットを断った）。DATA を返した後は、割り込みを抜けずに
  host の ACK を受けます。
- 割り込みの出口で、このベクタの保留を消します。処理の間に通り過ぎたエッジ（パケット自身の・EOP の・自分の返事の）で
  保留が残り、パケットのたびに空の割り込みが約 460 サイクル走って、作業の時間を削っていました。消した後に新しいエッジが
  あれば保留に戻します。
- HSI: キープアライブ（1 ms ごとの SE0）の間隔が 48000 サイクルからずれたら、HSITRIM を 1 段ずつ動かします。
- 割り込みの優先度: USB（EXTI 7..0）を最上位、SysTick・USART1・ソフトウェア割り込みを 1 段下に設定します
  （`ch32rv_priority.h`）。最上位で長く走る処理を足すと USB が壊れます。
- 受信のループの中で詰め物も外します（6 つの 1 の後のビットを格納しない）。受けたビットがそのままバイトになり、作業の
  詰め物の除去（約 1,170 サイクル）が要らなくなりました。SET 1.8 ms（前は 2.0〜2.5）、ベンチの softusb は 10,917 B/s
  （2026-12-02、UIAPduino）。V00x などではこのループが 1 ビットの予算に収まるかを確かめていません（受信が未確認）。
- RAM: 時間に厳しい受信・送信のセルと EOP・ACK 待ちの 632 バイトを RAM に置き、判定・割り込みの出口・送信の始めと終わり・
  キープアライブ・バスリセットはフラッシュです。.data 24・.bss 424・Stack Size の既定 512 B と合わせて V003 の 2048 B のうち
  1592 B です（2026-12-02 の夕方。朝は 1988 B）。echo でスタックが一番深くなったのは 316 B です。

## 約束事（フレーム）

host とのやり取りは [HID シリアル](../../docs/hid-serial.ja.md)（64 バイトの Feature 報告のフレーム、usage page 0xFF32・
usage 0x52）です。デバイスの実装に依らない約束事なので、別の文書にしています。

## 確かめたこと（UIAPduino、PC の USB 2.0 ハブの TT の先）

- 2026-12-02 の夕方: 割り込みは IN 1 回に約 110 µs（トークン、DATA を送る、ACK を待つ）CPU を使い、作業に残るのは IN 1 回あたり
  約 20 µs（約 1000 サイクル）です。そこでチャンクの組み立てを軽くしました（CRC を 32 ビットで持つ、最初のチャンクは CRC を
  1 回、GET の SETUP はビットで見分ける）: 中身のチャンク 706 → 約 550 サイクル、GET の最初のチャンクは SETUP から 1504 →
  921 サイクル、GET 1 回の NAK 約 2.3 → 1 回。echo の片方向の中央値 14.6 → 15.9 KB/s（9 回ずつ、PC の負荷でばらつく）。
  最初のチャンクをほかの処理を飛ばして先に組む道は、最初の NAK が消える代わりにチャンク 1・2 の NAK が増えて悪くなりました
  （最初の NAK の間に、作業がチャンク 0〜2 を組み終えていた）。中身のチャンクを組む関数を RAM に置く案は RAM が 176 B 要り、
  V003 の余り（約 120 B）に入りません。
- 2026-12-02: echo（pyusb、20000 バイトを 3 回、100000 バイトを 1 回）で片方向 13.7〜15.7 KB/s、転送の失敗 0。64 バイトの
  SET 1.6 ms・GET 1.7 ms（中央値）。ベンチの softusb の試験も合格。
- 同じ口の rv003usb の demo_hidapi（全部を割り込みの中で処理）に同じ 64 バイトの報告で SET と GET をさせると、SET 1.5〜1.6 ms・
  GET 1.3〜1.4 ms、片方向 18.7〜20.7 KB/s（中身 63 バイト）。255 バイトの報告では 25.3 KB/s。SET（10 取引）は同じ速さで、
  1 取引は約 155 µs（rv003usb 約 147 µs）。差は GET の初めです: host の最初の IN は SETUP の約 20 µs 後に来て、room（受けの
  空き）の入った最初の 8 バイトをそれまでに用意できず、NAK を 1 回（次の IN まで約 65 µs）返します。room を先に組むと古い
  値になりました（試した: host が 4〜6 バイトずつしか送れず 9.3〜9.7 KB/s）。長さと room をフレームの後ろへ移して最初の
  チャンクを空いている間に組む約束事も試作しました（[ch32rv] と相談、2026-12-02）: 最初の IN の NAK は消えても GET は 1.7 ms の
  ままで 12.5〜13.4 KB/s、2 チャンクを組むと NAK が後ろへ移って 8.9〜9.7 KB/s。この NAK が速さを決めているのではなく、約束事は
  今のままです。
- 割り込みの中でパケットの時刻を取ると（2026-12-02）、1 取引は低速の線の時間でほぼ埋まり（8 バイトの DATA だけで約 67 µs、
  OUT 1 つ約 135 µs、IN 約 130 µs）、IN の NAK 1 回は次の IN まで約 216 µs かかっていました。GET の SETUP は、SET の状態
  ステージの約 190 µs 後に来ます。その間にスケッチが 1 バイトずつの read / write で済ませられる量（受けた 59 バイトを読む、
  次に送る分を書く）が、64 バイトの置き場と合わせて 1 往復の量を決めます: 片方向だけでは host → デバイス 16.4 KB/s、デバイス →
  host 13.7〜13.9 KB/s（1 フレーム平均約 50 バイト）。送りの置き場を 128 バイトにすると（`-DCH32RV_SOFTUSB_TX_BUFFER_SIZE=128`、
  V003 では Stack Size を 448 B に下げて入る）、デバイス → host は 1 フレーム約 54〜58 バイト、14.5〜16.8 KB/s になりました。
  rv003usb のデモは割り込みの中で折り返すので、この待ちがありません。
- 送りながら NRZI と詰め物を作る前（2026-12-02 の朝）: 片方向 8.5〜11 KB/s、GET 1 回に NAK 約 9 回。その前の作り
  （1105〜1288 B/s、制御転送の数 % が Pipe で失敗）からの違いは、送るセルの揺れ・トグルの追い方・受け皿の数です。
- 上の速さは 64 バイトずつの置き場（2026-12-03 までの既定）で測ったものです。今の既定（8 バイトずつ）は約 1.7 KB/s です。
  RAM と速さの釣り合いは、スケッチの `build_opt.h` で変えられます（上の「RAM と速さ」）。
