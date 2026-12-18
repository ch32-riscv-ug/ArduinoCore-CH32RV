# OEP を含む開発ワークフロー

IDE port、discovery、probe の serial port、monitor、pytest の道具の分担と、リポジトリをまたぐ決まりを置く。経路ごとの状態と
系列ごとの入り方は [書き込み経路](../guide/upload-routes.ja.md) が正本で、個々の仕様は各リポジトリの文書が正。口（port）は probe に
保存したピンのラベル `S.N` の `S`、アドレスは `oep://<probe>[/<port>[/<target>]]`（oep-spec host guide §5.3）、素の端末への
コンソールは probe.config の `console-passthrough`。

## 0. 用語（英語で決め、日本語は訳）

| English | 日本語 | 意味 |
|---|---|---|
| **transport** | トランスポート | OEP のフレームを運べるもの。vendor bulk、HID、USB CDC、USB-Serial/JTAG、UART bridge、TCP |
| **serial port** | シリアルポート | transport のうち、OS からシリアルデバイスに見えるもの（USB CDC の interface、USB-Serial/JTAG、UART bridge）。probe が番号で宣言する。常に OEP を受け、それ以外のバイトは console-passthrough の流す先（§5.2）になる。vendor bulk と HID は transport だが serial port ではない |
| **stream** | ストリーム | probe の中の位置付きのバイト列。target console と fixture UART の受信。読んでも消えず、読み手が複数いてよい |
| **port** | 口 | probe のどのピンの組か。probe に保存した設定のラベル `S.N`（`S.swdio`、`S.swclk`、`S.swio`、`S.nrst`、`S.rx`、`S.tx`）の `S` が名前。名前つきの口が無い probe は、名前の無い口を 1 つ持つとみなす（`any` でだけ選べる）。IDE port は口ごと |
| **connection** | 接続 | 口への生きている attach。attach のたびに新しく作る |
| **console-passthrough** | コンソールの素通し | probe.config の項目。serial port（fn 0 の transport の番号）ごとに、セッションが来ていない間だけ probe が止めない attach をしてコンソールをその口へ流す |
| **IDE port** | IDE のポート | Arduino の discovery が並べる 1 行。probe の serial port とは別の概念 |
| **broker** | ブローカー | probe ごとに 1 つ、誰の子でもない ch32rv のプロセス。probe のセッションを持ち、client（ch32rv の各コマンド、pytest）を束ねる。最後の client が抜けてから 3 秒で終わる |

wire（線。debug の線を駆動するインターフェース: `oep.wire.rvswd` / `oep.wire.swio`）、pins、console は仕様の語のまま。

## 1. 登場するもの

| もの | リポジトリ | 受け持つこと |
|---|---|---|
| ArduinoCore-CH32RV | [ch32-riscv-ug/ArduinoCore-CH32RV](https://github.com/ch32-riscv-ug/ArduinoCore-CH32RV)（このリポジトリ） | core、ボード定義、試験、この文書 |
| ch32rv | [ch32-riscv-ug/ch32rv](https://github.com/ch32-riscv-ug/ch32rv) | 同梱の書き込みツール。書き込み・デバッグ・モニタ・**discovery**・ブローカー |
| wch-protocols | [ch32-riscv-ug/wch-protocols](https://github.com/ch32-riscv-ug/wch-protocols) | 実測の台帳（読むだけ） |
| OEP の仕様 | [Open-Embedded-Probe/oep-spec](https://github.com/Open-Embedded-Probe/oep-spec) | probe と host の間のプロトコル |
| OEP の probe | [Open-Embedded-Probe/oep-probe-arduino](https://github.com/Open-Embedded-Probe/oep-probe-arduino) | ESP32-P4、classic ESP32、RP2350 の probe の実装 |
| OEP の client | [Open-Embedded-Probe/oep-client-python](https://github.com/Open-Embedded-Probe/oep-client-python) | Python の host 側。extra `[pytest]` の pytest プラグインが `oep_host`、`oep_uart`、口の記録（`port_memo`）、ロックの名前 `probe:<id>`、RP2040 の書き込みを持つ |
| WireSkein | [Open-Embedded-Probe/wireskein](https://github.com/Open-Embedded-Probe/wireskein) | ロジックの記録の解析と照合（純粋なモジュール） |
| pytest-embedded-arduino-cli | [tanakamasayuki/pytest-embedded-arduino-cli](https://github.com/tanakamasayuki/pytest-embedded-arduino-cli) | pytest から arduino-cli で upload / monitor |
| pytest-embedded-arduino-cli-ch32rv | [ch32-riscv-ug/pytest-embedded-arduino-cli-ch32rv](https://github.com/ch32-riscv-ug/pytest-embedded-arduino-cli-ch32rv) | ch32rv の path、WCH-Link のロックの名前、`ch32_uart`（WCH-Link の UART） |
| pytest-embedded-wireskein | [Open-Embedded-Probe/pytest-embedded-wireskein](https://github.com/Open-Embedded-Probe/pytest-embedded-wireskein) | test ごとの記録と照合 |

## 2. 使う場面

| 場面 | 書き込み | 実行中の出力を見る | 波形 |
|---|---|---|---|
| 利用者、WCH-LinkE | ch32rv（LinkE の CDC か `wchlink://` を選ぶ） | ch32rv の monitor（uart / sdi / dmdata / dmseq / rtt） | — |
| 利用者、OEP の probe | ch32rv（`oep://<probe>/<port>` か、probe の serial port を選ぶ） | ch32rv の monitor（同じ IDE port） | — |
| 利用者、UIAPduino（USB だけ） | ch32rv（HID のブートローダー。手動の pin reset） | 無し（LinkE / OEP の側） | — |
| 開発、ベンチ（pytest） | arduino-cli → ch32rv | arduino-cli monitor → ch32rv | OEP の client → WireSkein |

## 3. 書き込みの経路

### 3.1 対応する経路

経路の一覧と状態は [書き込み経路](../guide/upload-routes.ja.md)。どの経路も書き込みツールは ch32rv 1 つで、IDE port の protocol
（`serial`、`wchlink`、`oep`、`ch32rv-hid`、`ch32rv-app`、`ch32rv-isp`）で経路が決まる。factory UART ISP と独自の bootloader
（UF2 / UART）は未実装（docs/reference/unimplemented.ja.md）。ARM の SWD（`oep.wire.swd`、LinkE の DAP モード）は、この core の target には出てこない。

### 3.2 IDE port を選ぶだけで書く

Uno と同じく、プログラマの選択は要らない。板は `upload.protocol` を持ち（無いと arduino-cli がプログラマを要求する）、
1 つの書き込みツール（ch32rv）が IDE port の protocol と properties から経路を決める。`upload.tool.<protocol>` はすべて ch32rv。
プログラマのメニューは、書き込み装置が複数つながっているときの上書きに残す。`--upload-property` / `--build-property` は使わない
（sketch.yaml の `default_fqbn` / `default_port` / `default_programmer` / profile と、platform / boards の定義だけで動く）。

| 選んだ IDE port | 見分け方 | 書き込み |
|---|---|---|
| LinkE の CDC（serial） | ch32rv が `probe list` の `ports` から Link を引く（`--probe <path>`。シリアル番号が無くても topology で辿れる） | LinkE |
| `wchlink://<serial>` | discovery（実装済み） | LinkE |
| `oep://<probe>/<port>` | discovery（§3.3） | その口 |
| OEP の probe の serial port（専用 PID の無い probe） | ch32rv が開いて describe が返る | 口が 1 つに決まればそこ（§3.4） |
| `ch32rv-hid://<topology>`（UIAPduino） | discovery | HID ブートローダー |
| `ch32rv-app://<USB serial>`（CH32RVUsbDevice の動いているスケッチ、H41x の DFU runtime） | discovery | DFU_DETACH か 1200bps touch で factory ISP（H41x は DFU）へ入れてから書く |
| `ch32rv-isp://<USB position>`（factory USB bootloader） | discovery | factory USB ISP |
| ポート無し | `upload.tool.default` | ch32rv が USB を走査し、候補が 1 つならそこ。複数なら候補を並べて断る |

### 3.3 discovery

discovery をするツールは **ch32rv**（`ch32rv arduino discovery`。pluggable discovery のプロトコルを stdio の JSON で話す）。
platform.txt の `pluggable_discovery.ch32rv.pattern` で登録する（1 つでも自前を書くと組み込みの serial / mdns も
`pluggable_discovery.required.N` で明示が要る）。Board Manager で core を入れると tool の依存として ch32rv が入るので、利用者に
別のインストールは要らない。組み込みの discovery（serial、mdns、dfu）はそのまま並走し、普通の serial port は組み込みが出す。

**ch32rv の discovery は普通の serial port を開かない**（開くと DTR でリセットされる板があり、OEP でない target に文字が届き、他の
道具の排他 open と競合する）。host 側の学習（一度開いたら以後出す）は持たない。

| 出すもの | 条件 | 中身 |
|---|---|---|
| `wchlink://<serial>` | LinkE（`1a86:8010` / `8012`） | USB の記述子だけ。target は引かない（LinkE の attach は target のクロックを組み替える） |
| `oep://<probe>/<port>` | 専用 PID の USB で列挙する probe（P4 の HS の口、RP2350。OEP は pid.codes で PID を取る）と、DNS-SD で見つかる TCP の probe | ラベルのある口ごとに 1 つ。名前つきの口が無い probe は出さない（`oep://<probe>` は probe 自身を指し、口を選ばない）。ロック無しで設定のラベルを読む |
| `ch32rv-hid://<topology>` | UIAPduino のブートローダー（`1209:b803` / `b003`） | boards.txt の `upload_port.0.vid/pid` で板名を出す |
| `ch32rv-app://<USB serial>` | CH32RVUsbDevice の DFU runtime を持つ動いているスケッチ | スケッチの USB の記述子だけ。開かない |
| `ch32rv-isp://<USB position>` | factory USB bootloader で待つ device | LinkE の IAP は除く |

専用 PID の無い OEP の probe（変換チップ越しの無印 ESP32、USJ だけの P4）は discovery に出さず、利用者が serial port を選ぶ。

OEP の probe は、プロジェクトの USB ID **1209:4F45**（oep-spec の registry の `usb`）で見分ける（oep-spec transports §3）。その device の中の口は interface の
種類で決まる（CDC はシリアルの口、vendor class の bulk は vendor bulk、vendor 定義の HID は HID）。interface や device の文字列
（iProduct）は表示のためのもので、見分けには使わない。利用者が `oep://<unit_id>` で名指ししたときは、USB の serial number が同じ
device を開いて describe の unit_id で確かめる。以前の仮の ID（303a:0002）と名前（iProduct が `OEP` で始まる）での判定は、
2026-10-06 の一斉切り替えで互換を残さずにやめた。

`oep://<probe>/<port>` の `<port>` は口の名前（ラベル `S.N` の `S`。どの段も `a-z 0-9 - .`）。address は
sketch.yaml や pytest の `--port` に書かれるので、読めることを優先した。ラベルを変えると address も変わる。3 段目の target
（`<family>-<UID の 16 進>`）は任意で、探す鍵ではなく照合の値: 付ければ、書き込みなどの副作用の前に、作業の接続でその個体かを
確かめ、違えば何もせず止める。discovery は attach しないので UID を知らず、IDE の既定は `oep://<probe>/<port>` まで。治具で
個体を固定したいときに、設定で target を書く。

### 3.4 口の選び方

書き込みもモニタも同じ規則（oep-spec host guide §5.3 の「解決」）。attach せずに分かる情報だけで probe と口を絞る: discovery の
unit_id、口の名前、target の家系が使う wire をその口が持つか（V003 なら swio、L103 / X035 なら rvswd）。**残りが 1 つでなければ
止める**（0 なら見つからない、2 つ以上なら曖昧。一覧を出す）。板の家系に合う口を attach して探すことはしない。
家系は wire の有無の絞り込みと、attach 後の fail-closed の照合（ch32rv の `--chip`、monitor の `chip`）にだけ使う。

- 名前つきの口がある probe: `oep://<probe>/<port>` で名指す（discovery の IDE port を選ぶのがいちばん迷わない）。その名前の口が
  無ければ止まる（ch32rv は exit 10、口の一覧つき）。住所はいつも全部を書く（`any` は無い）。
- 名前つきの口が無い probe: 住所では選べない。ch32rv の `--pins swdio=<pin>,swclk=<pin>`（1 線は `swio=<pin>`）でピンを
  直接指定し、`oep://<probe>`（probe 自身）と組み合わせる。
- 専用 PID の無い probe の serial port の path を渡したときは、名前つきの口がちょうど 1 つならそれを使う（道具の便利機能）。
  2 つ以上なら止まる（一覧つき）。そのときは `oep://<probe>/<port>` を選ぶ。
- 同じ probe に届く経路は、住所の `?via=` で選ぶ（`usb`、`bulk`、`hid`、`cdc`、`net`、`tcp:<host>:<port>`、`tty:<path>`。
  oep-spec host guide §5.3）。ネットワークの probe は `oep://<probe>/<port>?via=net`、mDNS が届かないときは
  `?via=tcp:<host>:<port>`。`via` は場所の一部ではなく、無ければ host が選ぶ。
- ピンは口のラベル `S.swdio` / `S.swclk` / `S.swio` から取る。ピンを host が選ぶ wire でラベルが無ければ止まり、scan で組を探さない。

## 4. probe の serial port の原則

### 4.1 常に OEP を受け、それ以外はコンソールへ

1. シリアルに見える transport（USB CDC、USB-Serial/JTAG、UART bridge）は、いつでも OEP のフレームを受ける。フレーム以外の
   バイトは console-passthrough のコンソールが流れる先になる（設定が無ければ何も流れない）。
2. vendor bulk / HID を持つ probe では host はそちらで OEP を話す（oep-spec transports §3 の順）。CDC は実際にはコンソールだけが流れるが、
   OEP を受けなくなるわけではない（Web Serial や権限の無い環境からは CDC で話せる）。
3. どの transport から来た要求も、セッションとロックは 1 つ（oep-spec transports §3）。
4. 起動モード（setup / debugger）は持たない。設定は同じ口で行い、すぐ効く。再起動も、setup へ戻る手段も要らない。

### 4.2 フレームの形と共用の規則

- シリアルに見える transport はすべて **COBS + CRC-16/CCITT-FALSE、0x00 区切り**（UART と同じ）。`length(u16) message` は vendor bulk
  と HID（と TCP）だけ。COBS の膨らみは 254 byte に 1 byte、CDC は制御にしか使わないので差は出ない。
- PC → probe: 0x00 が来たら次の 0x00 までためて解き、CRC が合えば OEP。合わなければ（200 ms 途切れても）ためた分をコンソールへ。
  0x00 以外はすぐコンソールへ。
- probe → PC: 応答と push は `0x00 <COBS> 0x00`。**serial port ごとに送信のキューを 1 つ**（単位はフレーム丸ごと、または
  コンソールの 64 byte 程度の塊。1 つの書き手が割らずに出す。フレームは塊より先に出してよく、塊どうしの順は保つ。塊は位置付きの
  ストリームから読むので捨てなくてよい）。今の Endpoint は `Serial` に直接書き、`HardwareSerial::write` は呼び出し単位でしか排他
  しないので、この形にする。
- **生の転送を止めるのは、ロックを持つセッションの要求が来ている serial port だけ。** 別の transport にセッションがあるとき、その
  serial port の生の転送は止めない。セッション中に PC から来たフレーム外のバイトは捨てる。
- セッションが終わったら（`end`、lease の期限切れ）、**止めた位置から**生の転送を再開する（あふれていれば一番古いバイトから）。
- client: フレームの外のバイトは雑音として捨て、応答の欠落は時間切れだけで判断する。

### 4.3 排他とロックの奪い方

- **OEP の道具はシリアルを必ず排他で開く**（Linux / macOS は `TIOCEXCL`、Windows は元から排他）。排他でないと応答のバイトが別の
  プロセスに渡り、経路そのものが成り立たない。`arduino-cli monitor` は既に TIOCEXCL を使っている。
- **transport がシリアル 1 本だけの probe**は、排他で開けた時点で前の持ち主は死んでいるので、ロックはその場で force で奪ってよい。
- **transport が複数の probe**は `lock_state` で持ち主と lease の残りを読み、残りだけ待ち（上限は数秒）、持ち主が更新し続けているなら
  名指しでエラー。force は利用者が明示したときだけ。対話的な道具は lease を短く（2〜3 秒）、pytest は長く（10 秒、更新あり）。
- 「1 本だけか」は **fn 0 の describe の経路の一覧**（新しい tag。種類の並び: UART bridge / USB CDC / USB-Serial/JTAG / vendor bulk /
  HID / TCP）で判断する。USB の列挙は discovery がポートを probe ごとにまとめるためだけに使う。

### 4.4 probe の再起動の抑止

| 口 | 止め方 |
|---|---|
| P4 の USB-Serial/JTAG | `USB_DEVICE_CHIP_RST_REG` の `USB_UART_CHIP_RST_DIS`（bit2）。arduino-esp32 3.3.12 の HWCDC に API は無い |
| TinyUSB の CDC（`USBCDC`） | `enableReboot(false)`（DTR / RTS の並びと 1200 baud の touch を止める） |
| EspUsbDevice の CDC（P4 の HS） | 元から持たない |
| classic ESP32 の UART bridge | 回路なので firmware では止められない。DTR と RTS を両方 on で開けば再起動しない（`arduino-cli monitor` の既定） |

### 4.5 リンクの速さ

UART bridge の probe は 115200 で起動し、ブローカーが port_speed（oep-spec link §3）で **500000** に上げる。それより速い速さは、
利用者が `CH32RV_PORT_SPEED` で明示したときだけ試す（CH340 は 921600 で確かめを通っても、書き込みのたびに長い応答が壊れた。
500000 はそれと CH552 で崩れなかった）。上げた速さは、host が黙って一定の時間が過ぎると probe が起動の速さに戻す。USB CDC / USJ では
baud は数字が渡るだけで問題にならない。

## 5. OEP の probe の設定

### 5.1 流れ

1. ブラウザの設定ページか `oep config`（OEP 側のリポジトリ）で probe を開く。どの transport でも同じ OEP（describe、session、
   probe.config）。
2. 口ごとにピンへラベルを付ける（`S.swdio` / `S.swclk`、`S.swio`、`S.nrst`、fixture UART の `S.rx` / `S.tx`）。ラベルは probe に
   保存されるので、どの host からも同じ名前で見える。ラベルは「チップ」ではなく「場所」の名前で、チップを付け替えても直さない。
3. 素の端末でコンソールを見たい serial port には `console-passthrough` を設定する（下）。
4. `save`。

### 5.2 console-passthrough

- probe.config の項目。key は serial port（fn 0 の transport の番号）、data は wire_fn、swdio、swclk、max_speed、console_fn、
  mechanism。例: `oep config console-passthrough <port> 0 oep.wire.swio 16 --console oep.target.console --mechanism dmseq --save`。
- その口からセッションの要求が来ておらず、セッションがそのピンを取っていない間だけ、probe が止めない attach をしてコンソールを
  口へ流す。セッションが来れば素通しが先に退く。IDE と pytest の monitor は ch32rv が自分で attach する（ブローカーのセッション）。
- 試し直しは、swio は probe が決める間隔で行う。rvswd は wake が target をリセットしうるので、条件が成り立つたびに 1 回だけ。
  試し直しの間隔の設定は無い。
- rvswd の休ませ方は probe が target_id から決める（oep-spec debug §3.1。CH32L103 は low）。口ごとの設定 `rvswd-rest` で止められる。
- fixture UART のピンは口の `rx` / `tx` のラベルから plan する。

## 6. IDE との結び付き

### 6.1 monitor

- この platform の protocol serial の pluggable monitor は **ch32rv**（`pluggable_monitor.pattern.serial`）。LinkE の CDC でも OEP の
  probe の serial port でも、`wchlink://` / `oep://` でも、monitor のプロセスは ch32rv。DESCRIBE の `source`（auto 既定 / uart /
  sdi / dmdata / dmseq / rtt）は、ch32rv の既定（auto）のまま。板の既定（`monitor_port.<protocol>.source`）は渡さない（2026-11-26 にツールメニューの Monitor Source を外した）。IDE 2 の
  Serial Monitor の窓は monitor の設定のうちボーレートしか出さない（2026-11-24、Windows の IDE で確認）。
- ch32rv の monitor は、OEP の probe（と LinkE の debug の口を使う source）では**ブローカーの client** として console のストリームを
  受け、pluggable monitor の TCP へ流す（§7.2）。
- 設定の優先順は `--config` > profile の `port_config` > 板の既定（boards.txt `monitor_port.serial.<id>`）。`-m <profile>` のときは
  top-level の `default_port_config` は届かない。monitor が宣言しないキーを profile に書くと arduino-cli が exit 7 で止まる。
- 板の既定に `monitor_port.<protocol>.chip` は持たせない（2026-11-25 に外した）。ch32rv の monitor は chip をつないだ後の照合にしか使わず、読み方はつないだ chip の ID から決める。IDE 2 はモニターの設定をボード・口・プロトコルごとに保存してメニューより優先するので、Part Number の型番を渡すと、別の型番に変えたときに照合で OPEN が失敗する。OEP で口のラベルが 1 線か 2 線かを決めない場合だけ chip が線の選び方に効くが、ベンチの口はラベルで決まっている。

### 6.2 ch32rv の monitor に要る作り

- DESCRIBE のキーは `port_description`、列挙の値のキーは `value`（単数）。
- serial port の path を address に受け、`probe list` の `ports` から Link / probe を引く。source `uart` は CDC の素通し。
- **stdin の EOF で必ず終わる**（arduino-cli は CLOSE / QUIT を送らずに死ぬことがあり、tool は別のプロセスグループなので killpg も
  届かない。stdin を閉じると CLOSE は届き QUIT は届かない）。落ちるとき（接続の喪失など）は理由を data の行として流してから終わる
  （arduino-cli は tool の stderr を見せず exit 0 で終わる）。
- OPEN に error を返すと arduino-cli は exit 1 で stderr に tool の message を出す。

## 7. pytest の道具

### 7.1 家系

```text
pytest-embedded
 ├─ pytest-embedded-arduino-cli            upload / monitor
 │   ├─ pytest-embedded-arduino-cli-ch32rv  ch32rv の path、WCH-Link のロックの名前（probe:<serial>）、ch32_uart
 │   └─ oep-client-python[pytest]           oep_host、oep_uart、port_memo、ロックの名前 probe:<unit_id>、RP2040 の書き込みの hook
 └─ pytest-embedded-wireskein              test ごとの ws_run、記録先はログのディレクトリ、teardown で verify（wireskein を import）

oep-client-python   純粋なモジュール（pip）。キャプチャを記録の受け口（callback）へ渡す口を持ち、wireskein に依存しない
wireskein           純粋なモジュール（pip）。runlog は標準ライブラリだけ、verify は numpy
```

- conftest は設定だけ。ch32rv のプラグインと wireskein のプラグインの結び付き（`oep_host` のキャプチャを `ws_run` へ）は、両方が
  入っているときだけの任意の連携。
- **runtime は `dut` のまま、profile の platform が自前の monitor（`pluggable_monitor.pattern.<protocol>`）を持つときだけ自動で
  `arduino-cli monitor -m <profile> -p <port> -l serial --quiet` の子プロセスで受ける**（pyserial の URL handler として `dut` の裏に置く）。
  `pdut` は作らない。pyserial に固定する逃げ道は option。marker は使わない。tool を直接呼ぶ形は option としても持たない。close は
  stdin を閉じて少し待ち、終わらなければ SIGTERM。stdin を閉じていないのに stdout が EOF なら異常終了。
- 判定に要る情報は arduino-cli から取れる（`compile --show-properties --profile <p>` の `pluggable_monitor.*`。`board details -b` は
  profile を取らないので使わない）。fqbn は要らない（`-m <profile>` と cwd = sketch）。

### 7.2 ブローカー

probe の transport とセッションを持つのは**ブローカーだけ**。ch32rv の各コマンド（upload の flash、monitor、gdb、1 回だけの read /
reset）と pytest の `oep_host` は、どれもブローカーの **client**。

- ブローカーは**誰の子でもないプロセス**（ch32rv が切り離して起動する。stdio は捨てる）で、probe ごとに 1 つ。client は「この probe の
  ブローカーにつなぐ」と頼み、無ければ起動させる（起動の取り合いは DeviceLock と同じ利用者ごとの runtime ディレクトリの lock で
  1 つに絞る）。**最後の client が抜けてから 3 秒で終わる**（IDE がモニターを閉じてから書き込みを始めるまでの間、セッションと上げた速さを保つ。それより長くは残らない）。
- 口は 127.0.0.1 の TCP で、OEP のフレーム（仕様の TCP の形）を受けて probe との 1 本のセッションに束ねる。client ごとに corr を
  付け替え、client の `open` / `end` は受け止めて probe に出さない。client ごとの資源（接続、plan、stream、止めた hart）を台帳に持ち、
  client が切れたらその分だけ外す。待ち受けの場所は runtime ディレクトリ（ch32rv の内部。利用者は
  `ch32rv broker endpoint --probe <sel> --json` に聞く）。
- **どの順で立ち上がっても同じ**。IDE は monitor を開いたまま debug を始められ、debug 中に monitor も開ける（§10）ので、monitor と
  gdb server はどちらが先でも同じブローカーの client になる。3 つ以上でも同じ。昇格や引き継ぎは無い（client が落ちても、その
  client の資源が外れるだけ）。
- 1 回だけのコマンドも同じ経路を通る（経路は 1 つ）。
- LinkE も同じ: ブローカーが LinkE の debug の口（vendor）を持ち、gdb と dmseq などの monitor を同時に使える。uart の source の
  monitor は CDC（TIOCEXCL で排他）だけを使うので、ブローカーにつながず probe の lock も取らない。

pytest の側:

1. upload / monitor: pytest-embedded-arduino-cli → arduino-cli → ch32rv（client）。
2. fixture: oep-client の pytest プラグインが `oep_host` を作る。ブローカーは OEP の標準（oep-spec の host ガイド §7.1 / §7.2:
   `oep.probe.share`、利用者ごとの `oep/brokers/<unit_id>.json`）で見つけ、ch32rv の monitor がプローブを持つときは、そのブローカーが
   出るのを ini の `oep_broker_wait` 秒まで待つ。ch32rv 0.31.0 から、ch32rv のブローカーもこの標準に替わった（古い ch32rv とは相乗りできない）。
   その probe の serial port をプラグインの peers として開かせてはいけない（pyserial が握る）。

仕様の変更は無い（probe から見える transport とセッションは 1 つのまま）。

### 7.3 ベンチの platform の入れ方

ベンチ（`tests/run_hardware.py`）は作業ツリーを試験ごとの `user/hardware` に symlink し、`platform.local.txt` で固定した版の
ch32rv と ch32rv-toolchain を指す（`tools/index/fetch_tools.py` が取る。`CH32_TEST_CH32RV`、`CH32_TOOLCHAIN_BIN` で別の版に替えられる）。利用者と同じ「index から入れる」形の検査は、リリースの前に
`tools/index/install_check.py`（archive と index を作って loopback で配り、まっさらな data ディレクトリに `core install`）で行う。

## 8. ch32rv の範囲

書き込み・デバッグ・人が使うモニタ・discovery・ブローカー。OEP の probe でも `ch32rv gdb` が gdb server を出す（DM の操作は `DtmAccess` に載り、OEP の transport がそれを実装する）。ブローカーはセッションを長く保持する client（gdb server）の資源を client ごとに追い、gdb server もブローカーの client（§7.2）。キャプチャや fixture
の仲介は持たない（試験の間は pytest の `oep_host` がブローカー経由で直接 OEP を話す）。

## 9. 未決

- 切り離したブローカーが Windows / macOS でも生き残るか（IDE / arduino-cli が子を job object などでまとめて消さないか）。Linux は
  確認済み（§10）。
- ESP32 系の probe の port を開いたときの reset の振る舞いの、Windows / macOS での確認（§10 の最後）。

## 10. 確かめた事実（決まりの根拠。2026-09-24〜29 の実測）

- Linux の tty は `TIOCEXCL` で 2 つ目の open が `EBUSY` になる。`arduino-cli monitor` が開いている間も `EBUSY`。root は素通り。
- classic ESP32 の UART bridge は、DTR と RTS を両方 on で開くと再起動せず、両方 off にして開くと再起動した。`arduino-cli monitor`
  の既定は dtr=on、rts=on。
- CH32 の debug の線は probe の内蔵プルに勝たず、何もつながっていないピンと同じに見える（X2）。ピンを一瞬駆動して内蔵プルで
  戻るまでの時間も、接続ピンと未接続ピンで差が無かった。止めない attach は動いているアプリを 0.5 µs の分解能で乱さず、約 170 ms
  かかる（X3）。
- arduino-cli 1.3.1: 板に `upload.protocol` が無いと素の upload は「A programmer is required」。`upload.tool.<protocol>` と port の
  properties（vid / pid / serialNumber）で経路を決められる。自前の discovery は `pluggable_discovery.<id>.pattern`、自前の monitor は
  `pluggable_monitor.pattern.<protocol>`。ch32rv の discovery を登録すると LinkE 7 台が `wchlink://<serial>` で並び、`upload -p
  wchlink://…` が programmer なしで書けた。
- pluggable monitor: tool との制御は stdio、データは TCP（OPEN <host:port> で arduino-cli が待ち受け、tool が接続）。`arduino-cli
  monitor --quiet` の子プロセスは両方向ともバイト透過（0x00〜0xFF、CR / LF）、tool → pytest の遅れ 0.4 ms、起動から最初のバイト
  まで約 1 秒（`-l serial` で 0.8 秒）。OPEN より前に stdin に書いたバイトは捨てられず、data の接続の直後に順のまま届く（OPEN を
  2 秒遅らせても同じ）。stdin が EOF だと設定の列挙だけで exit 0 してセッションを開かない。tool は列挙用と本番用で
  2 回起動される。tool は別のプロセスグループ。stdin を閉じると CLOSE が届き（QUIT は無し）0.02 秒で exit 0。DESCRIBE の列挙の
  値のキーは `value`。DESCRIBE の `protocol` は port の protocol と照合され、違うと OPEN 前に「invalid monitor protocol 'serial': only
  '…' is accepted」で exit 1（`--describe` の表示は通る）。設定の優先順は `--config` > profile の `port_config` > 板の既定、`-m` のとき top-level の `default_port_config`
  は届かない、変わった設定だけ CONFIGURE される、宣言に無いキーは exit 7。OPEN の error は exit 1 + stderr、セッション中に tool が
  落ちると stdout EOF + exit 0 + stderr 無し。`-m` のとき読む platform.txt は profile 用の写し（`~/.arduino15/internal/`）。
  OPEN の返事は 6 秒遅れても通るが、9 秒遅れると data の接続の直後にエラー無しで閉じる（exit 0）。tool が返事をしないと
  `Port monitor error: timeout waiting for message` で exit 1。
- Arduino IDE 2.3.10: upload の前は monitor を一時停止する（`notifyUploadStarted` → pause）が、debug の開始（`startDebug` →
  `arduino.debug.start`）は monitor に触れない。monitor を開いたまま debug を始めることも、debug 中に monitor を開くこともある。
- Linux: arduino-cli が起動した monitor の tool から、切り離した子（double fork + setsid）を起動すると、子は arduino-cli の終了後も
  生き残り（別の session、親は init に付け替わる）、arduino-cli の終了は遅れない。
- sketch.yaml の `default_fqbn` / `default_port` / `default_programmer` / `default_port_config` は CLI の flag なしで効く。
  `compile --show-properties=expanded` は `runtime.tools.*.path` を解いた形で返す。symlink で入れた platform では tool の依存が解けない。
- factory ISP: BOOT ピンの家系と、ソフトからしか入れない家系（V003 / V00x、X035 / X315）。M030 は無い。UART は `57 AB` の framing、
  115200（wch-protocols）。
- ESP32 系の probe の port は、DTR を立てたまま(pyserial の既定)なら開いても閉じても reset しない(P4 の USB-Serial/JTAG、
  CH340 越しの classic ESP32 と P4、CH343 越しの S3。2026-09-24)。DTR=0 で開くと reset するのは、pyserial が DTR を先に、
  RTS を後に書くので、途中で RTS=1 / DTR=0 = EN low を通るため。esp-idf-monitor は RTS を先に落とすので reset しない。
  RP2350(arduino-pico、USB は picosdk)はどの組み合わせでも reset せず、DTR=0 では CDC の出力が止まるだけ。Windows / macOS は未測定。
