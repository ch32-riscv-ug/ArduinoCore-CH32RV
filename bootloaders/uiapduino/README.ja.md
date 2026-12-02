# UIAPduino のブートローダー

[English](README.md)

UIAPduino Pro Micro CH32V003 V1.4 の BOOT 領域（0x1FFFF000、1920 バイト）に書く像を 4 つ置いています。入れ替えは、デバッグプローブ
なしで基板だけでするなら例の [UIAPduinoBootloader](../../libraries/CH32RV/examples/08.Boards/UIAPduinoBootloader/README.ja.md)、
プローブでするなら `ch32rv flash`（下の「書き方」）。IDE のツール > ブートローダを書き込むは、このコアのもの（softreboot）を書きます。4 つとも書き込みの約束事は同じ（HID の
報告 0xaa。VID:PID は rv003usb のものだけ 1209:b003、ほかは 1209:b803）で、スケッチの書き込みはどれでも今までどおりです（ch32rv は両方の
ID と記述子で見つける）。違うのは、いつブートローダーに留まるかです。

| 像 | 例の `IMAGE` | 留まるとき |
|---|---|---|
| `uiapduino-softreboot.bin` | `image_softreboot` | RESET の端子でのリセットと、アプリが頼んだとき（下）。ほかはすぐアプリへ |
| `uiapduino-factory-v1.41.bin` | `image_factory` | RESET の端子でのリセットだけ（出荷時のもの） |
| `uiapduino-uiap-anyreset-v1.41.bin` | `image_anyreset` | どのリセットの後もしばらく（電源投入でも、host がいなければ待ってからアプリへ） |
| `rv003usb-7f78d7b5.bin` | `image_rv003usb` | どのリセットの後も約 5 秒（電源投入でも）。host が書き込みを始めたら終わるまで |

- **出荷時 V1.41**: UIAP が公開している像（https://www.uiap.jp/doc/bootloader-commit-7ae2940676df0e1dcdad906ea7b1c9fff6c0b971.bin 、
  MD5 d1ca5bc3d0b303330d5fe35172694534、sha256 968da9139808dd1916cf2e8e39a1a3aa2faad7b7cdd345b906ed3042bac99f8f）。ベンチの板から
  読んだ像と 1 バイトも違いません。ソースは [YuukiUmeta-UIAP/rv003usb](https://github.com/YuukiUmeta-UIAP/rv003usb) の 7ae2940 の
  `bootloader/`。
- **UIAP の変更版 V1.41**: UIAP が公開している像（https://www.uiap.jp/doc/bootloader-md5sum-2a028642169a94897eb96066520e1411.bin 、
  MD5 2a028642169a94897eb96066520e1411、sha256 fb4bdfb65c5383c0e8532e64cda6bc361d1d59d003eb91c8c6ea648bf5b9252b）。出荷時の像と
  逆アセンブルで比べると、違いは起動時の RCC_RSTSCKR.PINRSTF の判定が無いことだけです（どのリセットでも待つ）。ベンチの UIAPduino で段の電源を切り入れすると、
  変更版は b803 のまま 45 秒たってもアプリへ移らず（host が列挙している間は留まる）、出荷時と softreboot は約 2 秒でアプリが
  動いた（2026-12-02）。
- **rv003usb そのまま**: [cnlohr/rv003usb](https://github.com/cnlohr/rv003usb) 7f78d7b5（ch32fun a8242046）の `bootloader/` を、設定も
  変えずに作ったもの（GCC 14.3、xPack の riscv-none-elf、`make bootloader.bin`。1900 / 1920 B、MD5 51880c68303404761377c8df4e86e561）。
  D+ PD3・D- PD4・D- のプルアップを PD5 から駆動、PID は rv003usb の 1209:b003、報告は 0xa8・0xaa・0xab。どのリセットの後も
  約 5 秒（ループの回数で数える）留まり、host が書き込みの処理（scratchpad の実行）を始めると時間切れが止まって終わるまで
  留まる。ベンチの UIAPduino で確かめた（2026-12-02）: 電源の切り入れで b003 が約 5.6 秒出てからアプリ、SerialSoftUSB の
  CMD `B` で 0.3 秒ほどで b003 が出て、ch32rv 0.46.0 の `boot hid flash` で 7 回とも書けた（14.6 KB の書き換えは約 14 秒、
  時間切れに当たらず検証まで通った）。電源を入れるたびにスケッチの起動が約 5 秒遅れる。
- **Soft reset entry**: このコアで作ったもの（以下）。


## ソフトリセットで入れるもの（実験的）

`uiapduino-softreboot.bin` は、出荷時の HID ブートローダーと置き換えるものです。出荷時のものと同じ約束事（1209:b803、HID の報告 0xaa、記述子と製品名の文字列も同じ）
で話すので、書き込みは今までどおりです（`ch32rv boot hid flash`、IDE の ch32rv-hid の口）。次のときに留まります。

- RESET の端子でリセットしたとき（RCC_RSTSCKR.PINRSTF）。出荷時のものと同じで、RESET を押して書き込めます。
- アプリが頼んだとき。0x20000780 に 0xB007B007 を置いて、BOOT 領域へソフトリセットします（FLASH_STATR.BOOT_MODE）。
  SerialSoftUSB は、host が CMD のフレーム `B` を送るとこれをします。なので IDE は、動いているスケッチに RESET なしで
  書き込めます（ch32rv が対応すれば、まずこれを送ります）。

それ以外（電源投入、プローブのリセット、ウォッチドッグ）は、すぐアプリを起動します。host が話しかけた後は書き込みが
終わるまで留まり、host がいなければ約 5 秒でアプリへ移ります。

## 書き方

SWIO のデバッグプローブが要ります。同梱の ch32rv 0.46.0 は、OEP のプローブ経由で書けました（出荷時の像も書き戻せて、
読み戻しで一致。2026-12-02）。WCH-LinkE 経由では、BOOT 領域に書ける後の ch32rv（未リリース）が要ります。

```sh
ch32rv read --range 0x1FFFF000+1920 -o factory-bootloader.bin      # 先に出荷時のものを控える
ch32rv flash uiapduino-softreboot.bin --format bin --at 0x1FFFF000
```

ほかの像も同じように `ch32rv flash <像> --format bin --at 0x1FFFF000` で書きます（出荷時に戻すなら
`uiapduino-factory-v1.41.bin`。控えた像でも同じ）。IDE では、ツール > 書き込み装置 > WCH-Link を選び、ツール > ブートローダを
書き込むで softreboot を書きます（`arduino-cli burn-bootloader -P wch-link`。ほかのプローブは
`--upload-property upload.probe_args="--probe <address>"`。OEP のプローブで確かめた）。

## 作り方

[rv003usb](https://github.com/cnlohr/rv003usb) 7f78d7b5（ch32fun a8242046）の `bootloader/` に
`src/rv003usb-uiapduino.patch` を当てて作りました（GCC 14.3、xPack の riscv-none-elf、1916 バイトのうち 1904 バイト）。

- `main()` に上の入り方の判定。起動時に消す RAM を 0x20000780 より下に限る（`rv003usb_uiap.S` は `rv003usb/rv003usb.S`
  の写しで、スタックをそこに置く）。
- D+ が PD3、D- が PD4 で固定のプルアップ（USB_PIN_DPU なし）、PID b803、HID の報告は 0xaa だけ。製造者とシリアルの
  文字列は無し（その分のバイトで、host が話した後は留まる `BOOTLOADER_TIMEOUT_USB 0` を入れた）。

ベンチの UIAPduino で確かめたこと（2026-12-02）: `B` の後の書き込みが 11 回とも成功（ブートローダーは 0.3〜0.6 秒で出る）、
RESET の端子での入り方（hid の試験）、素のリセットでアプリへ行くこと、ch32rv でこれと出荷時の像を書き換えられること。
rv003usb とその UIAP のフォークは MIT ライセンスです（`LICENSE.rv003usb`。4 つの像とも）。
