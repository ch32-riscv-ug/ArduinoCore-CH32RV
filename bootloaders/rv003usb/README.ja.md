# rv003usb のブートローダー

[English](README.md)

[rv003usb](https://github.com/cnlohr/rv003usb) の HID ブートローダー（1209:b003）の像です。D+ が PD3、D- が PD4、D- の 1.5 kΩ の
プルアップを PD5 から駆動する配線（rv003usb の既定）の板で使います。書き込みの約束事は UIAPduino のものと同じ（HID の報告
0xaa のスクラッチパッド）で、`ch32rv boot hid flash` と IDE の `ch32rv-hid://` の口で書きます。

| 像 | 石 | 板 | 留まるとき |
|---|---|---|---|
| `rv003usb-v003-7f78d7b5.bin` | CH32V003（BOOT 領域 0x1FFFF000、1920 B） | WeAct CH32V003F4U6 CoreBoard | どのリセットの後も約 5 秒（電源投入でも）。host が書き込みを始めたら終わるまで |
| `rv003usb-v006-weact-7f78d7b5.bin` | CH32V006（BOOT 領域 0x1FFF0000、3328 B） | WeAct CH32V006F8U6 CoreBoard | PD7（KEY）を押したままリセットしたときと、アプリが頼んだとき。ほかはすぐアプリへ |

- **V003**: rv003usb の `bootloader/` を、設定を変えずに作ったもの（1900 / 1920 B、MD5 51880c68303404761377c8df4e86e561）。
  電源を入れるたびに、スケッチの起動が約 5 秒遅れます。
- **V006（WeAct）**: rv003usb の `bootloader_v006/` の、ブートローダーの LED を PC4（WeAct の板の LED1）にしたもの
  （`src/rv003usb-v006-weact.patch`、2968 / 3324 B、MD5 19c1d0fd00e4c125c2dced47d0e7c214）。留まっている間は LED が点きます。
  入ってから約 5 秒 host が書き込みを始めなければ、アプリへ移ります。
- **アプリが頼んだとき**: アプリがリセットの印を消して（RCC_RSTSCKR.RMVF）、BOOT 領域へソフトリセットします
  （FLASH_STATR.BOOT_MODE）。V006 の像は、RSTSCKR がソフトリセットの印だけのときに留まります。CH32RVSoftUsbDevice
  （`SerialSoftUSB`）は、host が CMD のフレーム `B` を送るとこれをします。なので IDE は、動いているスケッチに RESET なしで
  書き込めます。

## option bytes

BOOT 領域から起動する設定（`start-mode=boot`）が要ります。V006 の板は、PD7 を GPIO にする設定（`reset-pin=off`）も要ります
（KEY が NRST から外れ、ブートローダーとスケッチがボタンとして読む）。ツール > ブートローダを書き込むは、この設定をしてから
像を書きます。

## 書き方

デバッグプローブ（WCH-LinkE、OEP のプローブ）を SWIO（PD1）・GND・3.3 V につなぎます。IDE では、板を選んでツール > 書き込み装置 >
WCH-Link、ツール > ブートローダを書き込む。コマンドなら:

```sh
ch32rv read --range 0x1FFF0000+3328 -o boot-orig.bin                  # 先に元の BOOT 領域を控える（V003 は 0x1FFFF000+1920）
ch32rv target option set start-mode=boot reset-pin=off --yes          # V003 の板は start-mode=boot だけ
ch32rv flash rv003usb-v006-weact-7f78d7b5.bin --format bin --at 0x1FFF0000
```

## 今の制約

- 同梱の ch32rv の `boot hid flash` は、V006 のこのブートローダーでは flash に書けません（書いたと表示しても、中身は消えた
  まま）。V006 の板のスケッチは、直るまでデバッグプローブで書いてください（ツール > 書き込み装置 > WCH-Link、
  書き込み装置を使って書き込む）。ブートローダーに入ること・列挙・アプリからの CMD `B` は動きます。
- V003 の像の「PD7 のボタン＋アプリの頼み」で留まる形（V006 と同じ入り方）は、1920 B に入れると電源投入の待ちが無くなり
  （入ったら書き終わるまで留まる）、手元の V003 の板では入った直後にアプリへ戻ったので、置いていません。

## 作り方

rv003usb 7f78d7b5（ch32fun a8242046）、GCC 14.3（xPack の riscv-none-elf）。V003 は `bootloader/` で `make bootloader.bin`、V006 は
`bootloader_v006/` に `src/rv003usb-v006-weact.patch` を当てて `make bootloader.bin`。rv003usb は MIT ライセンスです
（`LICENSE.rv003usb`）。
