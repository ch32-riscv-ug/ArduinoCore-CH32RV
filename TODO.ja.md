# TODO

まだしていないことだけを書きます。終わったものは消し、決まったことは ADR・各文書・CHANGELOG へ移します。
機能の一覧は [未実装の機能](docs/reference/unimplemented.ja.md)、コアの範囲は [プロジェクトの対象](docs/dev/project-scope.ja.md)。

作業の進め方とリリース前の確認は [開発ワークフロー](docs/dev/development-workflow.ja.md)。

## 進める順番

- [ ] 0. **遠隔更新（Remote Update、ArduinoOTA）の残り**。リリースの時期はユーザーが決める。作りは [Remote Update の仕組み](docs/dev/remote-update.ja.md)。
  - [ ] メニューを出しているが実機で確かめていない系列: V208・V303・V305・V317・V467・H415・H416。ローダーは確かめた石と同じバイナリ（H416 だけ別）。台が要る。
  - [ ] V208 の遅い flash: データシートでは 480 KB − ゼロウェイト部だが、コアは無いもの（0）として扱い、Remote Update の上限も 41〜51 KB。台があれば `ch32rv_flash_chip_size()` で確かめて直す。
  - [ ] V307 の `eth-ota-loader` で、起動直後の `ch32rv ota list` に V307 が出なかったことが 1 回（V407 と H417 の試験を並行していたとき。ほかの 2 台は出た）。
    同じ手順の 23 回と続けての検索 45 回では再現せず、原因は不明。違ったもの: モニターの接続でリンクが切れる、受信があふれた後の作り直し。次に出たときは試験が MAC の状態を出す。
- [ ] 1. **未実装の残り**（各項目の詳細は未実装の一覧）
  - [ ] I2C の DMA と CH32RVSPISlave のハードの NSS（除外: 待たない Wire の API と一緒に作る）
    - スレーブの上限クロックの測りには速いマスターが要る（ハードの SPI どうしの配線か、[oep] の dedicated GPIO）。
    - 今のプローブの spi-controller の上限は 750 kHz で、8 系列ともそこまでは正しく動く。
  - [ ] M030 の ADC の比較を TIM で捕捉（EVT TIM/ADC_Capture、センサーレスのモーターのゼロクロス用）（除外: API の形を決める）
    - 決めること: 比較のチャンネル・閾値・捕捉の受け取り方。
    - 決まれば、PB6 の UART TX を比較の信号にして、M030 の端子を動かさずに試せる。
  - [ ] 読み出し・書き込みの保護、M030 のフラッシュの ECC（除外: 石を傷める。専用チップで、事前にユーザーに聞く）
  - [ ] 工場 ISP への入口（H41x、BOOT_MODE の無い系列）、user flash の DFU ブートローダー（除外: 電源の入れ直しを見る経路が要る）
    - H417 は BOOT_MODE を立ててシステムリセットしても ISP に留まらない。ISP に入る条件は電源投入時のもの（USB ISP は PA12 High）。
    - 6-2 には今 UART ISP（PB6/PB7）の線も DP の線も無い。
    - 見る道は 1 つ: 同じプローブの先の Pico の USB で D+ を引き上げたまま H417 の電源を入れ直し、Pico をホストにして 1a86 の ISP の機器を探す。
  - [ ] H41x: V3F が主のときの V5F の 2 つ目のコア、V3F の停止・再起動（除外: 止め方の形を決める）
    - 片方のコアだけを止める・リセットするレジスタは無い（PFIC_CFGR・PFIC_SCTLR は SYSRST だけ）。
    - 止める API は協調の形か、IPC の割り込みで戻らせる形になる。
  - [ ] USB: USBSS の U1/U2/U3、V20x の USBD と USBFS の同時、V407 の 2 デバイス、ホストの UVC の制御（除外: 配線と設計の判断）
    - v203rbt6-ch549 の PA11 / PA12 はホストにつながっておらず、USBD の列挙は確かめられない。
    - 2 デバイスは、1 スケッチに 2 つ目の CH32RVUsbDevice を持てる形の設計が要る。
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
  - softusb-upload で、discovery が `ch32rv-hid://` の口を見つけない（port not found）。出たら discovery の出力を [ch32rv] へ。
  - `ch32rv monitor --source hid --port ch32rv-hid://…` が「no HID device」で開けない。
    出たら /sys/class/hidraw の対応と ch32rv の出力を [ch32rv] へ。

## フラッシュと容量

- [ ] ANY のボードの flash の大きさ（調査だけ。どうするかは未定）。
  - ANY は型番で最小の値でリンクする。V006 は 9 型番のうち F4U6 だけ 16K で、ほかは 62K。
  - リンクの終わりで「flash の終わり」を決めている所が 3 つある。
    - Update の一時置き場（`ch32rv_flash_size()`）。
    - `getFreeSketchSpace()`。
    - FS の設定（`CH32RV_FLASH_SIZE`）。
  - 最大でリンクするなら、Update の一時置き場が利用者のデータを上書きしうる。`Update.begin()` に使ってよい範囲を渡すなどが要る。
  - `getFlashChipSize()` はもう実機で測っている。
- [ ] 2 階の残り（必要になったら）: キーと値の保存、内蔵フラッシュ上のファイルシステム（大きい系列だけ）、書き込みツールの既定の消去範囲。
  - 上の層は 1 ページの書き直しを V006・X035 で 8 回まで、ほかの 0xFF の系列で 16 回までにする。
    - X035 は 20 回あたり、V006 は 16 回でも化けうる。
    - 0xE339 の系列と M030 は書き直せない。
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
  - USB の未実装で試験の相手に要るもの: デバイスの LS（FS の DCD の低速）、USBSS デバイスのストリーム、LPM（L1）。
- [ ] PC の libusb の試験の残り: ストリーム、サスペンドとリモートウェイクアップ・LPM / U1 / U2（sysfs への書き込みに root が要る）。
  デバイスの試験のスケッチ（usb_ss_iso）にもストリームの命令を足す。
- [ ] junit に controller・相手・ハブを残し、coverage の USB の項目をその軸で分ける。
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
- [ ] 工場の ISP（USB）で書き込みを試す台が常設に無い。どの台の USB を PC に出し、BOOT / NRST をどの線で操るかをユーザーと決める。
- [ ] M030（モーター基板）の板の目視の確認（ユーザー）。11-21 に試験が PA7 に PWM を数秒出した。
  - ソフトから見える範囲では正常（selfapi PASS）。起動の穴（.env の読み忘れ）は塞いだ。
- [ ] Wire の README の上限と保証（設定より速くならない）の記述で足りるか、ユーザーに確かめる。試験はそろった。

## CH32H41x

- [ ] WeAct Logic Analyzer V2 で OEP の H417 ファームを動かす（スロット 2）。
  - oep-client-python と oep-probe-arduino の次のリリースが出たら、tests の oep-client を上げる。
    そのうえで LA V2 で同じ測り（8ch×200 MS/s・16ch×100 MS/s の 6 秒、16ch×200 MS/s の 1 秒）をもう一度する。
  - [oep] は OepH41xLogic をこのコアの `maxTransfer()` に合わせる。SuperSpeed の機器の backlog の既定を大きくするかは [oep] が判断する。
  - oep-probe-arduino に LA V2 の例を置くのは、安定して動いてから（ユーザー）。
  - 起動時の VIO18 は PA5 の DAC2 が基板のレギュレーターの電圧を決め、チップの LDO は切る。入力の前段の回路図が無いので、出力にしない。
- [ ] ch32rv-toolchain の picolibc（1.8.12）の `malloc()` は、ヒープの上端で返した塊を、その上の残りとつなげて伸ばさない
  （`chunk_end()` が空きの印のビットごと足す。picolibc の main では直っている）。次のツールチェーンで、直った版に上げるかパッチを当てる。
  上げたら `ch32rv_heap_max_alloc.c` に「最後の空きの塊 + 残り」を戻す（戻し忘れは `memory` の試験が落ちて分かる）。
- [ ] ch32rv-toolchain から、中身が空の iostream 系のヘッダーを外す（ユーザーの判断待ち。ツールチェーンのリリースが要る）。
  `#include <ArduinoJson.h>` だけのスケッチがビルドできない: `__has_include(<ostream>)` が真なのに `std::ostream` が無い。
  - 外すもの: istream・ostream・iostream・sstream・fstream・iomanip・streambuf・syncstream・strstream・print。
    残りの公開ヘッダーは gnu++17 / 20 / 23 で今までどおり通る（23.1.8-2 の写しで構文検査）。`scripts/build-runtimes.sh` の後で消す。
- [ ] arduino-cli 1.6.0 / 1.6.1 の `upload` が固まることがある（上流の不具合 2 件。既存の報告は見つからず、報告はユーザーの判断待ち。1 の英語の下書きはできている）。
  この機械の `~/.local/bin/arduino-cli` は 1.5.1 に戻してある（ビルド結果は 1.6.1 と同一。1 は起きない、2 は偽の 40 ポートで 8 回中 1 回）。上流で直るまで上げない。
  1. 書き込みの道具を起動する前: serial-discovery 1.5.2 が `add` を START_SYNC の `OK` より先に出し（30 回中 3 回）、それが 6 個以上あると、
     pluggable-discovery-protocol-handler v2.2.2 以降の `jsonDecodeLoop` が `statusMutex` を持ったまま 5 個の枠に送って止まる。
     `StartSync` の失敗の片付けも同じロックを待つので戻らない。1.5.1 までは固まらない（`add` を捨てる）。偽の discovery で毎回再現する。
  2. 書き込みの後: ポートが多いと、`DiscoveryManager.Watch` が `watchersMutex` を持ったまま 10 個の枠に送って止まり、`PortWatcher.Close()` が
     同じロックを待つ（偽の 40 ポートで 1.6.1 は 8 回中 5 回）。
  - 試験の側: pytest-embedded-arduino-cli 1.14.0 から、upload の出力が 300 秒止まるか全体が 1800 秒を超えると止める（道具が起動する前に限り 1 回やり直す）。
- [ ] V203RBT6 用のイメージが入った V407 が、SWIO に答えなくなった原因（未確認）。オプションバイトではない。残る見立ては、SYSPLL を設定せずに SYSCLK を PLL に切り替えたこと。台は BOOT0 + リセットで戻した。
- [ ] H417 同士の SuperSpeed の残り（誤りは 10 万パケットに 1 つほどまで下げた。設定と測定値は ch32rv_usbss.h の `ch32rv_usbss_phy_near()`）:
  - スクランブルありでは、振幅と利得を直しても 0.5 秒に約 900 回 Recovery する。線の誤りとは別の原因で、未解明。
    スクランブルなしで動くので、使う上の支障は無い。
  - デバイスの suspend の試験（usb-peer-power）には、USB 2.0 の口どうしの CH32RV の対向が要る（配線待ち。SS のホストは U3 に入れない）。
- [ ] USBSS のホストの未確認のもの:
  - U1/U2/U3 からの復帰（ホストの LGO が効かない）。
  - SS ハブ越し、ストリーム（UAS）、1 間隔に複数 burst の等時（Mult>0）。
  - USB3 メモリ相手の大きな読み書きと速さ。
  - ERDY にデバイスのアドレスが出ないので、ハブの先の SS の機器が複数だと、どれの ERDY か決まらない。
- [ ] USBSS の等時 IN（Mult>0）で、間隔の 0〜2.4 % がホストの -71（EPROTO）になる。
  - Mult が大きいほど多く、OUT は 0。時間帯で大きく変わる。
  - ハブを通さない口で比べる（配線）。
- [ ] USBSS の IN で、リンクの再送のパケットを 384 B 先から読み直す（ハードの不具合。docs/guide/usb.ja.md に書いた）。
  - WCH から NLP の報告に返事が来たら、追加で知らせる。
  - bMaxBurst 0 で消えるかは未確認（速さは大きく落ちる見込み）。
- [ ] USBHS のドライバの実機確認。PB8 / PB9 が SWD と兼用なので、デバッガを外して確かめる。
- [ ] UHSIF の残り:
  - CH32RVLogicCapture に PC へ流すための深いリング。
  - 速い信号での確かさ。
  - 外部クロック・トリガー・出力・8 / 32 ビット幅。
  - 自動の試験。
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
  - ビルドだけのもの: 第 2 世代 USBHS（V467、X305、V205）、X315 の USBSS。
- [ ] ホストの残り:
  - ハブ越しの低速デバイス（PRE PID の実機確認）。
  - split の CLEAR_TT_BUFFER。
  - 第 1 世代 USBHS の split。
- [ ] ファイルシステムの残り（docs/dev/filesystem.ja.md）:
  - FAT を NOR に載せる摩耗分散の層。
  - littlefs の設定（block_cycles、媒体の大きさ）を変えたときの値。
- [ ] IP の残り（docs/dev/network-stack.ja.md）:
  - V317 の実機。
  - 対象の系列の USB デバイスのドライバで NCM を実機で確かめる。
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

- [ ] ビルドだけで、実機で確かめていない例:
  - WeActCH32X035OledTouch: PD の一覧・固定の要求・PPS の 0.1 V 刻み・断られたときの表示・タッチの閾値を見る。
    要るもの: WeAct X035・SH1106・PPS の充電器・タッチの線。
  - I2COledSH1106TinyGFX・WeActCH32X035OledSH1106TinyGFX: 文字と棒の描画がページで分かれて共存するか。
  - UART を使う USB の例（UsbConsole・UsbBringUpCheck・DescriptorDump）。
  - UsbNcmNetwork（ネットワークの設定に root）、HostHidReports・HostHubDevices。
  - SerialBridge・I2CEeprom・SoftI2CRegisterRead・SpiSharedBus・SoftSpiDevice（部品・配線が要る）。
  - 第 1 弾: UART の操作、PWM の波形、I2C の対向・相手不在・復旧、外部 SPI Flash の ID。
  - 第 2 弾: ボタン、可変抵抗と PWM、USB の再接続時の中立、ゲームパッドの軸を PC の確認画面で。
- [ ] まだ無い例:
  - `PeripheralRoutes`（`setPins()` / `setRoute()` で選べる経路と不正な組み合わせ。配線が要る）。
- [ ] 応用の候補:
  - ETH↔UART 中継、audio 録音、カメラ（DVP）の表示。
- [ ] API と組にする例の候補（EVT・ESP にあって例が無いもの。ドライバや API の採否を先に決める）:
  - ADC のハードの連携: タイマのトリガ、injected、analog watchdog、dual。
  - DAC のタイマ同期・DMA。
  - タイマの同期と相補 PWM・break。
  - UART の RTS / CTS・RS-485・half-duplex。
  - SPI の hardware NSS・half-duplex・CRC。
  - I2C の 10 bit・PEC。
  - I3C、CAN / CAN FD の 2 台。
  - I2S / SAI / DFSDM の録音・再生。
  - SD のファイル操作、Host MSC と Device MSC の所有権の切り替え。
  - 更新とブートローダーの連携（SD_Update・FirmwareMSC）。
  - 外部メモリ（QSPI の memory map・FMC・PSRAM）、LTDC・GPHA の表示。
  - CRC・乱数・hash、PVD・WWDG・ECC。
  - MCO・RAM 実行・cache・IPC / HSEM、UHSIF・SerDes・SWPMI。
  - 比べるときは、`ESP:` は esp32 のライブラリの examples、`EVT(系列):` は `~/dev_wch/CH32系列/EVT/EXAM/` を見る。
- ESP32 の Wi-Fi / BLE / ESP-NOW / Matter などと、EVT の OS 移植・CoreMark・製品デモは、例をそろえるためだけには足さない。

## 製品ボード

- [ ] Seeed Studio XIAO CH32X035（CH32X035G8U6）をボードとして登録する。
  [説明](https://wiki.seeedstudio.com/ja/xiao-ch32x035-getting-started/)、[回路図 V1.00](https://files.seeedstudio.com/wiki/XIAO-CH32X035/downloads/getting-started/XIAO_CH32X035_V1.00_SCH_261202.pdf)
  - **USB PD で 5 V より上を取ると基板が壊れる。先にこれを決める。**
    - CC1（PC14）・CC2（PC15）は石につながっているので、`USBPD.request(9000)` は充電器に通ってしまう。
    - VBUS の先は 5.5 V までの部品（ロードスイッチ GLF72101、TVS TPD1E10B06）。5V 端子も VBUS に直結で、つないだ物にも 9 V 以上がかかる。
    - 案 A: ボードの上限（5 V）を定義に持ち、それを超える `request()` を断る。充電器の一覧と 5 V の電流は読める。
    - 案 B: ボードでは `USBPD.begin()` を断る。
    - ソース（USBPDSource）の扱いも決める。基板に電圧を出す回路は無い。
    - Generic CH32X035 で作ったスケッチは守れない。PD の README と usb の文書に、基板の耐圧を確かめる注意を書く。
  - ピン番号は D0 からの独自の番号（シルク）。
    - D0〜D3 = PA0〜PA3、D4 = PC19（SDA）、D5 = PC18（SCL）、D6 = PB10（TX）、D7 = PB11（RX）、D8〜D10 = PA5〜PA7（SCK・MISO・MOSI）。
    - D11 = PC3、D12 = PB0、D13 = PB3、D14 = PB4、D16 = PB6、D17 = PB7。
    - D15 は説明では PB1、回路図では PB5（石の同じ端子に両方が出ている）。
    - D4 / D5 は SWCLK / SWDIO と同じ端子。I2C を使うとデバッガが使えない。
  - LED = PA4（Low で点灯）、WS2812B = PB8、リセットのボタン = PB12、電池の電圧 = PC0（1/2、PB9 を High にして読む）。水晶は無い。
  - 工場出荷時は TinyUF2 が先頭の 16 KB にあり、スケッチは 0x4000 から。
    - 決めること: TinyUF2 を残して 0x4000 から置く（UF2 で書く道が要る）か、消して 0x0 から置く（BOOT ボタンで工場 ISP に入り ch32rv で書く）か。
  - 実機が要る（PD の確認は 5 V だけ）。

## 系列ごとの残り

[ペリフェラル対応表](docs/reference/peripheral-support.ja.md) の ○ / ◐ の中身と、[未実装の機能](docs/reference/unimplemented.ja.md) も見る。

- [ ] X305 / X315 の Wire（プルアップの配線が要る）と、既定以外の route。
- [ ] X315・M030 で I2C が実際に通信できるか（FREQ を 60 / 48 で頭打ちにしている。ベンチに線が無い）。
- [ ] L103 / M103・V205 の lightSleep() は停止モード 1 で入る。
  - モード 3（LPDS=1）は FLASH_LP を設定しないと戻らない。
  - 使うなら、設定して消費電流を測ってから。
- [ ] X305 の CPU Clock・HSE・USB の実機確認（ベンチに無い）。
- [ ] CH32RVSPISlave をハードの SPI マスターで上限まで測る。
  - V407 は PA5 / PA6 / PA7 がプローブの線に無く SKIP（配線待ち）。
