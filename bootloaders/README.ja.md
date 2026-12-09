# USB のブートローダー

[English](README.md)

CH32V003 と CH32V006 には USB の周辺機能がありません。ここにあるブートローダーは、BOOT 領域に入ってソフトウェアで USB の HID
を話し、PC から USB ケーブルだけでスケッチを書き込めるようにします。書き込みは、どれも同梱の ch32rv（IDE の
`ch32rv-hid://` の口）でできます。違うのは、**いつブートローダーに留まるか**と、それによって**ボタンなしで書けるか**です。

## どれを使うか

| 板 | ボードの選び方 | 使う像 | 手で入るとき |
|---|---|---|---|
| UIAPduino Pro Micro CH32V003 V1.4 | UIAPduino Pro Micro CH32V003 V1.4 | `uiapduino-softreboot.bin`（出荷時は `uiapduino-factory-v1.41.bin` が入っている） | RESET を押したまま USB をつなぎ、すぐ離す |
| WeAct CH32V006F8U6 CoreBoard | WeAct CH32V006F8U6 CoreBoard | `rv003usb-v006-led-pc4-7f78d7b5.bin` | KEY を押したまま USB をつなぐ（PD7 が GPIO のとき。下の option bytes） |
| WeAct CH32V003F4U6 CoreBoard | WeAct CH32V003F4U6 CoreBoard | `rv003usb-v003-7f78d7b5.bin` | USB をつないでから約 5 秒のうちに書き込む |
| rv003usb の配線のほかの板 | その石の Generic | 石の `rv003usb-v003-…` / `rv003usb-v006-…` | 上の WeAct の板と同じ |

rv003usb の配線は D+ PD3、D- PD4、D- の 1.5 kΩ のプルアップを PD5 から、です（ソフトウェアの USB の既定の端子と同じ）。
UIAPduino は D- のプルアップが固定で、UIAPduino の像はその配線のものです。配線の違う像を書くと、USB で書き込めなくなります。

## 像の違い

| 像 | 石 | 中身 | USB の ID | 留まるとき | ボタンなしの書き込み | 電源を入れたとき |
|---|---|---|---|---|---|---|
| `uiapduino/uiapduino-softreboot.bin` | V003 | UIAP の出荷時の V1.41 に、アプリの頼みで留まる判定を足したもの（このコアで作った） | 1209:b803 | RESET の端子でのリセット、アプリの頼み | ○ | すぐスケッチ |
| `uiapduino/uiapduino-factory-v1.41.bin` | V003 | UIAPduino の出荷時のもの | 1209:b803 | RESET の端子でのリセットだけ | × | すぐスケッチ |
| `uiapduino/uiapduino-uiap-anyreset-v1.41.bin` | V003 | UIAP の変更版（リセットの種類を見ない） | 1209:b803 | どのリセットの後も。host が USB を列挙している間はずっと | ○ | PC につないでいると、スケッチが動かない |
| `rv003usb/rv003usb-v003-7f78d7b5.bin` | V003 | rv003usb のものそのまま | 1209:b003 | どのリセットの後も約 5 秒（host が書き込みを始めたら終わるまで） | ○ | 約 5 秒遅れてスケッチ |
| `rv003usb/rv003usb-v006-7f78d7b5.bin` | V006 | rv003usb のものそのまま（ブートローダーの LED は PC0） | 1209:b003 | PD7 を Low にしたままのリセット、アプリの頼み（host が話しかけたら書き込むまで） | ○ | すぐスケッチ |
| `rv003usb/rv003usb-v006-led-pc4-7f78d7b5.bin` | V006 | 上のものの、LED を PC4 にしたもの | 1209:b003 | 上と同じ | ○ | すぐスケッチ |

**ボタンなしの書き込み**は、SerialSoftUSB を動かしているスケッチか、DFU ランタイムを宣言したスケッチ
（[CH32RVSoftUsbDevice](../libraries/CH32RVSoftUsbDevice/README.ja.md) の「ブートローダーへの移行」）が動いているときに効きます。

1. IDE で、そのスケッチの `ch32rv-hid://<USB の位置>` の口を選んで書き込みを押す。
2. ch32rv がスケッチにブートローダーへ入るよう頼む（DFU ランタイムがあれば DFU_DETACH、無ければ SerialSoftUSB のフレームの CMD `B`）。
3. スケッチが、ブートローダーへの頼み（0x20000780 の 0xB007B007、RCC_RSTSCKR の印を消す）を置いて、BOOT 領域へソフトリセットする。
4. 頼みで留まるブートローダーが、同じ USB の位置に出る。ch32rv がそこへ書いて、スケッチを起動する。

出荷時の UIAPduino の像は 3 で留まらないので、スケッチが起動し直すだけになり、ch32rv が RESET を案内します。どちらも持たない
スケッチ（キーボードだけなど）が動いているときは、どの像でも手で入ります（上の「手で入るとき」）。

## option bytes

- **START_MODE**（V003・V006）: 出荷時は BOOT 領域から起動（`start-mode=boot`）で、どの像もこれで使います。`start-mode=user` に
  すると、ブートローダーはアプリの頼みのときだけ動き、リセット・電源投入・ボタンでは動きません。板の `<板>Bootloader` の例
  （と SoftUsbBootloader）は、BOOT 領域を確かめた後に `start-mode=boot` に戻します。
- **V006 の PD7**（RST_MODE）: 出荷時は NRST で、WeAct の板の KEY はリセットボタンです。その間は KEY でブートローダーに入れず、
  ボタンなしの書き込みだけが使えます。WeAct CH32V006F8U6 CoreBoard のツール > ブートローダを書き込むは PD7 を GPIO にするので、
  その後は KEY で入れます。

## 入れ方・入れ替え方

| 方法 | いつ | 手順 |
|---|---|---|
| ツール > ブートローダを書き込む | UIAPduino・WeAct のボードで、初めて入れる・BOOT 領域が壊れた | ツール > 書き込み装置でデバッグプローブ（WCH-LinkE・OEP のプローブを SWIO（PD1）・GND・3.3 V に）を選んで実行する。板の像を書き、WeAct の板は先に option bytes を整える（start-mode=boot、V006 は PD7 を GPIO に） |
| 板の例を USB で書く | どれかの像がもう入っている | 08.Boards の板のフォルダーの `<板>Bootloader`（[UIAPduinoProMicroBootloader](../libraries/CH32RV/examples/08.Boards/UIAPduinoProMicro/UIAPduinoProMicroBootloader/README.ja.md)、[WeActCH32V003F4U6Bootloader](../libraries/CH32RV/examples/08.Boards/WeActCH32V003F4U6/WeActCH32V003F4U6Bootloader/README.ja.md)、[WeActCH32V006F8U6Bootloader](../libraries/CH32RV/examples/08.Boards/WeActCH32V006F8U6/WeActCH32V006F8U6Bootloader/README.ja.md)）を書き込む。スケッチが石の上で BOOT 領域を書き換え、前の像を控える。ほかの配線の板は、ライブラリの例 [SoftUsbBootloader](../libraries/CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.ja.md) で像を `IMAGE` に名指しする |
| 同じ例をデバッグプローブで書く | 初めて入れる、BOOT 領域が壊れた | WCH-LinkE・OEP のプローブを SWIO（PD1）・GND・3.3 V につなぎ、ツール > 書き込み装置でプローブを選んで書き込む |
| `ch32rv flash <像> --format bin --at <BOOT 領域>` | コマンドで書く | BOOT 領域は V003 が 0x1FFFF000（1920 B）、V006 が 0x1FFF0000（3328 B） |

像は上の出荷時の option bytes のままで動きます。option bytes を変えるのは、WeAct の板のツール > ブートローダを書き込むだけです。

## 各ディレクトリ

- [uiapduino/](uiapduino/README.ja.md): UIAPduino の 3 つの像の出どころ、softreboot の作り方。
- [rv003usb/](rv003usb/README.ja.md): rv003usb の 3 つの像の出どころと作り方。
