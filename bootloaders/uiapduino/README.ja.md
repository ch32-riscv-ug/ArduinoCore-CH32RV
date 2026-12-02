# ソフトリセットで入れる UIAPduino のブートローダー（実験的）

[English](README.md)

`uiapduino-softreboot.bin` は、UIAPduino Pro Micro CH32V003 V1.4 の BOOT 領域（0x1FFFF000、1920 バイト）の HID
ブートローダーと置き換えるものです。出荷時のものと同じ約束事（1209:b803、HID の報告 0xaa、記述子と製品名の文字列も同じ）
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

IDE では、ツール > 書き込み装置 > WCH-Link を選び、ツール > ブートローダを書き込む（`arduino-cli burn-bootloader -P wch-link`。
ほかのプローブは `--upload-property upload.probe_args="--probe <address>"`。OEP のプローブで確かめた）。元に戻すときは、控えた出荷時の像を
同じように書きます。

## 作り方

[rv003usb](https://github.com/cnlohr/rv003usb) 7f78d7b5（ch32fun a8242046）の `bootloader/` に
`src/rv003usb-uiapduino.patch` を当てて作りました（GCC 14.3、xPack の riscv-none-elf、1916 バイトのうち 1904 バイト）。

- `main()` に上の入り方の判定。起動時に消す RAM を 0x20000780 より下に限る（`rv003usb_uiap.S` は `rv003usb/rv003usb.S`
  の写しで、スタックをそこに置く）。
- D+ が PD3、D- が PD4 で固定のプルアップ（USB_PIN_DPU なし）、PID b803、HID の報告は 0xaa だけ。製造者とシリアルの
  文字列は無し（その分のバイトで、host が話した後は留まる `BOOTLOADER_TIMEOUT_USB 0` を入れた）。

ベンチの UIAPduino で確かめたこと（2026-12-02）: `B` の後の書き込みが 11 回とも成功（ブートローダーは 0.3〜0.6 秒で出る）、
RESET の端子での入り方（hid の試験）、素のリセットでアプリへ行くこと、ch32rv でこれと出荷時の像を書き換えられること。
rv003usb は MIT ライセンスです（`LICENSE.rv003usb`）。
