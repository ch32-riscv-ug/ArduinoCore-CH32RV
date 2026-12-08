# SoftUsbBootloader

[English](README.md)

ソフトウェアの USB の板の HID ブートローダー（BOOT 領域）を、デバッグプローブなしで、基板だけで入れ替えます。入れられるのは
[bootloaders/uiapduino](../../../../bootloaders/uiapduino/README.ja.md) と [bootloaders/rv003usb](../../../../bootloaders/rv003usb/README.ja.md)
の像で、ビルドする石のものだけがスケッチに入ります。

| `IMAGE` | 石 | もの |
|---|---|---|
| `image_uiapduino_softreboot` | CH32V003 | このコアのもの（UIAP の V1.41 にアプリの頼みで留まる判定を足した）。RESET の端子でのリセットと、アプリが頼んだとき（`SerialSoftUSB` の CMD `B`）に留まる |
| `image_uiapduino_factory` | CH32V003 | UIAP の出荷時の V1.41。RESET の端子でのリセットの後だけ留まる |
| `image_uiapduino_anyreset` | CH32V003 | UIAP の変更版 V1.41。どのリセットの後もしばらく留まる |
| `image_rv003usb_v003` | CH32V003 | rv003usb のものそのまま（1209:b003）。D- のプルアップを PD5 から。どのリセットの後も約 5 秒留まる |
| `image_rv003usb_v006` | CH32V006 | rv003usb のものそのまま（1209:b003）。PD7 を Low にしたままのリセットと、アプリが頼んだときに留まる。LED は PC0 |
| `image_rv003usb_v006_led_pc4` | CH32V006 | 上と同じで、LED が PC4 |
| `IMAGE_BACKUP` | | このスケッチが最初に動いたときに控えたもの |

UIAPduino の 3 つは UIAPduino の配線（D- のプルアップが固定）のもの、rv003usb のものは D- のプルアップを PD5 から出す配線の
ものです。既定は板のもの（ツール > ブートローダを書き込むが書くもの）です。

| 板 | 既定の `IMAGE` |
|---|---|
| UIAPduino Pro Micro CH32V003 V1.4 | `image_uiapduino_softreboot` |
| WeAct CH32V003F4U6 CoreBoard | `image_rv003usb_v003` |
| WeAct CH32V006F8U6 CoreBoard | `image_rv003usb_v006_led_pc4` |

ほかの板では、配線が分からないのでビルドが止まります。その板の配線に合う `IMAGE` をスケッチで定義すると書けます（USB の
端子は `setup()` の `setPins()`）。

**UIAPduino で IDE から自動で（RESET なしで）書き込むには、ブートローダーを softreboot に更新します（UIAPduino の既定。
そのまま書き込めば入れ替わります）。** 出荷時のもの（`image_uiapduino_factory`）は RESET の端子でのリセットでしか留まらない
ので、毎回 RESET を押したまま USB をつなぐ必要があります。softreboot と rv003usb のものでは、`SerialSoftUSB` を動かしている
スケッチ（[SoftUsbEcho](../SoftUsbEcho/README.ja.md) など）へは、その `ch32rv-hid://` の port のまま RESET なしで書けます。

## 必要なものと配線

板と USB ケーブルだけです。ボードは上の表の板、port は基板の USB（HID のブートローダーか、動いているスケッチの HID シリアル）
を選びます。

## 操作と期待する結果

1. 既定と違うものを入れるなら、スケッチで `#define IMAGE` を有効にして選びます。いつもどおり書き込みます。
2. 起動すると、BOOT 領域が選んだものと同じなら何もしません。違えば、今のものをフラッシュの最後（`CH32RV_FLASH_STORE`、書き込む
   イメージの外）に控え（控えが無いときだけ）、選んだものを書いて読み戻します。1 秒ほどで終わります。
3. LED（`LED_BUILTIN`）が短く数回点滅して消えれば、選んだものになっています。速く点滅し続けたら書いていないか失敗で、理由を
   `SerialSoftUSB` に出します。
4. `SerialSoftUSB`（IDE の HID シリアルの port、`ch32rv monitor --source hid`）に、2 秒ごとに次を出します。`chosen image` は
   選んだ像の CRC-32、`BOOT area before` / `after` は書く前と、書いた後に読み戻した BOOT 領域の CRC-32 です。既知の像なら名前が
   付きます。`after` が選んだ像と同じ値なら入れ替わっています。

控えたものに戻すときは `IMAGE_BACKUP` を選んで書き込み直します。スケッチを書き換えても、控え（像と、印と CRC の 1 ページ。
印と CRC が合うときだけ控えとみなす）は消えません。フラッシュ全体を消す書き込み（デバッグプローブの Erase All）をすると消えます。

## 気をつけること

- BOOT 領域から起動する option bytes（`start-mode=boot`）が要ります。CH32V006 の像は、PD7 を GPIO にする設定
  （`reset-pin=off`）も要ります。足りなければスケッチは書かず、理由を出します（option bytes は変えません。デバッグプローブの
  ツール > ブートローダを書き込むが設定します）。
- 書いている間に電源が切れると、BOOT 領域が壊れ、USB で書き込めなくなります。そのときはデバッグプローブで書き直します
  （`ch32rv flash`、または IDE のツール > ブートローダを書き込む）。
- 書き方は [ch32_user_bootloader_flasher](https://github.com/monte-monte/ch32_user_bootloader_flasher)（MIT）と同じで、FLASH の
  BOOT_MODEKEYR で BOOT 領域の鍵を外し、石のページ（CH32V003 は 64 バイト、CH32V006 は 256 バイト）で消して書きます。
- `images.h` は `tools/generate/softusb_bootloader_images.py` が bootloaders の像から作ります（手で変えない）。

English: [README.md](README.md)
