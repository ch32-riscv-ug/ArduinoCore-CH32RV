# UIAPduino のブートローダー

[English](README.md)

UIAPduino Pro Micro CH32V003 V1.4 の BOOT 領域（0x1FFFF000、1920 バイト）に書く像です。3 つとも UIAP の
[rv003usb のフォーク](https://github.com/YuukiUmeta-UIAP/rv003usb)（7ae2940、出荷時の V1.41 のソース）のもので、書き込みの
約束事（1209:b803、HID の報告 0xaa）も同じです。違うのは留まるときだけです。像の比べ方・選び方・入れ方は
[USB のブートローダー](../README.ja.md) にまとめてあります。

| 像 | 例 SoftUsbBootloader の `IMAGE` | 出どころ |
|---|---|---|
| `uiapduino-softreboot.bin` | `image_uiapduino_softreboot` | V1.41 のソースに、アプリの頼みで留まる判定を足して、このコアで作った（下）。例 UIAPduinoProMicroBootloader が既定で書くもの |
| `uiapduino-factory-v1.41.bin` | `image_uiapduino_factory` | UIAP が公開している出荷時の像（https://www.uiap.jp/doc/bootloader-commit-7ae2940676df0e1dcdad906ea7b1c9fff6c0b971.bin 、MD5 d1ca5bc3d0b303330d5fe35172694534、sha256 968da9139808dd1916cf2e8e39a1a3aa2faad7b7cdd345b906ed3042bac99f8f） |
| `uiapduino-uiap-anyreset-v1.41.bin` | `image_uiapduino_anyreset` | UIAP が公開している変更版（https://www.uiap.jp/doc/bootloader-md5sum-2a028642169a94897eb96066520e1411.bin 、MD5 2a028642169a94897eb96066520e1411、sha256 fb4bdfb65c5383c0e8532e64cda6bc361d1d59d003eb91c8c6ea648bf5b9252b）。出荷時の像との違いは、起動時の RCC_RSTSCKR.PINRSTF の判定が無いことだけ |

## softreboot

出荷時のものと同じ約束事・記述子・文字列で話し、次のときに留まります。

- RESET の端子でリセットしたとき（RCC_RSTSCKR.PINRSTF）。出荷時のものと同じです。
- アプリが頼んだとき。アプリは 0x20000780 に 0xB007B007 を置いて、BOOT 領域へソフトリセットします（FLASH_STATR.BOOT_MODE）。
  CH32RVSoftUsbDevice は、SerialSoftUSB の CMD `B` か、DFU ランタイムへの DFU_DETACH が届くとこれをします。

それ以外（電源投入、プローブのリセット、ウォッチドッグ）は、すぐスケッチを起動します。留まった後は、host が話しかければ
書き込みが終わるまで、host がいなければ約 0.5 秒で、スケッチへ移ります。

### 作り方

UIAP の 7ae2940 の `bootloader/` に `src/uiapduino-softreboot.patch` を当てて作ります（GCC 13.2、xPack の riscv-none-elf。
1916 / 1916 B、MD5 ed13b1cd063b8820160cf2b136e66873）。アセンブリ・記述子・PID は UIAP のもののままで、変えるのは次だけです。

- `main()` の留まる判定に、アプリの頼み（0x20000780 の 0xB007B007）を足す。
- 起動時に消す RAM とスタックを 0x20000780 より下にする（`rv003usb_uiap.S` は UIAP の `rv003usb/rv003usb.S` の写し）。

## コマンドで書く

デバッグプローブ（WCH-LinkE、OEP のプローブ）を SWIO（PD1）につなぎます。

```sh
ch32rv read --range 0x1FFFF000+1920 -o boot-orig.bin      # 先に今のものを控える
ch32rv flash uiapduino-softreboot.bin --format bin --at 0x1FFFF000
```

## ライセンス

rv003usb とその UIAP のフォークは MIT ライセンスです（`LICENSE.rv003usb`。3 つの像とも）。
