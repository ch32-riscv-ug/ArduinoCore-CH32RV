# SoftUsbBootloader

[English](README.md)

ソフトウェアの USB の板の HID ブートローダー（BOOT 領域）を、石の上で書き換えます。USB のブートローダーがすでに入っている板
なら、デバッグプローブなしで基板だけで入れ替えられます。初めて入れるときは、このスケッチをデバッグプローブで書き込みます。
入れられるのは [bootloaders/uiapduino](../../../../bootloaders/uiapduino/README.ja.md) と
[bootloaders/rv003usb](../../../../bootloaders/rv003usb/README.ja.md) の像で、ビルドする石のものだけがスケッチに入ります。UIAPduino と WeAct の CH32V003F4U6 / CH32V006F8U6 CoreBoard には、像を選んである同じスケッチが、CH32RV の例の 08.Boards の板のフォルダーにあります（`<板>Bootloader`）。像の違いと選び方は [USB のブートローダー](../../../../bootloaders/README.ja.md) にあります。

| `IMAGE` | 石 | もの |
|---|---|---|
| `image_uiapduino_softreboot` | CH32V003 | このコアのもの（UIAP の V1.41 にアプリの頼みで留まる判定を足した）。RESET の端子でのリセットと、アプリが頼んだとき（CMD `B` か DFU_DETACH）に留まる |
| `image_uiapduino_factory` | CH32V003 | UIAP の出荷時の V1.41。RESET の端子でのリセットの後だけ留まる |
| `image_uiapduino_anyreset` | CH32V003 | UIAP の変更版 V1.41。どのリセットの後もしばらく留まる |
| `image_rv003usb_v003` | CH32V003 | rv003usb のものそのまま（1209:b003）。D- のプルアップを PD5 から。どのリセットの後も約 5 秒留まる |
| `image_rv003usb_v006` | CH32V006 | rv003usb のものそのまま（1209:b003）。PD7 を Low にしたままのリセットと、アプリが頼んだときに留まる。LED は PC0 |
| `image_rv003usb_v006_led_pc4` | CH32V006 | 上と同じで、LED が PC4（WeAct CH32V006F8U6 CoreBoard の LED1） |
| `IMAGE_BACKUP` | | このスケッチが最初に動いたときに控えたもの |

UIAPduino の 3 つは UIAPduino の配線（D- のプルアップが固定）のもの、rv003usb のものは D- のプルアップを PD5 から出す配線
（CH32RVSoftUsbDevice の既定の端子）のものです。既定の `IMAGE`:

| ボード | 既定の `IMAGE` |
|---|---|
| UIAPduino Pro Micro CH32V003 V1.4 | `image_uiapduino_softreboot` |
| Generic CH32V003、WeAct CH32V003F4U6 CoreBoard | `image_rv003usb_v003` |
| Generic CH32V006 | `image_rv003usb_v006` |
| WeAct CH32V006F8U6 CoreBoard | `image_rv003usb_v006_led_pc4` |

違う配線の板では、その配線に合う `IMAGE` を
定義し、USB の端子を `setup()` の `setPins()` で渡します。違う配線のブートローダーを書くと、USB で書き込めなくなります。

**UIAPduino で IDE から自動で（RESET なしで）書き込むには、ブートローダーを softreboot に更新します（UIAPduino の既定。
そのまま書き込めば入れ替わります）。** 出荷時のもの（`image_uiapduino_factory`）は RESET の端子でのリセットでしか留まらない
ので、毎回 RESET を押したまま USB をつなぐ必要があります。softreboot と rv003usb のものでは、ソフトウェアの USB を動かして
いるスケッチ（[SoftUsbEcho](../SoftUsbEcho/README.ja.md) など）へは、その `ch32rv-hid://` の port のまま RESET なしで書けます。

## 必要なものと配線

板と USB ケーブルです。ブートローダーがすでに入っていれば、port は基板の USB（HID のブートローダーか、動いているスケッチの
`ch32rv-hid://`）を選びます。初めて入れるときは、デバッグプローブ（WCH-LinkE、OEP のプローブ）を SWIO（PD1）・GND・3.3 V に
つなぎ、ツール > 書き込み装置でプローブを選びます。

## 操作と期待する結果

1. 既定と違うものを入れるなら、スケッチで `#define IMAGE` を有効にして選びます。いつもどおり書き込みます。
2. 起動すると、BOOT 領域が選んだものと同じなら何もしません。違えば、今のものをフラッシュの最後（`CH32RV_FLASH_STORE`、書き込む
   イメージの外）に控え（控えが無いときだけ）、選んだものを書いて読み戻します。1 秒ほどで終わります。
3. LED（`LED_BUILTIN` のある板）が短く数回点滅して消えれば、選んだものになっています。速く点滅し続けたら書いていないか失敗で、
   理由を `SerialSoftUSB` に出します。
4. `SerialSoftUSB`（IDE の `ch32rv-hid://` の port、`ch32rv monitor --source hid`）に、2 秒ごとに次を出します。`chosen image` は
   選んだ像の CRC-32、`BOOT area before` / `after` は書く前と、書いた後に読み戻した BOOT 領域の CRC-32 です。既知の像なら名前が
   付きます。`after` が選んだ像と同じ値なら入れ替わっています。

控えたものに戻すときは `IMAGE_BACKUP` を選んで書き込み直します。スケッチを書き換えても、控え（像と、印と CRC の 1 ページ。
印と CRC が合うときだけ控えとみなす）は消えません。フラッシュ全体を消す書き込み（デバッグプローブの Erase All）をすると消えます。

## 気をつけること

- BOOT 領域が選んだ像になったら、START_MODE を出荷時の `start-mode=boot` にします（違っていれば option bytes を書き換えて
  一度リセット）。`start-mode=user` のままだと、ブートローダーはアプリが頼んだときだけ動き、リセットやボタンでは入れません。
  ほかの option bytes は変えません。CH32V006 の PD7 は、出荷時は NRST です。PD7 の
  ボタンでブートローダーに入るには、ツール > Reset Pin を GPIO にしたスケッチを書きます。
- 書いている間に電源が切れると、BOOT 領域が壊れ、USB で書き込めなくなります。そのときはこのスケッチをデバッグプローブで
  書き込み直します（`ch32rv flash` で像を直接書いてもよい）。
- BOOT 領域は、コアの `ch32rv_flash_write_unit()` で消す単位（CH32V003 は 64 バイト、CH32V006 は 256 バイト）ごとに消して書きます。
  BOOT 領域を書く手順は [ch32_user_bootloader_flasher](https://github.com/monte-monte/ch32_user_bootloader_flasher)（MIT）を参考にしました。
- `images.h` は `tools/generate/softusb_bootloader_images.py` が bootloaders の像から作ります（手で変えない）。
