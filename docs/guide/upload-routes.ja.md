# 書き込み経路

[English](upload-routes.md)

系列と製品ボードごとに、どの経路で書き込めるか、書き込みモードへどう入るかをまとめます。
書き込みツールは同梱の `ch32rv` に一本化しています（[ADR-0008](../adr/0008-upload-strategy.ja.md)）。
IDE port と経路の対応、discovery の設計は [OEP を含む開発ワークフロー](../dev/oep-workflow.ja.md) §3 を参照してください。

## 経路の一覧

| 経路 | 必要なもの | IDE の Upload だけで完結 | ボードの手動操作 | アプリから書き込みモードへ | ch32rv | このコア |
|---|---|---|---|---|---|---|
| WCH-Link / WCH-LinkE | 外付け probe、デバッグ線 | ○ 書き込み、reset、起動確認まで | 不要 | 不要（デバッグモジュールが CPU を止める） | 実装済 | 結線済（`serial`、`wchlink://`） |
| OEP probe | OEP probe、デバッグ線 | ○ ch32rv の RAM loader で書く | 不要 | 不要 | 実装済 | 結線済（`oep://`、probe の serial port） |
| HID bootloader（UIAPduino の `1209:b803`、rv003usb の `1209:b003`） | USB のみ | UIAPduino の出荷時のものは入るのが手動。softreboot と rv003usb のものは、ソフトウェアの USB を動かすスケッチからは自動 | UIAPduino の出荷時のもの: 必要（RESET を押したまま USB へ接続し、すぐ離す） | UIAPduino の出荷時のもの: 不可（外部 reset の履歴を確認する）。softreboot と rv003usb のもの: 可能（SerialSoftUSB の CMD `B`、または `CH32RVSoftUsbDevice` の DFU runtime の DFU_DETACH） | 実装済（`boot hid flash`、CH32V003 / V006） | 結線済（`ch32rv-hid://`） |
| factory USB ISP（`4348:55e0`）、BOOT0 ピンで入る系列 | USB | 入るのが手動 | 必要: BOOT0（V103 は BOOT0 / BOOT1） | 不可（BOOT0 は端子） | 実装済（`isp flash`。V103、V20x、V30x、L103 の bootloader） | 結線済（`ch32rv-isp://` の口） |
| factory USB ISP、X033 / X035 | USB | ○ 動いているアプリからは自動 | 初回は必要: PC17（USB D+）を High にして電源投入 | 可能: `CH32RVUsbDevice` の DFU_DETACH または 1200bps touch → boot mode 設定 → software reset | 実装済 | 結線済（`ch32rv-app://`、`ch32rv-isp://` の口。`--entry auto`） |
| factory USB ISP、X305 / X315 | USB | ○ 動いているアプリからは自動 | 不要（option byte の既定で、電源投入時に BOOT 領域から起動する。下記） | 可能: X033 / X035 と同じ手順 | 実装済（`isp flash`） | 結線済（同じ recipe） |
| factory UART ISP | USB-UART 変換 | — | — | V00x はアプリ経由、他は BOOT ピン | 未実装 | 未実装（[未実装の一覧](../reference/unimplemented.ja.md)） |
| DFU（アプリの DFU runtime、CH32H41x） | USB のみ | ○ 動いているアプリの DFU_DETACH で入る | 不要 | 可能（DFU runtime は既定で付く） | 実装済（`boot dfu flash` / `boot dfu info`） | 結線済（CH32H41x の `ch32rv-app://` の口、platform.txt の ch32rv_dfu） |
| ネットワーク（スケッチの ArduinoOTA） | Ethernet などのネットワーク、ArduinoOTA を動かしているスケッチ | ○ ネットワークのポートを選んで書く | 不要 | 可能（スケッチが受け取り、再起動で入れ替える） | 実装済（`ota list` / `ota flash`） | 結線済（`ch32rv-ota://` の口、platform.txt の ch32rv_ota） |
| 独自 bootloader（UF2 / UART） | 板による | — | — | — | `boot uf2` / `boot uart` は予約のみ | 未実装（[未実装の一覧](../reference/unimplemented.ja.md)） |

デバッグ線の経路でも、アプリが SWIO を GPIO にした場合（`pinV32_DisconnectDebug()`）や深い sleep 中は接続できません。
その場合の復旧は、LinkE の power-off erase か、NRST を配線した OEP の口での `recover --method nrst` です。
アプリから書き込みモードへ自動で入れるのは、USB を持つ系列の factory USB ISP（DFU_DETACH / 1200bps touch）、H41x の DFU、
ソフトウェアの USB の HID bootloader（SerialSoftUSB の CMD `B`、または DFU_DETACH）です。DFU_DETACH はアプリの DFU runtime
（名前 `CH32RV`）が受けます。ソフトウェアの USB では DFU runtime は宣言したときだけ付きます。HID bootloader の
像ごとの違いは [USB のブートローダー](../../bootloaders/README.ja.md) にあります。

## デバッグ線

CH32 のデバッグ線は 1 線の SWIO（SDI）と 2 線の RVSWD の 2 種類です。系列によって片方だけ、または両方に対応します。
出典は ch32-device-data の `index/debug_interfaces.csv` から ch32rv が生成した `crates/target/generated/debug_wiring.csv` です。

| 系列 | 対応する線 | SWIO / SWDIO | SWCLK |
|---|---|---|---|
| CH32V002 / V003 / V004 | 1 線のみ | PD1 | — |
| CH32V005 / V006 / V007、CH32M007 | 両対応 | PD1 | PB3 |
| CH32M030 | 両対応 | PA3 | PA2 |
| CH32V205、CH32V407 / V467、CH32X305 / X315 | 両対応 | PA13 | PA14 |
| CH32V103、CH32V203 / V208、CH32V303 / V305 / V307 / V317、CH32L103 / M103 | 2 線のみ | PA13 | PA14 |
| CH32X033 / X035 | 2 線のみ | PC18 | PC19 |

probe ごとの線の扱い:

| probe | 使える線 | 両対応の系列で使う線 |
|---|---|---|
| WCH-Link（CH549、E なし） | 2 線のみ | 2 線。1 線のみの V002 / V003 / V004 には接続できない |
| WCH-LinkE | 1 線、2 線 | LinkE が判断する |
| OEP probe | probe が宣言した `oep.wire.swio` / `oep.wire.rvswd` | 両方あれば V00x / M007 は SWIO、それ以外は RVSWD |

OEP で V005 / V006 / V007 / M007 以外の両対応系列（M030、V205、V407 / V467、X305 / X315）を 1 線で使うには、
probe 側を SWIO だけにする必要があります。

## 系列ごとの対応

凡例: ○ = ch32rv で書ける、不可 = ch32rv が拒否、— = 該当なし。

| 系列 | WCH-Link / LinkE | OEP probe | HID | factory USB ISP の入り方 | USB device |
|---|---|---|---|---|---|
| CH32V003 | ○（LinkE が要る） | ○（SWIO） | UIAPduino・WeAct の板 | — | — |
| CH32V006 | ○（ch32rv の loader） | ○ | WeAct の板 | — | — |
| CH32V002 / V004 | ○（LinkE が要る） | ○ | — | — | — |
| CH32V005 / V007、CH32M007 | ○ | ○ | — | — | — |
| CH32V103 | ○（CH549 Link、LinkE） | ○ | — | BOOT0 / BOOT1 | FS |
| CH32V203 / V208 | ○ | ○ | — | BOOT0 | FS |
| CH32V205 | ○（ch32rv の loader） | ○ | — | 未調査 | FS / HS |
| CH32V303 / V305 / V307 / V317 | ○ | ○ | — | BOOT0 | FS |
| CH32L103 / M103 | ○ | ○ | — | BOOT0 | FS |
| CH32X033 / X035 | ○ | ○ | — | 電源投入時に PC17 = High、またはアプリから | FS |
| CH32X305 / X315 | ○（ch32rv の loader） | ○ | — | 電源投入時に BOOT 領域から起動（下記） | HS |
| CH32V407 / V467 | ○ | ○ | — | BOOT0 | HS |
| CH32M030 | ○ | ○（128 B の page を EVT の手順で書く） | — | 無し | FS |
| CH32H415 / H416 / H417 | ○ | ○ | — | 無し（アプリの DFU） | FS / HS / SS |

| 製品ボード | 標準の経路 | 他の経路 |
|---|---|---|
| UIAPduino Pro Micro CH32V003 V1.4 | HID bootloader。RESET を押したまま USB へ接続し、すぐ離す。自動で書くには、ブートローダーを softreboot に更新し、スケッチで SerialSoftUSB を動かす（[UIAPduino Pro Micro CH32V003 V1.4 の HID 書き込み](uiapduino-hid-upload.ja.md)） | PD1 = SWIO に LinkE / OEP probe |
| WeAct CH32V003F4U6 / CH32V006F8U6 CoreBoard | HID bootloader（rv003usb、1209:b003）。初めはプローブで板の例 `<板>Bootloader` を書いて入れる。ソフトウェアの USB を動かすスケッチからは自動（[WeActCH32V006F8U6Basic](../../libraries/CH32RV/examples/08.Boards/WeActCH32V006F8U6/WeActCH32V006F8U6Basic/README.ja.md)） | PD1 = SWIO に LinkE / OEP probe |
| Seeed Studio XIAO CH32X035 | factory USB ISP。初めは B（BOOT）を押したまま USB へ接続する（電池は外す）。USB を動かすスケッチからは自動。出荷時の TinyUF2 は消える（[SeeedXIAOCH32X035Basic](../../libraries/CH32RV/examples/08.Boards/SeeedXIAOCH32X035/SeeedXIAOCH32X035Basic/README.ja.md)） | 裏のテストポイントの SWDIO（PC18）・SWCLK（PC19）に LinkE / OEP probe |

- 初代の WCH-Link（CH549）の firmware 2.11 では、CH32V103R8T6 に書いたあと target が起動しないことがあります。2.12 以降の firmware を使ってください。
- 「USB device」の列はハードウェアの有無です。このコアの USB device の対応は [USB の使い方（デバイス・ホスト・PD）](usb.ja.md) にあります。

## 書き込みの前に全体を消すか（Erase All Flash Before Sketch Upload）

ツール → Erase All Flash Before Sketch Upload で選びます（arduino-esp32 と同じ名前と値）。スケッチの入るページはどちらでも書き換えます。

| 項目 | ch32rv に渡すもの | 動き |
|---|---|---|
| Disabled（既定） | 何も渡さない（ch32rv の既定 `--erase keep-store`） | スケッチの入るページだけを消して書き、ほかは残す。`CH32RV_FLASH_STORE` で確保した末尾も残す。WCH-Link と OEP では、ch32rv が退避して書き戻す（[フラッシュへの保存](flash-store.ja.md)） |
| Enabled | `--erase chip` | 先にチップ全体を消す。WCH-Link、OEP、工場の ISP で効く |

ツール → Remote Update が On のビルドでは、書き込むのはローダーとスケッチです。Disabled では、受け取り用の領域、前のスケッチ、flash の末尾の記録は残りますが、書き込んだスケッチとは対応しないので使われません（次の更新で上書きされます）。Enabled ではそれらも消えます。

- 値は書き込みの設定（`upload.erase_args`）なので、切り替えても再ビルドは起きません。
- H41x の DFU の経路は、チップ全体を消せません。Enabled を選ぶと、ch32rv が書き込みを断ります（exit 24）。
- `ch32rv-hid://` の口（UIAPduino・WeAct の板の標準の経路）へ書くときは、HID のブートローダーが全体を消せないので、Enabled を
  選ぶと ch32rv が書き込みを断ります（exit 24）。同じ板でも、デバッグプローブで書くときは効きます。

## 読み出し保護を外して書くか（Remove Read Protection Before Sketch Upload）

読み出し保護（RDPR）が掛かったチップには、そのままでは書けません。ch32rv は、書く前に保護を見つけて止まり、
次のエラーを出します（exit 21）。経路で文言が少し違いますが、どれも `error[target-protected]` と `read-protected` を含み、型番（工場の ISP ではブートローダーの版も）を括弧で添えます。

```
ch32rv: error[target-protected]: the chip (CH32X035G8U6) is read-protected: code flash cannot be written while it is
ch32rv: error[target-protected]: the chip (CH32X035G8U6, bootloader 2.60) is read-protected: its bootloader does not write code flash while it is
```

**このエラーが出たら、ツール → Remove Read Protection Before Sketch Upload を Enabled にして書き込み直します。** 出荷時に
保護が掛かった板があります（例: PPVision の CH32X035）。そうした板では最初の書き込みで必ずこのエラーになります。

| 項目 | ch32rv に渡すもの | 動き |
|---|---|---|
| Disabled（既定） | 何も渡さない | 保護が掛かっていたら書く前に止まる（exit 21） |
| Enabled (erases all flash) | `--unprotect` | 保護が掛かっていたら外してから書く。外すとコードの flash が全部消える（`CH32RV_FLASH_STORE` の保存も消える）。掛かっていなければ何もしない |

- メニューで選ぶこと自体を同意とみなすので、確認は出ません。保護を外すと読まれたくない中身も消えるので、既定は Disabled です。
  書き終わったら Disabled に戻すと、別の保護された板をうっかり消さずに済みます。
- 経路ごとの動き: WCH-Link・OEP（デバッグ線）と工場の ISP は、保護を外してから書きます。H41x の DFU の経路は何もしません
  （保護中はブートローダーが動かないため）。UIAPduino の HID のブートローダーは保護を外せず、外し方を添えて止まります。その
  ときは WCH-Link などのデバッグプローブで `ch32rv recover --method unprotect` を実行します（コードの flash が消えます）。
- X035 などの工場の ISP では、保護中でも BOOT キーで入れたブートローダーは USB に現れますが、書いても中身は変わりません。
  動いているスケッチの USB やデバッグ線からブートローダーに入れる経路は、保護中はブートローダーが動きません。保護された板の
  最初の 1 回は、BOOT キーで入れて Enabled で書きます。
- 工場の ISP で保護を外すと、その設定はチップの次のリセットから効きます。そのため **BOOT キーを 2 回** 使います。
  1. BOOT キーでブートローダーに入れて書き込みを押す。ch32rv が保護を外し、チップをリセットして、
     「read protection is off; ... put the chip in its bootloader again now (hold BOOT and reset it ...)」と案内する。
  2. 案内が出たら、もう一度 BOOT キーを押したままリセット（か USB の抜き差し）する。ch32rv が同じ USB の位置で最長 60 秒
     待ち、現れたブートローダーに書く。
- Erase All Flash Before Sketch Upload と一緒に Enabled にしても書けます。
- 値は書き込みの設定（`upload.unprotect_args`）なので、切り替えても再ビルドは起きません。

## 接続できなくなるイメージを試すとき（起動待ち）

書いたイメージがデバッガを受け付けない場合があります。たとえば、プローブが追従できないクロックへすぐ切り替えるものや、
デバッグの端子をほかの用途に使うものです。こうしたイメージは、NRST を押さえて接続しても、離した直後に
イメージのほうが先に動くので、止められないことがあります。

試すイメージには、ビルドで `CH32RV_BOOT_HOLD_MS` を付けます。電源投入とリセットのたびに、クロックを切り替える前、
端子に触る前に、その時間だけリセット時のクロックのまま待ちます。その間ならデバッガが止めて、書き直せます。

```sh
arduino-cli compile --fqbn ch32-riscv-ug:ch32rv:CH32L103:part=CH32L103C8T6,clock=96 \
  --build-property "build.extra_flags=-DCH32RV_BOOT_HOLD_MS=1000" <スケッチ>
```

- 既定では付きません。付けなければ、コードは 1 バイトも増えません。
- 待ちはリセット時のクロック（HSI かそれより遅い）で数えるので、指定より長くなります。L103 では 1000 ms の指定で
  約 2 秒です。
- 製品のイメージには付けません。起動がその分遅れます。

例: 72 / 96 MHz で動いている CH32L103。

- OEP probe の RP2350 版は、このチップに接続できません（8 / 48 MHz なら接続できる）。接続に失敗するとチップがリセットされ、
  待ちの無いイメージは、プローブが止める前にまた 96 MHz に上がります。`--connect-under-reset` も通りません。
- 待ちを付けたイメージは、失敗の直後（リセットされて待っている間）に、普通の `ch32rv flash` で書き直せます。
- WCH-LinkE と OEP probe の P4X 版は、96 / 72 / 48 MHz のどれでも接続できます。

## X033 / X035 / X305 / X315 の factory USB ISP

X033 / X035 は BOOT0 ピンを持ちませんが、PC17（USB D+）が BOOT 検出ピンです。
電源投入時に PC17 が High なら BOOT 領域の bootloader が起動します（CH32X035 データシート V2.3、ピン表の注 8）。
そのため、PC17 を抵抗経由で 3.3 V へ引くボタンかジャンパがあれば、
空のチップやデバッグ線を使えないボードでも、初回から USB で書き込めます。

例: WeAct CH32X035 CoreBoard V1.0 の DOWNLOAD KEY（K1）は、VDD33 から 5.1 kΩ（R1）を通して PC17 へつながっています
（WeActStudio.CH32X035CoreBoard の `Hardware/WeAct-CH32X035_CoreBoard_V10 SchDoc.pdf`）。
DOWNLOAD KEY を押したまま USB へ接続すれば factory USB ISP に入る回路です。

RVSWD の PC18 / PC19 を I2C など別の用途に使うボードでは、この経路が通常の書き込み経路になります。
IDE では、bootloader が出す `ch32rv-isp://` の口を選んで書きます。
書き込みを押す時点でまだ bootloader に入っていないときは、いつも一覧にある `ch32rv-bootloader://WAIT_FOR_BOOT`
を選びます。書き込みを押してから BOOT を押してつなぐと、現れた 1 台に書きます。

- 待つ時間は 60 秒以上です。
- 2 台以上現れたら止めます。
- probe は候補に入りません。
- 行き先はチップで決まります。USB のあるチップは factory USB ISP を待ちます。USB の無いチップ（V002〜V007、M007）は HID の bootloader（UIAPduino の 1209:b803、rv003usb の 1209:b003）を待ちます。

**どの USB 端子に書くか:** 口の選び方で、書き込む先の範囲が変わります。

| 選ぶ口 | 書く先 |
|---|---|
| `ch32rv-bootloader://WAIT_FOR_BOOT` | どの USB 端子でも、書き込みを押した後に BOOT で現れた 1 台 |
| `ch32rv-hid://<topology>`（UIAPduino の HID の bootloader） | その USB 端子（`<topology>` は PC の USB の差し口の位置）に今いる bootloader だけ |
| `ch32rv-isp://<topology>`（factory USB ISP） | 同じく、その USB 端子の bootloader だけ |

`ch32rv-hid://` や `ch32rv-isp://` は、その差し口の位置で口を決めるので、ボードを別の差し口に挿し直すと別の口になります。
どこに挿しても書きたいとき、または書き込みを押してから BOOT に入れるときは、`WAIT_FOR_BOOT` を選びます。

**factory USB ISP はタイムアウトでアプリに戻ります。** 書き込みが来ないと、約 10 秒でアプリに戻ります（X035）。
先に BOOT で入れておくと、IDE で書き込みを押すまで（ビルドの時間を含む）に戻ってしまうことがあります。
`WAIT_FOR_BOOT` を選んで書き込みを押し、ch32rv が待ちに入ってから BOOT で入れるのが確実です。

**2 回目からは BOOT は要りません。** 書き込んだスケッチが `CH32RVUsbDevice` で USB を動かしていれば（`SerialUSB` など。
DFU ランタイムが既定で付きます）、ch32rv の discovery が `ch32rv-app://<USB シリアル>` の口（表示は「<製品名> <USB シリアル> (<シリアルポート>)」、例「CH32X035F8U6 AFC6ABCD17D0BC3D (COM6)」）を
出します。その口を選んで書き込みを押すと、DFU_DETACH（または 1200bps touch）で ISP に入れてから書きます（[USB の使い方（デバイス・ホスト・PD）](usb.ja.md)）。
同じデバイスの CDC のシリアルポート（`COMx`、`/dev/ttyACM…`）を選んでも同じように書けます（ch32rv が
CH32RV のスケッチのシリアルポートだと見分けて、`isp flash --entry auto` で書きます）。Windows でスケッチの DFU ランタイムに
ドライバが付かないときは、1200bps touch で入れます。

X305 / X315 は、電源投入時に BOOT 領域から起動する設定（`START_MD`）と、
「キー操作なしの USBFS ダウンロード」（`USBFSDLEN`）が option byte の既定で有効です（CH32X315 リファレンスマニュアル）。
この既定のままなら、ボタンなしで USB ISP に入る設定です。

## ネットワークから書く（ArduinoOTA）

[ArduinoOTA](../../libraries/ArduinoOTA/README.ja.md) を動かしているスケッチは、同じ LAN の PC から書き換えられます。
最初の 1 回は、ほかの経路でそのスケッチを書きます。

- Arduino IDE と arduino-cli には `ch32rv-ota://<アドレス>` の口として現れます（ch32rv が UDP のブロードキャストで探します）。
  選んで書き込むと、ch32rv がイメージを送り、ボードが受け取って確かめ、再起動して入れ替えます。
- スケッチがパスワードを設定していれば、IDE が書き込みのときに聞きます。arduino-cli では `--upload-field password=<パスワード>` です。
- ch32rv は、ボードが答えた石とイメージの石を、送る前に比べます（下の「選んだ型番と実物の石が違うとき」）。
- 書き込んだスケッチも ArduinoOTA を動かしていないと、次からこの口は現れません。
- この口にシリアルモニタはありません。
- 受け取れる大きさ、ツール → Remote Update を On にしたときの巻き戻しは [Update](../../libraries/Update/README.ja.md) のとおりです。

## ELF が持つビルドの情報（`.ch32rv.info`）

スケッチの ELF には、何向けのビルドかを書いた節 `.ch32rv.info` があります。読み込まれない節なので、フラッシュは
使わず、`.bin` や `.hex` にも入りません。ELF を受け取った道具は、書く前にこれを読んで、別の石向けのイメージを断れます。

中身は ASCII の `名前=値` の行で、各行は改行で終わります。名前は小文字・数字・`_`・`.` で、同じ名前は 1 回だけです。
行の順は決まっていません。読む側は知らない名前を読み飛ばします。数値は 10 進です。設定の無いボードでは、その行は出ません。

| 名前 | 値 |
|---|---|
| `chip` | `<系列>/<型番>`。例: `CH32V307/CH32V307VCT6`。型番を選ばないボードでは型番が `ANY` |
| `core` | コアの版 |
| `board` | `boards.txt` のボードの ID |
| `fqbn` | ボードと、ビルドで指定したメニューの項目（既定のままの項目は入らない） |
| `f_cpu` | `F_CPU`（Hz） |
| `flash`、`ram` | イメージをリンクした大きさ（バイト） |
| `flash_far` | zero-wait の外のコードフラッシュ（バイト。無ければ 0） |
| `run` | スケッチを CH32H41x の V5F で動かすとき `v5f` |
| `hse` | クロック源が水晶のとき、その周波数（Hz） |
| `vio18` | ビルドが CH32H41x の VIO18 を設定するとき、その電圧（mV） |
| `user.ramsplit`、`user.resetpin`、`user.iwdg` | `<値>/<マスク>`。石の USER オプションバイトがこれと違うとき、イメージが起動時に書き換えるビット（Flash / RAM Split、Reset Pin、Watchdog Auto Start） |

読むには: `llvm-objcopy --dump-section .ch32rv.info=info.txt sketch.elf`

## 選んだ型番と実物の石が違うとき

石の型番が分かる経路では、ch32rv は書く前に、選んだ型番とイメージを実物の石と比べます。

| 実物の石 | 動き |
|---|---|
| 系列が違う | 書かずに断る（終了コード 23） |
| 同じ系列で、フラッシュか RAM が選んだ型番より小さい | 同じ |
| CH32V203 で、割り込みベクターの並びが違う（CH32V203RBT6 とほかの型番） | 同じ |
| 同じ系列の別の型番で、フラッシュと RAM が選んだ型番以上 | 両方の型番を示す警告（`chip-part-differs`）を出して書く |

警告を出して書いたスケッチは、選んだ型番の端子と容量のまま動きます。実物に無い端子は使えません。
Part Number のメニューを実物に合わせると、警告は出なくなります。

## イメージが持つ名前（`.bin` / `.hex` の 0x18）

スケッチのイメージは、先頭から 0x18 の 8 バイトに、何向けのビルドかを持ちます。`.bin` や `.hex` にも残るので、
それを受け取った道具は、ELF の `.ch32rv.info` のときと同じく、書く前に別の石向けのイメージを見分けられます。

- 中身は、型番から先頭の `CH32` を除いた 8 文字です（`V307VCT6`）。型番を選ばないボードでは、系列の 4 文字と 0 が 4 つです（`V307`）。
- 場所はベクター表の予約の欄（6 と 7）で、スケッチは大きくなりません。CH32H41x はイメージの先頭がコードなので、
  先頭に飛び越しを置いて同じ 0x18 に入れます（V3F で動かすビルドだけ 32 バイト増えます）。
- 石の上では誰も読みません。動いているスケッチは、受け取ったイメージの名前を確かめません。Update・HTTPUpdate・
  USB の UF2 や DFU に渡すイメージは、このボード向けにビルドしたものにしてください。
- ほかの道具でビルドしたイメージは、ここが 0 か、別の値です。道具は、名前の形（英大文字 1 つ・数字 3 つで始まる）
  をしていないものを「名乗らないイメージ」として扱います。

## USB を使う経路を足すときの前提

- アプリから書き込みモードへ入るには、アプリが `CH32RVUsbDevice` で USB を動かしている必要があります（[USB の使い方（デバイス・ホスト・PD）](usb.ja.md)）。
- factory USB ISP は WCH 独自の protocol で、USB DFU class ではありません。書き込みは ch32rv の `isp` が担当します。

### アプリの USB から書き込みモードへ入る

USB DFU class（DFU 1.1）は、書き込み中の DFU mode と、アプリ実行中の run-time mode を分けて定義しています。
run-time mode の DFU interface はアプリの USB に CDC と並べて載せられるので、アプリは CDC + DFU の複合 device として起動できます。
host が DFU_DETACH を送ると、アプリが書き込みモードへ切り替えます。

| 入口 | host 側の操作 | 利点 | 欠点 |
|---|---|---|---|
| 1200bps touch（CDC） | CDC を 1200 bps で開いて閉じる | Arduino の慣習 | CDC の通信設定を合図に使う独自の約束 |
| DFU detach（DFU run-time interface） | DFU_DETACH request | 標準の request。interface の有無で、書き込みモードへ入れる device かを host が判別できる | interface が 1 つ増える |

切り替えた先の書き込みモードは 2 通りあります。

| 切り替え先 | 書き込み | flash の消費 | 向く系列 |
|---|---|---|---|
| factory USB ISP（boot mode 設定 → software reset） | ch32rv `isp` | なし | BOOT 領域へソフトウェアで切り替えられる系列（X033 / X035 / X305 / X315 等） |
| user flash に置いた独自の DFU mode bootloader | dfu-util（Arduino 組み込みの dfu-discovery） | bootloader の分 | factory USB ISP へソフトウェアで入れない系列、標準 tool で書きたい板 |

DFU detach から factory USB ISP へ入る場合、detach 後の device は DFU mode ではないので dfu-util では書けません。
ch32rv が detach と `isp flash` を続けて行います（`--entry auto`）。

アプリが USB を止めた、または壊れた場合の復旧には、アプリに依存しない入口が要ります。X033 / X035 では電源投入時の PC17、
BOOT0 ピンの系列では BOOT0、それ以外ではデバッグ線です。

### USB を持たない系列

V002–V007 / M007 では、UIAPduino と同じソフトウェア USB（rv003usb）の HID が代わりになります。

## 更新手順

ch32rv の version を上げたときは、次の内容をこの文書と [系列ごとの実装範囲](../reference/support-status.ja.md) に反映します。

- `ch32rv db list --json` から作り直した `tools/index/ch32rv_chips.csv`
- ch32rv の CHANGELOG にある、書ける系列と probe の変更
- ch32rv の `crates/target/generated/debug_wiring.csv` の変更
