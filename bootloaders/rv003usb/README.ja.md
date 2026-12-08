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

板が使う像（ツール > ブートローダを書き込むが書くもの）:

| 板 | 像 |
|---|---|
| WeAct CH32V003F4U6 CoreBoard | `rv003usb-v003-7f78d7b5.bin` |
| WeAct CH32V006F8U6 CoreBoard | `rv003usb-v006-led-pc4-7f78d7b5.bin`（板の LED1 が PC4） |

- **アプリが頼んだとき**: アプリがリセットの印を消して（RCC_RSTSCKR.RMVF）、BOOT 領域へソフトリセットします
  （FLASH_STATR.BOOT_MODE）。V006 の像は、RSTSCKR がソフトリセットの印だけのときに留まります。CH32RVSoftUsbDevice
  （`SerialSoftUSB`）は、host が CMD のフレーム `B` を送るとこれをします。なので IDE は、動いているスケッチに RESET なしで
  書き込めます。

## option bytes

BOOT 領域から起動する設定（`start-mode=boot`）が要ります。V006 の像は、PD7 を GPIO にする設定（`reset-pin=off`）も要ります
（PD7 が NRST から外れ、ブートローダーとスケッチが読む。WeAct の板では KEY ボタン）。ツール > ブートローダを書き込むは、この設定をしてから
像を書きます。

## 書き方

USB のブートローダーがすでに入っている板（この表の像か UIAPduino のもの）なら、例の
[SoftUsbBootloader](../../libraries/CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.ja.md) で基板だけで入れ替えられます。
初めて入れるときや、BOOT 領域が壊れたときは、デバッグプローブ（WCH-LinkE、OEP のプローブ）を SWIO（PD1）・GND・3.3 V につなぎます。IDE では、板を選んでツール > 書き込み装置 >
WCH-Link、ツール > ブートローダを書き込む。コマンドなら:

```sh
ch32rv read --range 0x1FFF0000+3328 -o boot-orig.bin                  # 先に元の BOOT 領域を控える（V003 は 0x1FFFF000+1920）
ch32rv target option set start-mode=boot reset-pin=off --yes          # V003 の板は start-mode=boot だけ
ch32rv flash rv003usb-v006-led-pc4-7f78d7b5.bin --format bin --at 0x1FFF0000
```

## 作り方

rv003usb 7f78d7b5（ch32fun a8242046）、GCC 14.3（xPack の riscv-none-elf）。V003 は `bootloader/` で `make bootloader.bin`、V006 は
`bootloader_v006/` で `make bootloader.bin`（LED を PC4 にしたものは、先に `src/rv003usb-v006-led-pc4.patch` を当てる）。rv003usb は MIT ライセンスです
（`LICENSE.rv003usb`）。
