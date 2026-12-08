# UIAPduino のブートローダー

[English](README.md)

UIAPduino Pro Micro CH32V003 V1.4 の BOOT 領域（0x1FFFF000、1920 バイト）に書く、UIAPduino 用の像を 3 つ置いています。入れ替えは、デバッグプローブ
なしで基板だけでするなら例の [SoftUsbBootloader](../../libraries/CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.ja.md)、
プローブでするなら `ch32rv flash`（下の「書き方」）。IDE のツール > ブートローダを書き込むは、このコアのもの（softreboot）を書きます。3 つとも書き込みの約束事は同じ（HID の
報告 0xaa、1209:b803）で、スケッチの書き込みはどれでも今までどおりです（ch32rv は ID と記述子で見つける）。違うのは、いつ
ブートローダーに留まるかです。rv003usb そのままの像（1209:b003、どのリセットの後も約 5 秒留まる）は
[bootloaders/rv003usb](../rv003usb/README.ja.md) にあり、例の `image_rv003usb` でこの板にも書けます。

| 像 | 例の `IMAGE` | 留まるとき |
|---|---|---|
| `uiapduino-softreboot.bin` | `image_uiapduino_softreboot` | RESET の端子でのリセットと、アプリが頼んだとき（下）。ほかはすぐアプリへ |
| `uiapduino-factory-v1.41.bin` | `image_factory` | RESET の端子でのリセットだけ（出荷時のもの） |
| `uiapduino-uiap-anyreset-v1.41.bin` | `image_anyreset` | どのリセットの後もしばらく（電源投入でも、host がいなければ待ってからアプリへ） |

- **出荷時 V1.41**: UIAP が公開している像（https://www.uiap.jp/doc/bootloader-commit-7ae2940676df0e1dcdad906ea7b1c9fff6c0b971.bin 、
  MD5 d1ca5bc3d0b303330d5fe35172694534、sha256 968da9139808dd1916cf2e8e39a1a3aa2faad7b7cdd345b906ed3042bac99f8f）。ベンチの板から
  読んだ像と 1 バイトも違いません。ソースは [YuukiUmeta-UIAP/rv003usb](https://github.com/YuukiUmeta-UIAP/rv003usb) の 7ae2940 の
  `bootloader/`。
- **UIAP の変更版 V1.41**: UIAP が公開している像（https://www.uiap.jp/doc/bootloader-md5sum-2a028642169a94897eb96066520e1411.bin 、
  MD5 2a028642169a94897eb96066520e1411、sha256 fb4bdfb65c5383c0e8532e64cda6bc361d1d59d003eb91c8c6ea648bf5b9252b）。出荷時の像と
  逆アセンブルで比べると、違いは起動時の RCC_RSTSCKR.PINRSTF の判定が無いことだけです（どのリセットでも待つ）。ベンチの UIAPduino で段の電源を切り入れすると、
  変更版は b803 のまま 45 秒たってもアプリへ移らず（host が列挙している間は留まる）、出荷時と softreboot は約 2 秒でアプリが
  動いた（2026-12-02）。
- **Soft reset entry**: このコアで作ったもの（以下）。


## ソフトリセットで入れるもの（実験的）

`uiapduino-softreboot.bin` は、UIAP の V1.41 のソースにアプリの頼みで留まる判定を足したものです。出荷時のものと同じ約束事
（1209:b803、HID の報告 0xaa、記述子と文字列も同じ）で話すので、書き込みは今までどおりです（`ch32rv boot hid flash`、IDE の
ch32rv-hid の口）。次のときに留まります。

- RESET の端子でリセットしたとき（RCC_RSTSCKR.PINRSTF）。出荷時のものと同じで、RESET を押して書き込めます。
- アプリが頼んだとき。0x20000780 に 0xB007B007 を置いて、BOOT 領域へソフトリセットします（FLASH_STATR.BOOT_MODE）。
  CH32RVSoftUsbDevice は、host が DFU ランタイムのインターフェース（`CH32RV`）に DFU_DETACH を送るとこれをします。なので IDE
  は、ソフトウェアの USB を動かしているスケッチに RESET なしで書き込めます。

それ以外（電源投入、プローブのリセット、ウォッチドッグ）は、すぐアプリを起動します。host が話しかけた後は書き込みが
終わるまで留まり、host がいなければ約 0.5 秒でアプリへ移ります。

## 書き方

SWIO のデバッグプローブ（WCH-LinkE、OEP のプローブ）が要ります。

```sh
ch32rv read --range 0x1FFFF000+1920 -o factory-bootloader.bin      # 先に出荷時のものを控える
ch32rv flash uiapduino-softreboot.bin --format bin --at 0x1FFFF000
```

ほかの像も同じように `ch32rv flash <像> --format bin --at 0x1FFFF000` で書きます（出荷時に戻すなら
`uiapduino-factory-v1.41.bin`。控えた像でも同じ）。IDE では、ツール > 書き込み装置 > WCH-Link を選び、ツール > ブートローダを
書き込むで softreboot を書きます（`arduino-cli burn-bootloader -P wch-link`。ほかのプローブは
`--upload-property upload.probe_args="--probe <address>"`）。

## 作り方

UIAP の [YuukiUmeta-UIAP/rv003usb](https://github.com/YuukiUmeta-UIAP/rv003usb) 7ae2940（出荷時の V1.41 のソース）の
`bootloader/` に `src/uiapduino-softreboot.patch` を当てて作りました（GCC 13.2、xPack の riscv-none-elf、1916 / 1916 B、
MD5 ed13b1cd063b8820160cf2b136e66873）。アセンブリ・記述子・PID は UIAP のもののままで、変えたのは次だけです。

- `main()` の留まる判定に、アプリの頼み（0x20000780 の 0xB007B007）を足す。
- 起動時に消す RAM とスタックを 0x20000780 より下にする（`rv003usb_uiap.S` は UIAP の `rv003usb/rv003usb.S` の写し）。

rv003usb とその UIAP のフォークは MIT ライセンスです（`LICENSE.rv003usb`。3 つの像とも）。
