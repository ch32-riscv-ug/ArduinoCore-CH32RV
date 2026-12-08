# rv003usb のブートローダー

[English](README.md)

[rv003usb](https://github.com/cnlohr/rv003usb) の HID ブートローダー（1209:b003）の像です。rv003usb の配線（D+ PD3、D- PD4、D- の
1.5 kΩ のプルアップを PD5 から）の板で使います。書き込みの約束事は UIAPduino のものと同じ（HID の報告 0xaa）です。像の比べ方・
選び方・入れ方は [USB のブートローダー](../README.ja.md) にまとめてあります。

| 像 | 石（BOOT 領域） | 例 SoftUsbBootloader の `IMAGE` | 出どころ |
|---|---|---|---|
| `rv003usb-v003-7f78d7b5.bin` | CH32V003（0x1FFFF000、1920 B） | `image_rv003usb_v003` | `bootloader/` を設定を変えずに作ったもの（1900 / 1920 B、MD5 51880c68303404761377c8df4e86e561） |
| `rv003usb-v006-7f78d7b5.bin` | CH32V006（0x1FFF0000、3328 B） | `image_rv003usb_v006` | `bootloader_v006/` を設定を変えずに作ったもの（2956 / 3324 B、MD5 7723ac57bb331c92619a5bb1e1318031）。ブートローダーの LED は PC0 |
| `rv003usb-v006-led-pc4-7f78d7b5.bin` | CH32V006（0x1FFF0000、3328 B） | `image_rv003usb_v006_led_pc4` | 上に `src/rv003usb-v006-led-pc4.patch` を当て、LED を PC4 にしたもの（2968 / 3324 B、MD5 19c1d0fd00e4c125c2dced47d0e7c214）。WeAct CH32V006F8U6 CoreBoard の LED1 で、PC0 を使う回路の板でもブートローダーの間 PC0 を駆動しない |

## 留まるとき

- **V003**: どのリセットの後も約 5 秒（電源投入でも）。host が書き込みを始めたら、終わるまで留まります。
- **V006**: PD7 を Low にしたままリセットしたとき（PD7 が GPIO の設定のとき）と、アプリが頼んだとき（RCC_RSTSCKR がソフト
  リセットの印だけのとき。CH32RVSoftUsbDevice は CMD `B` と DFU_DETACH でこうする）。host が話しかけたら書き込むまで、話しかけなければ
  約 5 秒でスケッチへ移ります。留まっている間はブートローダーの LED が点きます。ほかのリセットでは、すぐスケッチです。

## コマンドで書く

デバッグプローブ（WCH-LinkE、OEP のプローブ）を SWIO（PD1）につなぎます。

```sh
ch32rv read --range 0x1FFF0000+3328 -o boot-orig.bin                  # 先に今のものを控える（V003 は 0x1FFFF000+1920）
ch32rv flash rv003usb-v006-led-pc4-7f78d7b5.bin --format bin --at 0x1FFF0000
```

## 作り方

rv003usb 7f78d7b5（ch32fun a8242046）、GCC 14.3（xPack の riscv-none-elf）。V003 は `bootloader/` で `make bootloader.bin`、V006 は
`bootloader_v006/` で `make bootloader.bin`（LED を PC4 にしたものは、先に `src/rv003usb-v006-led-pc4.patch` を当てる）。

## ライセンス

rv003usb は MIT ライセンスです（`LICENSE.rv003usb`）。
