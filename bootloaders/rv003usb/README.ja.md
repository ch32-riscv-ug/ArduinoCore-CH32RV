# rv003usb のブートローダー

[English](README.md)

[rv003usb](https://github.com/cnlohr/rv003usb) の HID ブートローダー（1209:b003）の像です。D+ が PD3、D- が PD4、D- の 1.5 kΩ の
プルアップを PD5 から駆動する配線（rv003usb の既定）の板で使います。書き込みの約束事は UIAPduino のものと同じ（HID の報告
0xaa のスクラッチパッド）で、`ch32rv boot hid flash` と IDE の `ch32rv-hid://` の口で書きます。

| 像 | 石（BOOT 領域） | 中身 | 留まるとき |
|---|---|---|---|
| `rv003usb-v003-7f78d7b5.bin` | CH32V003（0x1FFFF000、1920 B） | rv003usb の `bootloader/` そのまま | どのリセットの後も約 5 秒（電源投入でも）。host が書き込みを始めたら終わるまで |
| `rv003usb-v006-7f78d7b5.bin` | CH32V006（0x1FFF0000、3328 B） | rv003usb の `bootloader_v006/` そのまま（ブートローダーの LED は PC0） | PD7 を Low にしたままリセットしたときと、アプリが頼んだとき。ほかはすぐアプリへ |
| `rv003usb-v006-led-pc4-7f78d7b5.bin` | CH32V006（0x1FFF0000、3328 B） | 上のものの、ブートローダーの LED を PC4 にしたもの | 上と同じ |

- **V003**: 設定を変えずに作ったもの（1900 / 1920 B、MD5 51880c68303404761377c8df4e86e561）。電源を入れるたびに、スケッチの
  起動が約 5 秒遅れます。
- **V006**: 設定を変えずに作ったもの（2956 / 3324 B、MD5 7723ac57bb331c92619a5bb1e1318031）。留まっている間はブートローダーの
  LED が点き、入ってから約 5 秒 host が書き込みを始めなければアプリへ移ります。LED を PC4 にしたものは
  `src/rv003usb-v006-led-pc4.patch` を当てたもの（2968 / 3324 B、MD5 19c1d0fd00e4c125c2dced47d0e7c214）。PC0 を使う回路の板では、
  ブートローダーの間 PC0 が出力になるのを避けられます。

板と像:

| 板 | 像 |
|---|---|
| WeAct CH32V003F4U6 CoreBoard | `rv003usb-v003-7f78d7b5.bin` |
| WeAct CH32V006F8U6 CoreBoard | `rv003usb-v006-led-pc4-7f78d7b5.bin`（板の LED1 が PC4） |
| そのほか rv003usb の配線の板 | 石の `rv003usb-v003-7f78d7b5.bin` / `rv003usb-v006-7f78d7b5.bin` |

- **アプリが頼んだとき**: アプリがリセットの印を消して（RCC_RSTSCKR.RMVF）、BOOT 領域へソフトリセットします
  （FLASH_STATR.BOOT_MODE）。V006 の像は、RSTSCKR がソフトリセットの印だけのときに留まります。CH32RVSoftUsbDevice は、
  host が DFU ランタイムのインターフェース（`CH32RV`）に DFU_DETACH を送るとこれをします。なので IDE は、ソフトウェアの USB を
  動かしているスケッチに、ボタンなしで書き込めます。

## option bytes

- **START_MODE**: BOOT 領域から起動する設定（`start-mode=boot`）で、出荷時の値です。`start-mode=user` にすると、ブートローダーは
  アプリが頼んだときだけ動き、リセットや電源投入では動きません。
- **V006 の PD7（RST_MODE）**: 出荷時は NRST です。その間は PD7 のボタンでブートローダーに入れず、アプリが頼んだときだけ入ります。
  ボタンでも入れるには、ツール > Reset Pin を GPIO にしたスケッチを書きます（`reset-pin=off`）。

## 書き方

例 [SoftUsbBootloader](../../libraries/CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.ja.md) が、石の上で BOOT 領域を
書き換えます。USB のブートローダーがすでに入っている板（この表の像か UIAPduino のもの）なら USB で、初めて入れるときや BOOT
領域が壊れたときはデバッグプローブ（WCH-LinkE、OEP のプローブを SWIO（PD1）・GND・3.3 V へ）で、この例を書き込みます。
コマンドで書くなら:

```sh
ch32rv read --range 0x1FFF0000+3328 -o boot-orig.bin                  # 先に元の BOOT 領域を控える（V003 は 0x1FFFF000+1920）
ch32rv flash rv003usb-v006-led-pc4-7f78d7b5.bin --format bin --at 0x1FFF0000
```

## 作り方

rv003usb 7f78d7b5（ch32fun a8242046）、GCC 14.3（xPack の riscv-none-elf）。V003 は `bootloader/` で `make bootloader.bin`、V006 は
`bootloader_v006/` で `make bootloader.bin`（LED を PC4 にしたものは、先に `src/rv003usb-v006-led-pc4.patch` を当てる）。rv003usb は MIT ライセンスです
（`LICENSE.rv003usb`）。
