# HID シリアル（約束事）

[English](hid-serial.md)

HID の Feature 報告を使って、ドライバーなしでバイトの列をやり取りする約束事です。PC 側の道具を作る人向けで、スケッチから
使うだけなら [CH32RVSoftUsbDevice](../../libraries/CH32RVSoftUsbDevice/README.ja.md) を読めば足ります。
host から見えるのは 1 つの HID の
報告だけで、デバイスの中がソフトウェアの USB か USB のハードウェアかは関係ありません。今これを話すのは
[SerialSoftUSB](../../libraries/CH32RVSoftUsbDevice/README.ja.md)（CH32V003 / V00x の GPIO で動かす低速の USB）です。

## 見つけ方

- HID の報告記述子に usage page `0xFF32`（`06 32 ff`）と usage `0x52`（`09 52`）を持つ interface。VID:PID では探しません
  （デバイスごとに自分の ID を持つため。SerialSoftUSB は `begin(vid, pid)` で渡し、既定は pid.codes の試験用 `1209:0001`）。
- 報告は 64 バイトの Feature 報告 1 つ（report ID なし）。

## フレーム

host は SET_REPORT（自分のフレームを送る）、続けて GET_REPORT（デバイスのフレームを受ける）で問い合わせます。両方向とも
同じ形です。

| バイト | 内容 |
|---|---|
| 0 | bit 6 D（この中身の前に捨てたバイトがある）、bit 5 S（このフレームの番号）、bit 4 A（相手から最後に受け取ったフレームの番号）、bit 3 SYN（デバイスが起動した。host の最初の受け取りまで）、bit 2 CMD（中身はデータでなく命令）。ほかのビットは 0 |
| 1 | 中身の長さ 0〜59 |
| 2 | デバイスの受けの空き（host の次のフレームに載せてよいバイト数）。host のフレームでは 0 |
| 3〜61 | 中身（長さより後ろは 0） |
| 62〜63 | CRC-16（USB のもの: 多項式 0x8005 を反転した 0xA001、初期値 0xFFFF、最後に反転）。0〜61 に対して、下位バイトが先 |

## 進め方

- デバイスのフレームは、SET がそれを受け取ったと知らせる（SET の A がフレームの S と同じ）まで変わりません。GET は何度でも
  できます。
- 状態を進めるのは SET だけです。A で受け取りを知らせ、S が新しいときだけ中身を受け取ります（同じ S の送り直しは重複として
  捨てる）。中身はいつも丸ごと受け取ります（host は受けの空きより多くは送りません）。
- CRC が合わない SET は捨てます。host は A が進まないことで送り直します。CRC が合わない GET は host が捨て、もう一度 GET します。
- 何も無いときは長さ 0 のフレームを置きます。
- host は接続の初め（最初の CRC が合う GET）に、自分の S をデバイスの A の反対に、自分の A をデバイスの S の反対に合わせます（置かれて
  いたフレームを新しいものとして受け取る）。SYN が立ったフレームを受けたとき（デバイスが起動し直した）も同じように合わせ直します。
- D は、デバイスが host の居ない間に `write()` されたバイトを捨てたことを示します。

host の手順の例（擬似コード。[tests/instrumented/softusb/test_softusb.py](../../tests/instrumented/softusb/test_softusb.py) の
`Link` と同じ）:

```text
f = GET();  s = !f.A;  a = !f.S                 # 合わせる
loop:
    SET(flags = s<<5 | a<<4, payload = pending)  # pending は f.room バイトまで
    f = GET();  if CRC が合わない: continue
    if f.S != a:  受け取る(f.payload);  a = f.S   # 新しいフレーム
    if pending and f.A == s:  pending = 次の分;  s ^= 1
```

## 命令（CMD）

CMD のフレームの中身は、データでなく命令です。番号（S・A）は進めません。

| 中身 | 意味 |
|---|---|
| `B` | ブートローダーに入る。SET の状態の段に ACK が来たら（その ACK が落ちたときは host の次の要求で）再起動する。SerialSoftUSB は D- を約 10 ms Low にしてから、0x20000780 に 0xB007B007 を置いて BOOT 領域へ再起動する（[CH32RVSoftUsbDevice](../../libraries/CH32RVSoftUsbDevice/README.ja.md)） |

host は `B` を 1 回送り、デバイスが消えて同じ位置にブートローダーが出るのを待ちます。約 1 秒たってもデバイスが残っていた
ときだけ、もう一度送ります。

## host の道具

- ch32rv の `monitor --source hid [--port VID:PID|<HID のパス>]`。`--port` を省くと上の usage を持つ 1 台を探す。パスは
  hidapi の示すもの（Linux なら `/dev/hidrawN`）。`CH32RV_HID_STATS` で poll と失敗の数、`CH32RV_HID_TRACE` でフレームを出す。
- IDE では `ch32rv-hid://<USB の位置>` の口に出て、Serial Monitor で HID シリアルを読み書きできる。
- Linux では hidraw を開く権限が要ります。ch32rv の udev の規則（`doctor --emit-udev`）は、VID:PID ではなく上の usage で
  `uaccess` を付けます。hidraw が開けないとき（規則が無い）は、USB の node から HID の interface をカーネルから外し、class の
  制御要求で同じことをします（node の権限が要る）。ch32rv はそのとき Ctrl-C / SIGTERM でループを終え、ドライバーを戻してから
  終わります。SIGKILL などで殺すと hidraw が無いまま残り、挿し直すまで見つかりません。

## 速さ（参考）

UIAPduino（SerialSoftUSB、低速の USB、PC の USB 2.0 ハブの TT の先）で片方向 13〜15 KB/s（試験の host）、ch32rv の monitor で
USB の node 経由で 10〜15 KB/s、hidraw 経由（udev の規則で開けたとき）で 10〜14 KB/s です。低速の USB の制御転送 1 回は 8 バイトずつなので、1 フレームは SET で
約 1.6 ms、GET で約 1.7 ms かかります。
