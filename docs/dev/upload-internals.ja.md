# 書き込み経路の仕組み

[English](upload-internals.md)

利用者向けの説明は [書き込み経路](../guide/upload-routes.ja.md) にあります。ここには、経路ごとの実装の状態、スケッチのイメージが持つ情報、
USB から書き込みモードに入る仕組みをまとめます。書き込みツールは `ch32rv` に一本化しています（[ADR-0008](../adr/0008-upload-strategy.ja.md)）。
IDE port と経路の対応、discovery の設計は [OEP を含む開発ワークフロー](oep-workflow.ja.md) §3 にあります。

## 経路の一覧

| 経路 | 必要なもの | IDE の Upload だけで完結 | ボードの手動操作 | アプリから書き込みモードへ | ch32rv | このコア |
|---|---|---|---|---|---|---|
| WCH-Link / WCH-LinkE | 外付け probe、デバッグ線 | ○ 書き込み、reset、起動確認まで | 不要 | 不要（デバッグモジュールが CPU を止める） | 実装済 | 結線済（`serial`、`wchlink://`） |
| OEP probe | OEP probe、デバッグ線 | ○ ch32rv の RAM loader で書く | 不要 | 不要 | 実装済 | 結線済（`oep://`、probe の serial port） |
| HID bootloader（UIAPduino の `1209:b803`、rv003usb の `1209:b003`） | USB のみ | UIAPduino の出荷時のものは入るのが手動。softreboot と rv003usb のものは、ソフトウェアの USB を動かすスケッチからは自動 | UIAPduino の出荷時のもの: 必要（RESET を押したまま USB へ接続し、すぐ離す） | UIAPduino の出荷時のもの: 不可（外部 reset の履歴を確認する）。softreboot と rv003usb のもの: 可能（SerialSoftUSB の CMD `B`、または `CH32RVSoftUsbDevice` の DFU runtime の DFU_DETACH） | 実装済（`boot hid flash`、CH32V003 / V006） | 結線済（`ch32rv-hid://`） |
| factory USB ISP（`4348:55e0`）、BOOT0 ピンで入る系列 | USB | 入るのが手動 | 必要: BOOT0（V103 は BOOT0 / BOOT1） | 不可（BOOT0 は端子） | 実装済（`isp flash`。V103、V20x、V30x、L103 の bootloader） | 結線済（`ch32rv-isp://` の口） |
| factory USB ISP、X033 / X035 | USB | ○ 動いているアプリからは自動 | 初回は必要: PC17（USB D+）を High にして電源投入 | 可能: `CH32RVUsbDevice` の DFU_DETACH または 1200bps touch → boot mode 設定 → software reset | 実装済 | 結線済（`ch32rv-app://`、`ch32rv-isp://` の口。`--entry auto`） |
| factory USB ISP、X305 / X315 | USB | ○ 動いているアプリからは自動 | 不要（option byte の既定で、電源投入時に BOOT 領域から起動する） | 可能: X033 / X035 と同じ手順 | 実装済（`isp flash`） | 結線済（同じ recipe） |
| factory UART ISP | USB-UART 変換 | — | — | V00x はアプリ経由、他は BOOT ピン | 未実装 | 未実装（[未実装の一覧](unimplemented.ja.md)） |
| DFU（アプリの DFU runtime、CH32H41x） | USB のみ | ○ 動いているアプリの DFU_DETACH で入る | 不要 | 可能（DFU runtime は既定で付く） | 実装済（`boot dfu flash` / `boot dfu info`） | 結線済（CH32H41x の `ch32rv-app://` の口、platform.txt の ch32rv_dfu） |
| ネットワーク（スケッチの ArduinoOTA） | Ethernet などのネットワーク、ArduinoOTA を動かしているスケッチ | ○ ネットワークのポートを選んで書く | 不要 | 可能（スケッチが受け取り、再起動で入れ替える） | 実装済（`ota list` / `ota flash`） | 結線済（`ch32rv-ota://` の口、platform.txt の ch32rv_ota） |
| 独自 bootloader（UF2 / UART） | 板による | — | — | — | `boot uf2` / `boot uart` は予約のみ | 未実装（[未実装の一覧](unimplemented.ja.md)） |

デバッグ線の経路でも、アプリが SWIO を GPIO にした場合（`pinV32_DisconnectDebug()`）や深い sleep 中は接続できません。
その場合の復旧は、LinkE の power-off erase か、NRST を配線した OEP の口での `recover --method nrst` です。
アプリから書き込みモードへ自動で入れるのは、USB を持つ系列の factory USB ISP（DFU_DETACH / 1200bps touch）、H41x の DFU、
ソフトウェアの USB の HID bootloader（SerialSoftUSB の CMD `B`、または DFU_DETACH）です。DFU_DETACH はアプリの DFU runtime
（名前 `CH32RV`）が受けます。ソフトウェアの USB では DFU runtime は宣言したときだけ付きます。HID bootloader の
像ごとの違いは [USB のブートローダー](../../bootloaders/README.ja.md) にあります。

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

- アプリから書き込みモードへ入るには、アプリが `CH32RVUsbDevice` で USB を動かしている必要があります（[USB の使い方（デバイス・ホスト・PD）](../guide/usb.ja.md)）。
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

ch32rv の version を上げたときは、次の内容を、この文書、[書き込み経路](../guide/upload-routes.ja.md)、[系列ごとの対応と制約](../reference/support-status.ja.md) に反映します。

- `ch32rv db list --json` から作り直した `tools/index/ch32rv_chips.csv`
- ch32rv の CHANGELOG にある、書ける系列と probe の変更
- ch32rv の `crates/target/generated/debug_wiring.csv` の変更

## デバッガ（GDB サーバーと SVD）

使い方は [GDB デバッガ](../guide/debugger.ja.md) にあります。

- arduino-cli と IDE 2（cortex-debug）は、GDB サーバーとして OpenOCD だけを起動できるので、同梱の ch32rv が OpenOCD の引数を受けます。設定は platform.txt の debug の節です。
  `debug/ch32rv.cfg` は ch32rv が読まない説明用のファイルです。
- **チップ:** ボードメニューで選んだ品（Part Number が ANY なら系列）を渡します。
- **プローブ:** `arduino-cli debug -p <口>` の口を渡します。IDE 2 は口を渡さないので、WCH-Link と OEP プローブが合わせて 1 台ならそれを使い、2 台以上なら候補を出して exit 14 で終わります。
- IDE 2 は TCP で待ち、`Info : Listening on port N for gdb connections` の行を合図にします。`-c init -c "reset halt"` と `monitor shutdown` は使いません。
  cppdbg など arduino-cli と同じ形で起動するものは、終わりの `monitor shutdown` で ch32rv を終わらせます（WSL から起動した Windows 側の ch32rv.exe も残りません）。
- `load` は、書き込みと同じ方法で書いて照合します。

IDE 2 のレジスタの表（SVD）は、`tools/generate/svd.py` が family ごとに `debug/svd/<family>.svd` を作り、ボードの `build.svd` が選びます（V203 と V208 は CH32V20x、X033 は CH32X035 など）。
元は ch32-device-data のレジスタの表で、ベンダーの SVD は使っていません。
入れていないのは、EVT が領域の中の 1 ビットに付けた名前（`MODE0_0`、`CKD_1`。広い方の `MODE0`、`CKD` で見る）と、列挙値の名前です。同じ番地の別名（PIOC の 8 / 32 ビットの見え方など）は `alternateRegister` で並びます。
