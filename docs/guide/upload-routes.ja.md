# 書き込み経路

[English](upload-routes.md)

スケッチを石に書き込む方法と、つなぐ端子、書き込みの設定をまとめます。初めて書き込むときは [はじめかた](getting-started.ja.md) を先に読んでください。

- [どれで書くか](#どれで書くか)
- [デバッグ線](#デバッグ線)
- [USB だけで書く](#usb-だけで書く)
- [ネットワークから書く（ArduinoOTA）](#ネットワークから書くarduinoota)
- [SD カードやシリアルから書き換える（Update）](#sd-カードやシリアルから書き換えるupdate)
- [前の内容を消すか（Erase All Flash Before Sketch Upload）](#前の内容を消すかerase-all-flash-before-sketch-upload)
- [読み出し保護を外して書く（Remove Read Protection Before Sketch Upload）](#読み出し保護を外して書くremove-read-protection-before-sketch-upload)
- [選んだ型番と実物の石が違うとき](#選んだ型番と実物の石が違うとき)
- [接続できなくなるイメージを試すとき（起動待ち）](#接続できなくなるイメージを試すとき起動待ち)

## どれで書くか

| 方法 | 使える石 | 選ぶポート | 向くとき |
|---|---|---|---|
| **WCH-LinkE** | 全部 | `wchlink://...` | 最初の 1 本。壊れたスケッチも書き直せ、シリアルとデバッガも使える |
| WCH-Link（初代） | V002〜V007、M007 以外 | `wchlink://...` | 持っているとき |
| OEP プローブ | 全部 | `oep://...` | 複数の石をつなぐ、離れた PC から使うなど |
| **USB だけ** | USB のある石と、USB のブートローダーを入れた CH32V003 / V006 のボード | `ch32rv-app://...`、`ch32rv-isp://...`、`ch32rv-hid://...` | プローブなしで書く |
| ネットワーク | ArduinoOTA のスケッチが動いているボード | `ch32rv-ota://...` | 手の届かない場所にある機器 |

どれを選んでも、Arduino IDE の「書き込み」を押すだけで、リセットと起動まで進みます。書込装置（Programmer）の設定は、書き込みでは選ばなくてかまいません（デバッガで使います）。UART のブートローダーでの書き込みはありません。

## デバッグ線

WCH-Link、WCH-LinkE、OEP プローブは、次の端子と GND につなぎます。

| 系列 | SWDIO | SWCLK |
|---|---|---|
| CH32V002 / V003 / V004 | PD1 | 要らない |
| CH32V005 / V006 / V007、CH32M007 | PD1 | 要らない（2 線でつなぐなら PB3） |
| CH32V103、V203 / V205 / V208、V303 / V305 / V307 / V317、V407 / V467、X305 / X315、L103 / M103 | PA13 | PA14 |
| CH32X033 / X035 | PC18 | PC19 |
| CH32M030 | PA3 | PA2 |
| CH32H415 / H416 / H417 | PB9 | PB8 |

- 初代の WCH-Link（E の付かないもの）は 1 線に対応しないので、V002〜V004 には書けません。CH32V103 に書いたあと起動しないときは、WCH-Link のファームウェアを 2.12 以降に上げてください。
- スケッチがこの端子をほかの用途に使っている間や、深い休止の間は、つながりません。戻し方は [困ったとき](troubleshooting.ja.md#デバッグの端子を手放した後プローブでつながらない) にあります。

## USB だけで書く

### 最初の 1 回

石をブートローダーに入れてから書きます。入れ方は石とボードで違います。

| 石、ボード | 入れ方 |
|---|---|
| CH32X033 / X035 | PC17（USB の D+）を 3.3 V に引いた状態で電源を入れる。BOOT や DOWNLOAD のキーのあるボードでは、押しながら USB につなぐ |
| Seeed Studio XIAO CH32X035 | 電池を外し、B（BOOT）を押しながら USB につなぐ。出荷時の TinyUF2 は消える |
| CH32X305 / X315 | 出荷時の設定なら、USB につなぐだけで入る |
| CH32V103、V203 / V208、V303 / V305 / V307 / V317、L103 / M103 | BOOT0 を High、BOOT1（PB2）を Low にしてリセットする |
| UIAPduino Pro Micro CH32V003 V1.4 | RESET を押したまま USB につなぎ、すぐ離す（[手順](uiapduino-hid-upload.ja.md)） |
| WeAct CH32V003F4U6 / CH32V006F8U6 CoreBoard | 先に、プローブで [ブートローダーを入れる](../../bootloaders/README.ja.md)。そのあとは USB につなぐだけ |

CH32V205、V407 / V467、M030、H415 / H416 / H417 は、最初はプローブで書きます。

手順:

1. ツール > ポート で `ch32rv-bootloader://WAIT_FOR_BOOT` を選び、「書き込み」を押します。
2. ビルドが終わって待ち始めたら、60 秒のうちに、上の表の方法でブートローダーに入れます。現れた 1 台に書きます（2 台以上現れたときは、書かずに止まります）。

石に最初から入っているブートローダーは、書き込みが来ないと約 10 秒でスケッチに戻ります。先に入れておくより、この順のほうが確実です。

先にブートローダーに入れておき、一覧に出る `ch32rv-isp://...` や `ch32rv-hid://...` を選んで書くこともできます。この口は PC の USB の差し口の位置で決まるので、別の差し口に挿すと別の口になります。

### 2 回目から

書いたスケッチが USB を動かしていれば（`SerialUSB.begin()` など）、ボタンは要りません。ボードの名前の付いた `ch32rv-app://...` か、そのボードのシリアルポート（`COM6`、`/dev/ttyACM0` など）を選んで「書き込み」を押すと、スケッチを止めてブートローダーに入り、書きます。

| 石 | ボタンなしで書けるか |
|---|---|
| X033 / X035、X305 / X315 | ○ |
| H415 / H416 / H417 | ○（スケッチが自分で受け取る。最初の 1 回だけプローブで書く） |
| CH32V003 / V006 で `SerialSoftUSB` などを動かすスケッチ | ○（UIAPduino は [ブートローダーの更新](uiapduino-hid-upload.ja.md) が要る） |
| V103、V203 / V208、V303 / V305 / V307 / V317、L103 / M103 | 不可。毎回 BOOT0 で入れる |
| V205、V407 / V467、M030 | 不可。プローブで書く |

USB を動かさないスケッチを書くと、次はまたボタンが要ります。USB の口の作り方は [USB の使い方](usb.ja.md) にあります。

## ネットワークから書く（ArduinoOTA）

[ArduinoOTA](../../libraries/ArduinoOTA/README.ja.md) を動かしているスケッチは、同じ LAN の PC から書き換えられます。最初の 1 回は、ほかの方法でそのスケッチを書きます。

- Arduino IDE と arduino-cli には `ch32rv-ota://<アドレス>` のポートとして現れます。選んで書き込むと、ボードが新しいスケッチを受け取って確かめ、再起動して入れ替えます。
- スケッチがパスワードを設定していれば、IDE が書き込みのときに聞きます。arduino-cli では `--upload-field password=<パスワード>` です。
- 新しく書くスケッチにも ArduinoOTA を入れてください。入れないと、次からこのポートは現れません。
- このポートでシリアルモニタは使えません。
- 受け取れる大きさと、失敗したとき前のスケッチに戻す設定は、[ボードメニューの Remote Update](board-menus.ja.md#remote-updateupdate) と [Update](../../libraries/Update/README.ja.md) にあります。

## SD カードやシリアルから書き換える（Update）

[Update](../../libraries/Update/README.ja.md) ライブラリを使うスケッチは、好きな方法で受け取った `.bin` で自分を置き換えられます。例は [SdUpdate](../../libraries/Update/examples/SdUpdate/README.ja.md)（SD カードのファイル）、[SerialUpdate](../../libraries/Update/examples/SerialUpdate/README.ja.md)（シリアル）、[HttpUpdate](../../libraries/Update/examples/HttpUpdate/README.ja.md)（Web サーバー）です。

- 渡すファイルは、「スケッチ > コンパイルしたバイナリを出力」でできる `.ino.bin` です。
- **別の石のためにビルドしたファイルは見分けられません。** 入れるとボードは起動しなくなり、プローブなどで書き直すことになります。

## 前の内容を消すか（Erase All Flash Before Sketch Upload）

| 項目 | 動き |
|---|---|
| Disabled（既定） | スケッチの入る所だけを消して書き、ほかは残す。Preferences や `CH32RV_FLASH_STORE` で保存した内容も残る |
| Enabled | 先に石の flash を全部消す。保存した内容も消える |

- プローブと、石に最初から入っているブートローダーで効きます。UIAPduino・WeAct の HID のブートローダーと、H41x の USB での書き込みは全体を消せないので、Enabled を選ぶと書き込みが断られます（終了コード 24）。
- Remote Update が On のとき、Disabled では前のスケッチの控えも flash に残りますが、使われません（次の更新で上書きされます）。
- 切り替えても、ビルドのやり直しは起きません。

## 読み出し保護を外して書く（Remove Read Protection Before Sketch Upload）

石に読み出し保護が掛かっていると、書き込みは次のエラーで止まります（終了コード 21）。出荷時に保護の掛かったボードもあります（PPVision の CH32X035 など）。

```
ch32rv: error[target-protected]: the chip (CH32X035G8U6) is read-protected: code flash cannot be written while it is
```

**ツール → Remove Read Protection Before Sketch Upload を Enabled にして、書き込み直してください。**

| 項目 | 動き |
|---|---|
| Disabled（既定） | 保護が掛かっていたら、書く前に止まる |
| Enabled (erases all flash) | 保護が掛かっていたら外してから書く。**外すと flash の中身は全部消える**（保存した内容も）。掛かっていなければ何もしない |

書き終わったら Disabled に戻しておくと、別の保護されたボードをうっかり消さずに済みます。

経路ごとの違い:

- **石に最初から入っているブートローダー（USB）:** BOOT キーを 2 回使います。
  1. BOOT キーでブートローダーに入れて書き込みを押す。保護が外れて石がリセットされ、`read protection is off; ... put the chip in its bootloader again now` と出る。
  2. 60 秒のうちに、もう一度 BOOT キーでブートローダーに入れる。続けて書かれる。
- **UIAPduino などの HID のブートローダー:** 保護を外せません。プローブで `ch32rv recover --method unprotect` を実行します。
- **H41x の USB での書き込み:** 保護が掛かっているとスケッチが動かないので、使えません。プローブで書きます。

## 選んだ型番と実物の石が違うとき

書く前に、選んだ型番を実物の石と比べます。

| 実物の石 | 動き |
|---|---|
| 系列が違う | 書かずに止まる（終了コード 23） |
| 同じ系列で、flash か RAM が選んだ型番より小さい | 同じ |
| CH32V203 で、CH32V203RBT6 とほかの型番を取り違えている | 同じ |
| 同じ系列の別の型番で、flash と RAM は足りている | 警告（`chip-part-differs`）を出して書く |

警告が出たスケッチは、選んだ型番の端子と容量のまま動きます。実物に無い端子は使えません。Part Number を実物に合わせると、警告は出なくなります。

## 接続できなくなるイメージを試すとき（起動待ち）

クロックを自分で切り替えるものや、デバッグの端子をほかの用途に使うものなど、動き始めるとプローブがつながらなくなるスケッチがあります。そうしたスケッチを試すときは、`CH32RV_BOOT_HOLD_MS` を付けてビルドします。

```sh
arduino-cli compile --fqbn ch32-riscv-ug:ch32rv:CH32L103:part=CH32L103C8T6,clock=96 \
  --build-property "build.extra_flags=-DCH32RV_BOOT_HOLD_MS=1000" <スケッチ>
```

- リセットのたびに、クロックや端子に触る前にその時間だけ待つので、その間にプローブがつながり、書き直せます。
- 待つ時間は指定より長くなることがあります（CH32L103 では 1000 の指定で約 2 秒）。
- 起動が遅れるので、完成したスケッチには付けません。付けなければ、大きさも起動も変わりません。
- CH32L103 を 72 / 96 MHz で動かしているとき、RP2350 の OEP プローブはつながりません。この待ちを付けるか、WCH-LinkE を使います。

スケッチの ELF や `.bin` が持つ「何向けのビルドか」の情報と、経路ごとの実装は、[書き込み経路の仕組み](../dev/upload-internals.ja.md) にあります。
