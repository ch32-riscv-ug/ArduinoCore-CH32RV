# UIAPduinoBootloader

[English](README.md)

UIAPduino Pro Micro の USB のブートローダー（BOOT 領域、0x1FFFF000、1920 バイト）を、デバッグプローブなしで、基板だけで
入れ替えます。入れられるのは [bootloaders/uiapduino](../../../../../bootloaders/uiapduino/README.ja.md) の 4 つです。

| `IMAGE` | もの |
|---|---|
| `image_softreboot`（既定） | このコアのもの。RESET の端子でのリセットと、アプリが頼んだとき（SerialSoftUSB の CMD `B`）に留まる |
| `image_factory` | UIAP の出荷時の V1.41。RESET の端子でのリセットの後だけ留まる |
| `image_anyreset` | UIAP の変更版 V1.41。どのリセットの後もしばらく留まる |
| `image_rv003usb` | rv003usb のブートローダーそのまま（1209:b003）。どのリセットの後も約 5 秒留まる（電源投入でも） |
| `IMAGE_BACKUP` | このスケッチが最初に動いたときに控えたもの |

**IDE から自動で（RESET なしで）書き込むには、ブートローダーを `image_softreboot` に更新します（スケッチの既定。そのまま
書き込めば入れ替わります）。** 出荷時のもの（`image_factory`）は RESET の端子でのリセットでしか留まらないので、毎回 RESET を押したまま USB をつなぐ必要があります。
softreboot にすると、SerialSoftUSB を動かしているスケッチ（[SoftUsbEcho](../../../../SerialSoftUSB/examples/SoftUsbEcho/README.ja.md)
など）へは、その `ch32rv-hid://` の「HID serial」の port のまま RESET なしで書けます。USB を動かさないスケッチ（[UIAPduinoProMicro](../UIAPduinoProMicro/README.ja.md)
の点滅など）が動いているときは、softreboot でも RESET が要ります。

## 必要なものと配線

UIAPduino Pro Micro CH32V003 V1.4 と USB ケーブルだけです。ボードは「UIAPduino Pro Micro CH32V003 V1.4」、port は基板の
USB（HID のブートローダー）を選びます。

## 操作と期待する結果

1. スケッチの `#define IMAGE` で入れるものを選んで、いつもどおり書き込みます。
2. 起動すると、BOOT 領域が選んだものと同じなら何もしません。違えば、今のものをフラッシュの最後（`CH32RV_FLASH_STORE`、
   書き込むイメージの外）に控え（控えが無いときだけ）、選んだものを書いて読み戻します。1 秒ほどで終わります。
3. LED（`LED_BUILTIN`: PC0、印刷の 2）が短く数回点滅して消えれば、選んだものになっています。速く点滅し続けたら失敗で、理由を SerialSoftUSB に
   出します。
4. SerialSoftUSB（IDE の HID シリアルの port、`ch32rv monitor --source hid`）に、2 秒ごとに次を出します。
   `chosen image` は選んだ像の CRC-32、`BOOT area before` / `after` は書く前と、書いた後に読み戻した BOOT 領域の CRC-32 です。
   既知の像なら名前（softreboot・factory・anyreset・rv003usb・the kept copy）が付きます。`after` が選んだ像と同じ値なら
   入れ替わっています。

控えたものに戻すときは `IMAGE_BACKUP` を選んで書き込み直します。スケッチを書き換えても、控え（フラッシュの最後の
1984 バイト。1920 バイトの像と、印と CRC の 1 ページ。印と CRC が合うときだけ控えとみなす）は消えません。フラッシュ全体を消す書き込み（デバッグプローブの Erase All）をすると消えます。

## 気をつけること

- UIAPduino Pro Micro CH32V003 V1.4 専用です。像は CH32V003 の BOOT 領域と、この板の USB の端子のためのもので、ほかの石の
  UIAPduino（V006 など）は BOOT 領域の大きさが違います。ほかの板を選ぶとビルドが止まります。
- 書いている間（約 0.2 秒）に電源が切れると、BOOT 領域が壊れ、USB で書き込めなくなります。そのときはデバッグプローブで
  書き直します（`ch32rv flash`、または IDE のツール > ブートローダを書き込む。[bootloaders/uiapduino](../../../../../bootloaders/uiapduino/README.ja.md)）。
- 出荷時のもの（`image_factory`）に戻すと、RESET を押さないとブートローダーに入りません。IDE からの自動の書き込み
  （CMD `B`）は `image_softreboot` のときだけです。
- 書き方は [ch32_user_bootloader_flasher](https://github.com/monte-monte/ch32_user_bootloader_flasher)（MIT）と同じで、
  FLASH の BOOT_MODEKEYR で BOOT 領域の鍵を外し、64 バイトのページで消して書きます。
- ベンチの UIAPduino で確かめた（2026-12-02）: softreboot の板で `image_factory` を動かすと BOOT 領域が出荷時の像と一致し、
  控えは softreboot と一致（印と CRC 付き）。`IMAGE_BACKUP` で softreboot に戻り、2 回読んで一致。書き込みはプローブ経由。
- `images.h` は `tools/generate/uiapduino_bootloader_images.py` が bootloaders/uiapduino の像から作ります（手で変えない）。
