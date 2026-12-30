# TODO

まだしていないことだけを書きます。終わったものは消し、決まったことは ADR・各文書・CHANGELOG へ移します。
機能の一覧は [未実装の機能](docs/dev/unimplemented.ja.md)、コアの範囲は [プロジェクトの対象](docs/dev/project-scope.ja.md)。

作業の進め方とリリース前の確認は [開発ワークフロー](docs/dev/development-workflow.ja.md)。

## 進める順番

- [ ] **正式リリースの前の確認**（一覧は [開発ワークフロー](docs/dev/development-workflow.ja.md) の「リリース前の確認」）
  - [ ] 6-3 の H417 の工場ブートローダーが消えた原因を調べる（中身は書き戻し、電源投入で起動する）。LinkE のファームウェアの全消去は、逆アセンブルで読む限り BOOT 領域に触れない。
  - [ ] H417 の BOOT 領域の消去のしかたが不明（書き込みは FLASH_CTLR のビット 29 + FTPG、鍵は KEYR と MODEKEYR）。6-3 の 0x1FFF4000 では、PER とビット 17 が、ビット 29 の有無、鍵、起動状態、番地（0x1FFF4000・0x080F4000・0x4000）を変えても無視された（EOP が立たない）。
    BER は 64 KB 単位で、UID のある 0x1FFFE000 以降を含むので使わない。用途不明のビット 27 / 28 / 30 との組み合わせは未確認で、試す前にユーザーに確認する。消えた石には、消去なしで書き戻せる。6-3 に試し書きの目印が残っている。
  - [ ] V205（5-2）の BOOT 領域（0x1FFF0000、3328 B）が空。遅くとも 2026-12-10 には空で、Debug Module 越しの全消去では消えない（目印を書いて確かめた）。最初から空だったのかは不明。別の V205 があれば読んで比べる。
  - [ ] 同梱の後にコアを直したら、影響する試験を候補のコミットで流し直す。
  - [ ] 単体試験の `test_lossy_link[1]`（パケットを落とすリンク）が 1 回だけ失敗した。落ちた項目の記録は残していない。同じ試験の 34 回（うち 18 回は CPU の空き 0 % で 6 本同時）では再現しない。
    次に出たら、失敗の出力（どの項目か、リンクの落とした数）を全部残して調べる。単体試験は出力をファイルに残して流す。
  - [ ] CI（例の全系列、ツールメニュー、install-test）が候補のコミットで通っていることを見る。
- [ ] 0. **遠隔更新（Remote Update、ArduinoOTA）の残り**。リリースの時期はユーザーが決める。作りは [Remote Update の仕組み](docs/dev/remote-update.ja.md)。
  - [ ] メニューを出しているが実機で確かめていない系列: V208・V303・V305・V317・V467・H415・H416。ローダーは確かめた石と同じバイナリ（H416 だけ別）。台が要る。
  - [ ] V208 の遅い flash: データシートでは 480 KB − ゼロウェイト部だが、コアは無いもの（0）として扱い、Remote Update の上限も 41〜51 KB。台があれば `ch32rv_flash_chip_size()` で確かめて直す。
  - [ ] V307 の `eth-ota-loader` で、起動直後の `ch32rv ota list` に V307 が出なかったことが 1 回（V407 と H417 の試験を並行していたとき。ほかの 2 台は出た）。
    原因は不明。同じ手順の 23 回、続けての検索 45 回、「起動 → すぐ検索」の 72 回（うち 60 回はほかの検索を並行）では再現しない。違ったもの: 受信があふれた後の作り直し。
    残る見立て: アドレスが取れた後にリンクが約 1 秒切れる（起動 270 回で 1 回。切れた理由は未確認）。検索が待つのは 1 秒なので、重なれば出ない。
    起動の 6 割で、0.4 秒後につながって 0.1 秒で切れ、約 2.4 秒でつながり直すのは別のこと（相手の仕切り直し。アドレスより前）。
    次に出たときは、試験が検索の前後の MAC の状態（リンクがつながった回数を含む）を出す。
- [ ] 1. **未実装の残り**（各項目の詳細は未実装の一覧）
  - [ ] I2C の DMA と CH32RVSPISlave のハードの NSS（除外: 待たない Wire の API と一緒に作る）
    - スレーブの上限クロックの測りには速いマスターが要る（ハードの SPI どうしの配線か、[oep] の dedicated GPIO）。
    - 今のプローブの spi-controller の上限は 750 kHz で、8 系列ともそこまでは正しく動く。
  - [ ] M030 の ADC の比較を TIM で捕捉（EVT TIM/ADC_Capture、センサーレスのモーターのゼロクロス用）。モーターを回せる台ができてから入れる（決定）。
    - 試したこと: ADC が 4 チャンネルを回り続け、1 番目（基準）と 2〜4 番目の大小の XOR が変わるたびに、TIM1・TIM2・TIM3 のどれでも前の変化からの時間を捕捉できる。
      ベンチの板で、端子を動かさずに UART の TX（PB6）を信号にして、ビットの幅を 1 周（16 µs）の刻みで取れた。割り込みも CPU も要らない。
    - CTLR3 の CMP_XOR_MODE を立てると、1 変換（4 µs）ごとに比べ直す。3 つが同じ信号だと 1 回の変化が 3 つに分かれるので、位相の違う 3 相の入力に使う。
    - 案: `CH32RVAdcHall hall(TIM2); hall.begin(基準, U, V, W);`、`state()`（3 ビット）、`onEdge(関数)`（状態と前の変化からの µs）。PWM は TIM1 を使うので TIM2 / TIM3 で受ける。
    - 今のベンチの M030 は端子を出力にしない決まりなので、別の台が要る。
  - [ ] GPHA のウォーターマーク（指定した行まで進んだときの知らせ）。要望が出たら入れる（決定）。
    - 試したこと: LWR に行の番号（0 から）を書くと、その行を書き終えたときに TWIF が立つ。320×240 の塗りつぶし（772 µs）で、60 行目は 197 µs、120 行目は 389 µs。
      高さ以上の番号では立たない。LWR は次の仕事でも残る。
    - 案: `onLine(行, 関数)`。行を渡さなければ何も変わらない。書き終わった所から順に表示へ回す、次の仕事の準備を早く始める、という使い方になる。
  - [ ] 読み出し・書き込みの保護、M030 のフラッシュの ECC（除外: 石を傷める。専用チップで、事前にユーザーに聞く）
  - [ ] 工場 ISP への入口（H41x、BOOT_MODE の無い系列）、user flash の DFU ブートローダー（除外: 電源の入れ直しを見る経路が要る）
    - H417 は BOOT_MODE を立ててシステムリセットしても ISP に留まらない。ISP に入る条件は電源投入時のもの（USB ISP は PA12 High）。
    - 6-2 には今 UART ISP（PB6/PB7）の線も DP の線も無い。
    - 見る道は 1 つ: 同じプローブの先の Pico の USB で D+ を引き上げたまま H417 の電源を入れ直し、Pico をホストにして 1a86 の ISP の機器を探す。
  - [ ] USB: USBSS の U1/U2/U3、V407 のデバイスとホストの同時、ホストの UVC の制御（除外: 配線と設計の判断）
    - v203rbt6-ch549 の PA11 / PA12 はホストにつながっておらず、USBD の列挙は確かめられない。
    - UVC の制御は EspUsbHost にも API が無いので、形から決める。
  - [ ] 機材待ちの実装（除外）
    - PD の DRP・Swap: 2 台の CC どうしの配線が要る。
    - CAN の TTCAN・FD: トランシーバーと相手が要る。
    - I3C・SWPMI: 相手が要る。
    - FSMC: 外部メモリが要る。
    - 外付け SPI Ethernet: W5500 などが要る。
    - M030 の OPA: 入力を駆動する試験になり、M030 の端子を出力にしない決まりに当たる。
    - SAI の AC'97: 試すと CNRDY が立つだけ。FS と SDI の線（またはコーデック）が要る。

## ソフト USB（CH32RVSoftUsbDevice）

- [ ] HID シリアルの自動書き込みとモニターを、IDE 2 の画面・Windows・macOS で確かめる。
- [ ] ユーザーの Windows で、V003 の受信の誤りを測り直す（エッジの受信にした後）。
  - 前回の測りでは、ユーザーの PC だけ SETUP の CRC 誤りが約 1.7 % あった（ベンチは 0）。
  - 壊れた SETUP には STALL を返す。そのため、データ段の無い列挙の要求（SET_CONFIGURATION など）に当たると構成なしで残る。
    Linux は再試行しない。
- [ ] UIAPduino の V006 の板が出たら、ボードを足す（LED は PC3）。
  - 例の生成（sync_example_profiles.py）は `board:` を 1 つしか持てない。V003 と V006 の両方でビルドする宣言を足す。
  - UIAPduinoBootloader は、V006 の BOOT 領域の大きさと像を用意して石で選ぶ形にする。
- [ ] WeAct V003 のボタン版のブートローダー（上流の bootloader/、BTN PD7）。
  - 8-1 では CMD B の後すぐアプリへ戻った。8-1 は NRST 有効・D- のプルアップ固定で、WeAct の板と条件が違う。
  - 板が無いので、今は上流そのままの像を使う。
- [ ] 再発したら記録を取るもの（どれも再現していない）。
  - 10-2 の V006 がアプリで低速の列挙に失敗し続け、デバッグの線のリセットでも戻らない。
    出たら、ch32rv の reset がシステムリセットか、HSI の trim・クロックの状態を読む。
  - `ch32rv monitor --source hid --port ch32rv-hid://…` が「no HID device」で開けない。
    出たら /sys/class/hidraw の対応と ch32rv の出力を [ch32rv] へ。

## フラッシュと容量

- [ ] V103 が、書いた直後のスケッチのページの書き込みで止まり、デバッグも NRST も届かなくなった（2 台で 1 回ずつ。再現しない）。
  - 電源の切り入れで戻る。最初に止まった原因は分かっていない。

## 試験と配線

- [ ] USB の試験の配線（ユーザー: すぐにはできない）。網羅の軸とつなぎ方は tests/TEST_PLAN.ja.md の「USB の網羅の軸」。
  - H417 の 3 台目（A、LinkE で OEP に相乗り）。
    - A の SS → USB3 の PPPS ハブ → C（6-1 の nano）の SS と USB3 メモリ（UAS）。
    - A の FS → USB2 の PPPS ハブ → C の FS、Pico、LS の機器。
  - 部品:
    - 外部給電の USB3 の PPPS ハブ。
    - USB2 の PPPS ハブ（マルチ TT とシングル TT）。
    - VBUS を切った A–A の USB3 ケーブル。
    - USB3 メモリ（UAS）、USB2 メモリ。
    - LS のキーボードかマウス。
  - HS は V407 で: USBHS1 のホスト → マルチ TT のハブ → USBHS2 のデバイス・P4・Pico・LS。
  - ホストのコントローラーの配線待ち（表は TEST_PLAN の「ホストのコントローラーの配線待ち」）:
    - V103 の USB の口 → Pico。
    - V307 の USBHS → P4。
    - V407 の USBHS1 → USB2 の PPPS ハブ。
    - H417 の USBHS → P4（SWD が外れるので単発、起動待ちのイメージで）。
- [ ] 配線を待つ試験・実装:
  - デバイスの suspend / resume・リモートウェイクアップ（usb-peer-power）。眠らせる相手は CH32RV しかない（Pico の TinyUSB・EspUsbHost にホストの suspend が無い）。
  - STALL の解除と、相手のリセット後の再通信を FS / HS で（SS は usb-ss-iso で済み）。
    Pico（rp2040）のホストは clear_stall が panic なので、相手は CH32RVUsbHost にする。
  - 同じ OEP プローブの 2 つの口に DUT と相手を置いたときの、2 つのモニター。
  - usb-peer-media のホスト役は 64 KB の石に入らない。その組を place で飛ばすかは配線のときに決める。
  - 実機で最初に見るもの: ホストの長い構成記述子の窓の読み直し（USBFS・USBHS・USBSS の HCD）、2 LUN の GET_MAX_LUN。
  - USB の未実装で試験の相手に要るもの: デバイスの LS（FS の DCD の低速）、LPM（L1）。
- [ ] PC の libusb の試験の残り: サスペンドとリモートウェイクアップ・LPM / U1 / U2（sysfs への書き込みに root が要る）。
- [ ] USB とコアのほかの処理との共存の契約: 何との共存かを決めてから試験を作る。
- [ ] 1 台も走らない case: pd（pd の記録を持つ台が無い）。usb-peer 系は V103・V203C8T6・V307 に USB の線が無い。usb-peer-media は V407 だけ。
- [ ] 常駐ベンチに USB PD の配線を足し、pd-peer の case を作る。
  - CH32RV の 2 台の CC どうしと GND をつなぐ。C-to-C なら VBUS もつながるので、ソースは 5 V を出さない。
  - 組み合わせは確認の薄い系列から（V205 PA0 / PA1、H417 PB3 / PB4、L103 PB6 / PB7、X035 PC14 / PC15 など）。ユーザーと決める。
  - 片方を `USBPDSource`、もう片方をシンクにし、交渉（Source_Capabilities → Request → Accept → PS_RDY）を両側から見る。
  - ソースで確かめること:
    - Rd の検出と向き。
    - 固定と PPS の契約、Get_Source_Cap、Soft_Reset / Hard_Reset。
    - PPS の途絶（15 秒）、Reject、取り外し。
    - コールバックが false を返したとき。
  - X035 をソースにするなら、WeAct の板の CC の 5.1 kΩ（R4 / R5）を外す。
  - 他系列の PD（L103 / M103、V205、X305 / X315、H41x、M030 の USBPD0）はビルドだけ。8 MHz の BMC が通るかもここで見る。
    M030 の USBPD1 は未対応。
- [ ] H417 の HSADC の配線（periph の hs-adc。VDDIO の PF8〜PF10 にラベル付きの線。PC0〜PC3 は VIO18 なので使わない）。
- [ ] M030（モーター基板）の板の目視の確認（ユーザー）。11-21 に試験が PA7 に PWM を数秒出した。
  - ソフトから見える範囲では正常（selfapi PASS）。起動の穴（.env の読み忘れ）は塞いだ。

## CH32H41x

- [ ] WeAct Logic Analyzer V2 で OEP の H417 ファームを動かす（スロット 2）。
  - oep-client-python と oep-probe-arduino の次のリリースが出たら、tests の oep-client を上げる。
    そのとき、Pico の対向がある 3 台（V205 5-2、X035 4-1、X315 6-3）で usb-peer-* を流し、起動中の broker とすれ違って `Locked` で落ちる件が直ったことを確かめる。
    Pico への長い行の送信も速くなる（[oep] が採用済み）。usb-peer-firmware が 10 分から数分に縮むことを確かめる。
    そのうえで LA V2 で同じ測り（8ch×200 MS/s・16ch×100 MS/s の 6 秒、16ch×200 MS/s の 1 秒）をもう一度する。
  - [oep] は OepH41xLogic をこのコアの `maxTransfer()` に合わせる。SuperSpeed の機器の backlog の既定を大きくするかは [oep] が判断する。
  - oep-probe-arduino に LA V2 の例を置くのは、安定して動いてから（ユーザー）。
  - 起動時の VIO18 は PA5 の DAC2 が基板のレギュレーターの電圧を決め、チップの LDO は切る。入力の前段の回路図が無いので、出力にしない。
- [ ] arduino-cli 1.6.0 / 1.6.1 の `upload` が固まることがある（上流の不具合 2 件。報告済み）。
  この機械の `~/.local/bin/arduino-cli` は 1.5.1 に戻してある（ビルド結果は 1.6.1 と同一。1 は起きない、2 は偽の 40 ポートで 8 回中 1 回）。上流で直るまで上げない。
  1. 書き込みの道具を起動する前: serial-discovery 1.5.2 が `add` を START_SYNC の `OK` より先に出し（30 回中 3 回）、それが 6 個以上あると、
     pluggable-discovery-protocol-handler v2.2.2 以降の `jsonDecodeLoop` が `statusMutex` を持ったまま 5 個の枠に送って止まる。
     `StartSync` の失敗の片付けも同じロックを待つので戻らない。1.5.1 までは固まらない（`add` を捨てる）。偽の discovery で毎回再現する。
  2. 書き込みの後: ポートが多いと、`DiscoveryManager.Watch` が `watchersMutex` を持ったまま 10 個の枠に送って止まり、`PortWatcher.Close()` が
     同じロックを待つ（偽の 40 ポートで 1.6.1 は 8 回中 5 回）。
  3. 固まらないが遅い（未報告、1.5.1 で確認）: ポートごとに VID:PID を Arduino のサーバーへ問い合わせる間に 10 個の枠があふれると、
     500 ms で受け手を外す（`Watcher is not able to process events fast enough`）。目的のポートが届かず、`--discovery-timeout` いっぱい待つ。
     答えは 24 時間覚えるので、起きるのは覚えていないとき。試験と候補の確認では問い合わせを止めた（`network.cloud_api.skip_board_detection_calls`）。
  - 1.5.1 でも 2 は起きる（全体試験の約 440 項目で 1 項目。偽の 60 ポートでは 105 回中 8 回で、3 の設定の有無で差は見えない）。
  - 試験の側: `run_hardware.py` は upload の出力が 120 秒止まると打ち切る。goroutine の一覧が 2 と一致し、ほかの失敗が無いときだけ、その項目を流し直す（`tools/index/arduino_cli_hang.py`。2 回まで。`result.json` の `arduino_cli_hangs` に残る）。
- [ ] V203RBT6 用のイメージが入った V407 が、SWIO に答えなくなった原因（未確認）。オプションバイトではない。残る見立ては、SYSPLL を設定せずに SYSCLK を PLL に切り替えたこと。台は BOOT0 + リセットで戻した。
- [ ] H417 同士の SuperSpeed の残り（誤りは 10 万パケットに 1 つほどまで下げた。設定と測定値は ch32rv_usbss.h の `ch32rv_usbss_phy_near()`）:
  - スクランブルありでは、振幅と利得を直しても 0.5 秒に約 900 回 Recovery する。線の誤りとは別の原因で、未解明。
    スクランブルなしで動くので、使う上の支障は無い。
  - デバイスの suspend の試験（usb-peer-power）には、USB 2.0 の口どうしの CH32RV の対向が要る（配線待ち。SS のホストは U3 に入れない）。
- [ ] USBSS のホストの未確認のもの:
  - U1/U2/U3 からの復帰（ホストの LGO が効かない）。
  - SS ハブ越し、1 間隔に複数 burst の等時（Mult>0）。
  - USB3 メモリ相手の大きな読み書きと速さ。
  - ERDY にデバイスのアドレスが出ないので、ハブの先の SS の機器が複数だと、どれの ERDY か決まらない。
- [ ] USBSS のデバイス → ホストの線の誤りをさらに減らす（等時 IN では間隔が失敗、バルクでは送り直しになる）。
  - 分かったこと: 1 パケットずつの線の誤りで、送信側の余裕の問題。同じリンクのまま強調だけを変えると、3.5 dB で 110 パケットに 1 つ、
    既定の 6 dB で 40 万に 0〜1。6 dB でも時間帯により 1〜2 万に 1 つになる。burst・Mult・バッファの場所・CPU の負荷では変わらず、
    リンクの張り直しも起きない。公開されている設定では 6 dB が最良。
  - 残り: 未公開の PHY の値（0x0D の振幅、0x0C の [3:2]）を PC 側のリンクで試す。ハブを通さない口が要る（配線。
    ハブ越しに弱い信号を出すとハブが固まる）。
- [ ] Pico（TinyUSB）をデバイスにしたとき、バルク IN がまれに 1 秒以上 NAK のままになる原因（未確認。コアのドライバは使わない実験で出た）。
  - X035 のレジスタを直接動かすホスト（4-1）で 64 + 200 バイトの往復を繰り返し、5 分ほどの間に 6 回。同じ手順をその後 96000 回流して 0 回で、条件が分からない。
  - 止まった直後の Pico は次のパケットを出せる状態で（buffer control の FULL と AVAILABLE が立っている）、次の要求で古いデータが出てくる。
  - また出たら: `work/x035-lost-ack/` の実験（止まった瞬間の応答を 24 回分記録する）を同じ台ですぐ流し、Pico の SOF 割り込み（TinyUSB の RP2040-E15 の回避が使う）が止まっていないかも見る。
- [ ] WCH から NLP の報告に返事が来たら、USBSS の再送の不具合も追加で知らせる。
  - 中身: 相手が再送を求めたパケットを、DTCM やフラッシュから送ると -32・+352〜416 B（ときどき 3 KB 先）から読み直し、正しい CRC で送る。デバイスでもホストでも起きる。共有 SRAM からは起きない。
  - コアの側は済み（共有 SRAM からだけ送る）。
- [ ] USBHS のドライバの実機確認。PB8 / PB9 が SWD と兼用なので、デバッガを外して確かめる。
- [ ] UHSIF の残り:
  - 速い信号での確かさ（外の発振器かプローブで 50〜200 MHz）。
  - 外部クロックと出力の向き。
  - 32 ビット幅・400 MS/s を続けて流せるか。
- [ ] UHSIF のスレーブのモード（優先度低）。
  - `libUHSIF.a` の表（`UhsifTransition_Slave_*` など）から docs/dev/h417-uhsif.ja.md の読み方で解読できる見込み。
  - 確かめるには、外からクロックとデータを出すマスターが要る。
- [ ] BOOT 域のブートローダー（DFU）から起動したときに V5F が動くこと、DFU での書き込みを V5F で確かめる。
  - 入口は 0x08000400。
  - この台の USB は SS の線だけなので、配線待ち。

## USB とネットワーク

- [ ] 新しい系列の USB の実機確認（DUT の USB 端子を配線してから）。
  - HSI から作る 48 MHz の精度。
  - V103 の EP4〜7 の自動トグル。
  - HS の PHY と HSE。
  - デバイス側がビルドだけのもの: 第 1 世代 USBHS（V30x）、USBD（V20x）、V103、V467、X305、X315 の USBSS。
  - ACK が線の上で失われたときの試験（usb-peer-classes）はフルスピードだけ。ハイスピードで起こす相手が無い。
- [ ] ホストの残り:
  - ハブ越しの低速デバイス（PRE PID の実機確認）。
  - split の CLEAR_TT_BUFFER。
  - HS のハブ越しの FS / LS のデバイスで、書き込みを途中で打ち切ったあとの最初のパケット（直結では欠けない。split は start と complete の間で打ち切ると、デバイスが受け取ったか分からないまま次へ進む）。
  - 第 1 世代 USBHS の split。
- [ ] ファイルシステムの残り（docs/dev/filesystem.ja.md）:
  - FAT を NOR に載せる摩耗分散の層。
- [ ] IP の残り（docs/dev/network-stack.ja.md）:
  - V317 の実機。
## デバッグの出力

- [ ] Arduino IDE 2 で Monitor Source が効かない（上流 arduino/arduino-ide#2988）。
  - 回避は docs/guide/debug-output.ja.md に書いてある。上流が直したら外す。

## PIOC

- [ ] 実際の DS18B20 で PiocOneWire を確かめる（部品が要る）。
- [ ] 8:1 のアナログスイッチ（CH448・74HC4051）で `CH32RVAdcStream::setScanOutput()` を確かめる（X305 / X315。部品が要る。カウントの出力は確認済み）。
- [ ] 実際の DHT11 / DHT22 で PiocDht を、双方向 DShot の ESC とモーターで PiocDshot を確かめる（部品が要る）。
- [ ] L2 以降のマクロ（待ち時間、構造化、部品、雛形）を設計する。
  - 置き場はコアでなく、スケッチのプロジェクトのファイル。
  - 案は work/pioc-handoff-20261119/macro-spec.ja.md。SFR の名前を C++ と共有する形もそこで決める。
- [ ] エミュレータと pytest の pioc-sim:// は後で検討する（引き継ぎ資料の 5 章）。
- [ ] 代表ユースケース「X035 の USB PD シンクと PPS の操作画面」。PD の充電器・画面・ボタンが要る。

## examples

例を足すときの決まりは [examples のビルド規則](docs/dev/examples-build-rules.ja.md)。

- [ ] ビルドだけで、実機で確かめていない例（部品が要る）:
  - WeActCH32X035OledTouch: PD の一覧・固定の要求・PPS の 0.1 V 刻み・断られたときの表示・タッチの閾値を見る。
    要るもの: WeAct X035・SH1106・PPS の充電器・タッチの線。
  - HostHubDevices のハブの先の表示（`on hub … port …`、口の数）と、1 台を抜いても残りが動くこと。要るもの: USB のハブと機器 2 台。
    根の口に直接つないだときの表示・キー・抜き挿しは確かめてある。
- [ ] まだ無い例:
  - `PeripheralRoutes`（`setPins()` / `setRoute()` で選べる経路と不正な組み合わせ。配線が要る）。
- [ ] 応用の候補:
  - ETH↔UART 中継、audio 録音、カメラ（DVP）の表示。
- [ ] API はあるが、例がまだ無いもの（配線か部品が要る。自分の端子だけで動く形にできるものから）:
  - SPI の CRC（`setCRC()`）と half-duplex、Wire の 10 bit・PEC、QSPI の memory map（`memoryMap()`）、CAN の 2 台。
- [ ] ドライバが先に要るもの: I3C、CAN FD、FMC・PSRAM、SerDes、SWPMI、FAT のカードの USB との所有権の切り替え。
- ESP32 の Wi-Fi / BLE / ESP-NOW / Matter などと、EVT の OS 移植・CoreMark・製品デモは、例をそろえるためだけには足さない。

## 系列ごとの残り

[ペリフェラル対応表](docs/reference/peripheral-support.ja.md) の ○ / ◐ の中身と、[未実装の機能](docs/dev/unimplemented.ja.md) も見る。

- [ ] X305 / X315 の Wire（プルアップの配線が要る）と、既定以外の route。
- [ ] X315・M030 で I2C が実際に通信できるか（FREQ を 60 / 48 で頭打ちにしている。ベンチに線が無い）。
- [ ] L103 / M103・V205 の lightSleep() は停止モード 1 で入る。
  - モード 3（LPDS=1）は FLASH_LP を設定しないと戻らない。
  - 使うなら、設定して消費電流を測ってから。
- [ ] X305 の CPU Clock・HSE・USB の実機確認（ベンチに無い）。
- [ ] CH32RVSPISlave をハードの SPI マスターで上限まで測る。
  - V407 は PA5 / PA6 / PA7 がプローブの線に無く SKIP（配線待ち）。
