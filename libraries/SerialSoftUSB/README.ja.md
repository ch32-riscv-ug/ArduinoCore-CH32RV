# SerialSoftUSB（実験的）

USB を GPIO につないだ CH32V003 の板（UIAPduino Pro Micro CH32V003 V1.4: D+ が PD3、D- が PD4、D- は 3.3 V へ固定の
プルアップ）で、USB の低速デバイスをソフトウェアで動かし、シリアルの口にします。ドライバーの要らない HID で、PC 側は
同梱の ch32rv の monitor が読む予定です（作業中）。

```cpp
#include <SerialSoftUSB.h>

void setup() { SerialSoftUSB.begin(); }
void loop()  { while (SerialSoftUSB.available()) SerialSoftUSB.write(SerialSoftUSB.read()); }
```

**実験的です。** 約束事（フレームの形）や API は、ch32rv の受け側と合わせて変わることがあります。

## 使える板と条件

- CH32V003、CPU Clock 48 MHz、D+ が PD3・D- が PD4（UIAPduino の配線）。ほかの系列・クロックでは `begin()` が false を返します。
- USB の ID は既定で pid.codes の試験用（`1209:0001`）です。製品では自分の ID を `begin(vid, pid)` で渡してください。
- 書き込みは今までどおり（板の HID のブートローダーか、SWIO のデバッグプローブ）。このライブラリから板の
  ブートローダーへ移すことは、まだできません（UIAPduino の出荷時のブートローダーは RESET の端子のリセットの印だけを見るため）。

## API

`Stream` です（`available()`・`read()`・`peek()`・`write()`・`print()` など）。

| 関数 | 内容 |
|---|---|
| `begin(vid = 0x1209, pid = 0x0001)` | USB をつなぐ（D- を 300 ms 押さえてから放す）。V003 / 48 MHz 以外は false |
| `end()` | USB を切る（D- を Low に押さえる） |
| `connected()` | host が `CH32RV_SOFTUSB_PRESENT_MS`（既定 100 ms）以内に問い合わせた |
| `flush()` | host が居る間、送りに積んだ分が取られるまで待つ |

host が居ない間の `write()` は待たずに捨て、次のデータのフレームに D（捨てた印）を立てます。居る間に送りの置き場が
あふれたら、空くまで待ちます（SerialDMSeq と同じ）。

## 仕組み

- 受信: D- の立ち下がりで EXTI の割り込みに入り、SYNC の変化の時刻から各ビットの中央を SysTick の絶対時刻で読みます
  （命令の数で 32 サイクルを作るループは、コードの配置で周期がずれた）。ビットの詰め物の取り除きと CRC は、
  一段低いソフトウェア割り込みで行います。
- 送信: 返事（ACK・NAK・DATA）は、host のパケットの EOP を見た時刻から 118 サイクル後に送り始め、セルも SysTick で
  32 サイクルごとに出します。DATA を返した後は、割り込みを抜けずに host の ACK を受けます。
- HSI: キープアライブ（1 ms ごとの SE0）の間隔が 48000 サイクルからずれたら、HSITRIM を 1 段ずつ動かします。
- 割り込みの優先度: USB（EXTI 7..0）を最上位、SysTick・USART1・ソフトウェア割り込みを 1 段下に設定します
  （`ch32rv_priority.h`）。最上位で長く走る処理を足すと USB が壊れます。
- RAM: 受信と返事のコード約 1.1 KB を RAM に置きます（V003 の 2 KB のうち）。キープアライブとバスリセットはフラッシュ。

## 約束事（フレーム）

HID の 64 バイトの Feature 報告 1 つ（report ID なし）。usage page 0xFF32・usage 0x52。host は SET_REPORT（送る）、
続けて GET_REPORT（受ける）で問い合わせます。両方向とも同じ形です。

| バイト | 内容 |
|---|---|
| 0 | bit 6 D（この中身の前に捨てたバイトがある）、bit 5 S（このフレームの番号）、bit 4 A（相手から最後に受け取ったフレームの番号）、bit 3 SYN（デバイスが起動した。host の最初の受け取りまで）、bit 2 CMD（予約） |
| 1 | 中身の長さ 0〜59 |
| 2 | デバイスの受けの空き（host の次のフレームに載せてよいバイト数）。host のフレームでは 0 |
| 3〜61 | 中身 |
| 62〜63 | CRC-16（USB のもの）。0〜61 に対して |

- デバイスのフレームは、SET がそれを受け取ったと知らせる（A がフレームの S と同じ）まで変わりません。GET は何度でもできます。
- 状態を進めるのは SET だけです。A で受け取りを知らせ、S が新しいときだけ中身を受け取ります（同じ S の送り直しは重複）。
  中身はいつも丸ごと受け取ります（host は受けの空きより多くは送りません）。CRC が合わない SET は捨て、A が進まないことで
  host が送り直します。
- 何も無いときは長さ 0 のフレームを置きます。
- host は接続の初めに GET を 1 回して、自分の S をデバイスの A の反対に、自分の A をデバイスの S の反対に合わせます
  （置かれていたフレームを新しいものとして受け取る）。

## 確かめたこと（2026-12-01、UIAPduino、PC の USB 2.0 ハブの先）

- 列挙と hid-generic の結合は初回で通る（リセット 3 回とも）。
- echo（examples/SoftUsbEcho）で 20000 バイトが一致、片方向 約 940 B/s。1 回の問い合わせ（SET と GET）が約 14 ms。
- ハブの TT 経由では、PC が SETUP と OUT のデータを約 30% 送り直し、制御転送の 5〜7% が Pipe などで失敗します（デバイスは
  STALL を返していない。原因は未解明）。上のフレームの送り直しで全部吸収できています。
- ベンチの softusb の試験（pyusb で 8000 バイトの echo）は 3 回とも合格、970〜1020 B/s。失敗して送り直した制御転送は
  7〜37 回。ch32rv の monitor の受け側では約 1000 B/s。そこで見えた「フレームの頭の中身が置き換わる」誤りは、SET と GET が
  1 つの置き場を共有していたためで、分けて直しました。
- 受けと送りの置き場は 32 バイトずつ（`CH32RV_SOFTUSB_RX_BUFFER_SIZE` / `_TX_BUFFER_SIZE`、2 の累乗）。RAM の余りが
  少ないので、大きくするとスタック（Stack Size の 512 B）と取り合います。
