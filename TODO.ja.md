# TODO

まだしていないことだけを書きます。終わったものは消し、決まったことは ADR・各文書・CHANGELOG へ移します。
機能の一覧は [未実装の機能](docs/reference/unimplemented.ja.md)、コアの範囲は [プロジェクトの対象](docs/dev/project-scope.ja.md)。

作業の進め方とリリース前の確認は [開発ワークフロー](docs/dev/development-workflow.ja.md)。

## 進める順番

- [ ] 0. **リリースを止めている: 遠隔更新の入れ替えの方式**（HTTPUpdate と `ch32rv-ota` の定義はコアに残す。直すまでリリースしない）
  - 欠陥: 入れ替えの約 1 秒に電源が切れると起動不能。動かないスケッチを入れたら戻せない。次の更新が入らなくなる大きさ（flash の半分超）をビルドも転送も止めない。
    入れ替わったかを確かめる手段が無い。USB の DFU / UF2 は板が手元にあるので許容できたが、遠隔では戻す手段が無い。
  - 要件: 電源断に耐える、動かなければ戻せる（または戻せないと明示）、上限をビルド時に分かるようにする、別の石を断る。
  - 候補を全部試作して同じ物差しで測る（全スケッチへの負担・上限・書き込み経路への影響・入れ替えの時間）:
    今の方式に再開を足す／小さいローダーがコピーする／ローダーで 2 面を入れ替える（戻せる）。
  - 対象の石（ネットワークを持つ）: V203RB、V208（CBU6 以外）、V307 / V317、V407 / V467、H415〜H417。V00x・V103・L103・M030 などは対象外。USB の NCM だけの系列は板が手元なので遠隔の要件から外す方向。
    - zero-wait の先の flash: V203RB 352 KB、V307 / V317 224 KB、V407 / V467（KEU6 以外）480 KB。V208 もデータシートでは 480K − zero-wait だが、コアは `flash_far_size=0`（台が無く未確認。直す）。
      V407 KEU6 は無し。H417 はリンクの FLASH が 960 KB（`_ch32rv_flash_length`）。
    - 測定（64 KB、単位ごと）: V307（単位 256 B）消去 4.36 s、消去 + 書き込み 4.75 s、zero-wait 内と先で同じ。読み出しは先が 3.5 倍遅い。
      V407（単位 4 KB）消去 8〜14 ms、消去 + 書き込み 0.22〜0.23 s、読み出しは先が 3.7 倍遅い。`ch32rv_flash_chip_size()` は V307 480 KB、V407 992 KB。
  - 巻き戻しは「スケッチが呼んだときだけ」（何もしなければ入れ替えたまま）の方向。古いイメージを後ろに保全してから前を書き換える形が要る。
  - 試作（V307、作業用の写しだけ。コアは未変更）: 先頭 2 KB のローダー（約 1.5 KB）、スケッチは 0x800 から、受け取り場所と退避場所は zero-wait の先に 112 KB ずつ、記録 3 つ（入れ替えの指示・今のイメージ・退避）。
    スケッチは指示を書いて再起動するだけで、コピーはローダーがする（中身が同じページは飛ばすので、やり直しは続きから）。
    - 時間（109 KB、全ページが違う）: 受信 8.1〜9.5 s、入れ替え 7.2 s、退避つき 15.2 s。256 B の消去 17 ms が支配的。受信中の消去で道具の再送が 15〜31 回、送信失敗（exit 40）が数回に 1 回。
    - 電源断（ハブの口で切る、入れ替えの 0.5〜13.7 s、1〜2 回）: 19 回の更新すべて新しいスケッチで戻った。
    - プローブのリセットで切ると 14 回中 3 回止まった（flash は正しく、接続か電源の入れ直しで入れ替えを終える）。止まった回は reset が target-no-response（exit 20）。消去中の石への LinkE の接続が原因と推定（未確定。[ch32rv] に伝える）。
    - 確認待ち: 入れ替え後の最初の起動で「起動した」と記録し、確認の前にもう一度起動したら退避から戻す。既定はスケッチの開始時に確認、宣言したスケッチは自分で確認。
      確かめた: 既定の確認、未確認で電源を入れ直すと戻る、確認後は残る、起動直後にハングするイメージが戻る、動作中にハングして入れ直すと戻る。巻き戻しは約 9 s。
    - 起動のたびの CRC: 109 KB で 1.03 s（ビットごとの計算、HSI 8 MHz）。HELLO に長さ・CRC・状態・退避の有無を記録から足すと +112 バイト。
    - V407（消去 4 KB、ローダーの枠 4 KB、スケッチは 0x1000 から、受け取り場所と退避場所は 240 KB ずつ、226 KB のイメージ）: 受信 1.1 s、退避つきの入れ替えは起動を含めて 9〜10 s（うち起動 3.9 s）、
      巻き戻しは起動を含めて 7.2 s。既定の確認・未確認でリセットすると戻る・確認後は残る・起動直後にハングするイメージが戻る、を確かめた（リセットは OEP から）。
      時間の多くはローダーの CRC（ビットごと、226 KB で約 2 s を 3 回）。表引きにすれば縮む。
    - 板の返事に足す候補: スケッチの開始位置・上限（リンク先の違うイメージを送る前に止める）、退避できるか、今のイメージの長さ・CRC・状態。ELF の `.ch32rv.info` にも開始位置と上限の行。
    - 3 分割（退避あり）の上限: V203RB 128 KB のまま、V307 112 KB、V407 240 KB、V407 KEU6 約 160 KB、H41x 約 320 KB。退避なし（2 分割）なら約 2 倍で、巻き戻しと確認待ちは使えない。
    - V407 の入れ替え中の中断（226 KB、退避つき）: プローブからのリセット 1〜2 回で 15 回中 15 回、電源断（P4 プローブのハブの口を切る。板の電源はそこから）1〜2 回で 12 回中 12 回、新しいスケッチで戻った。
    - 試作 4（V407）: ローダーをスケッチと一緒にリンクする形。
      - ローダーは消去の大きさごとの .bin（表引きの CRC で 1.6 KB、枠は 4 KB）。コアの .S が `.incbin` で取り込み、0x18 に石の名前、0x20 に配置の表（スケッチの開始・記録 3 つ・受け取り・退避・1 面の大きさ）をリンク時に埋める。
        ローダーもスケッチも配置はこの表から読む。枠を 4 KB にすると ELF の先頭の LOAD がローダーに重なる問題も出ない（V307 の 2 KB で出ていた）。
      - ELF も .bin もローダーつきの 1 本。プローブで書けばローダーごと入り、ネットワークの更新では受け側が先頭 4 KB を捨てる（配置の表が今のものと違えば断る）。`ota flash` に ELF をそのまま渡せて、道具の変更は要らない。
      - 板の返事: 開始位置・1 面の上限・動いているスケッチの長さと CRC（最初の HELLO で計算して覚える）・状態・退避の有無で、返事は 59 バイト。0.66.0 の `ota flash` はそのまま読める。
        プローブで書いたものと OTA で入れたものは同じスケッチでも CRC が違った（ELF の区間のすき間の埋め方の違いと推定、未確認）。道具が CRC で照合するなら、ここをそろえる。
      - 未確定のまま 2 回目の起動で巻き戻す前に、ローダーが記録の CRC と今の中身を比べる。違えば（プローブや USB で書き直された）巻き戻さず記録を消す。
        確かめた: 未確定 → プローブで書く → リセット 2 回でそのまま、未確定 → リセットで前のものに戻る、確定 → リセットで残る → スケッチから巻き戻しを頼むと戻る。
      - 時間（226 KB、退避つき）: 送信 1.1 s、戻るまで 6.2〜6.9 s（ビットごとの CRC では 9〜10 s）。巻き戻しは 5.1 s。
      - 退避なし（`keep` 0）: 戻るまで 5.0〜5.1 s。退避の分は約 1.2 s。退避が無いとき、巻き戻しの依頼は何もせず同じスケッチで戻る。
    - 試作 5（V407・H417）: ローダーの flash の操作をコアの `internal/ch32rv_flash_ops.h` から取り、1 本のソースを系列ごとの定義でビルドする。本体は起動時に RAM へ写して走る。V407 1.7 KB、H417 1.8 KB。
      - V407: 試作 4 と同じ結果（更新、未確定 → リセットで戻る、確定 → 残る、巻き戻しの依頼）。
      - H417（ローダーの枠 8 KB、スケッチは 0x2000 から、3 面は 304 KB ずつ、記録は末尾の 8 KB × 3、257 KB で全ページが違うイメージ、Update ライブラリに USB CDC で渡す）:
        受信 0.9 s、退避つきの更新は USB に戻るまで 9.6〜10.8 s、未確定 → スケッチからの再起動で前のものに戻る 9.2 s、確定 → 再起動で残る、巻き戻しの依頼 7.2 s。USB だけで操作した 9 回は全部通った。
      - H417 で分かったこと
        - リセット直後（HCLK が SYSCLK の ÷1）は、ページ書き込みの途中の語の書き込みが終わらずバスが止まる（デバッグも応答しなくなる）。消去は通る。コアと同じ FPRE（÷4）を先に入れると通る。RM 46.5.6 に条件の記述は無い。
        - プローブ（OEP）から書いた直後・リセットした直後の起動でローダーが flash を書くと、同じ形で止まった（3 回中 3 回）。USB だけなら止まらない。走っている V3F にデバッガーが触る既知の件と同じ原因とみている（未確認）。`--connect-under-reset` で書き直せば戻る。
        - DFU ランタイムと UF2 は H41x ではその場に直接書くので、ローダーつきのイメージの先頭がスケッチの場所に入って起動しなくなった。この 2 つの経路に「先頭を捨てる」が要る。
        - 消去後の値は 0xE339E339。`done_ok()` が消去の開始直後にビジーを見逃したらしい測定が 1 回あった（消去 101 tick で戻った。結果は合っていた）。未確認。
    - 残り: 受信の安定（V307、先に消す）、V307・V203 での試作 5、H417 の電源断、H41x の DFU・UF2 の経路、確定をコアの起動に入れる形、メニューの形、ELF の区間のすき間の埋め方。
  - コアの受け側は UDP 方式だけの方向（espota 互換は重く、石の照合が効かない。未決定）。方式が決まるまで OTA の受け側は入れない。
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
- [ ] V407・X315 にも zero-wait の外がある（V407 は 512K から、X315 は 192K から）。
  - `CH32RV_FLASH_FAR_SIZE` は今は V203・V30x だけ。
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
- [ ] HTTPUpdate の自動試験が無い（V307 の実機で手で確かめた: 404、304、大きすぎ、壊れたイメージ、更新、chunked）。case `eth-http` の並びに足す。
- [ ] ネットワーク越しの書き込み（OTA）。受け側は試作（コアには未導入）、書き込み側は [ch32rv] に依頼済み（UDP 方式・espota 互換・UDP でのボード探し）。
  - 方針: 標準は軽い UDP 方式（V307 で +3.3 KB、パスワードありで +5.0 KB、mDNS なし）、既存の道具を使う人向けに espota 互換（+11.4 KB、mDNS で +12.2 KB）。
    PC から TCP でつなぐ方式は外す。V407 で UDP 方式の 13 ケースを確かめた（1 割の欠落、パスワード違い、壊れたイメージ、要求の重複）。
  - [ch32rv] の書き込み側（0.66.0）: V307 で espota（66 KB が約 7 秒）と UDP 方式（45 KB が 3.4〜8.0 秒、24 回）を確かめた。V407 では UDP 方式だけ。
  - 残り: ライブラリの名前と API（案と測定を出して合意を取ってから入れる）、文書、試験。
  - `platform.txt` の定義は入れた（ch32rv 0.66.0）: `upload.tool.ch32rv-ota`、ELF と `--chip {build.ch32rv_chip}`、パスワードは `upload.field.password`（secret）を
    `"--password={upload.field.password}"` の形で渡す（`--password "{...}"` だと、欄が空のとき arduino-cli が引数を落として失敗する）。
    同梱の 0.66.0 と arduino-cli 1.5.1 で V407 に書けることを確かめた（正しいパスワード、違うと 15、別の石の ELF は 23）。モニターの定義 2 行（`pluggable_monitor.pattern.ch32rv-ota` と `.ch32rv-iap`）は、[ch32rv] の次のリリース（b5a69fd 以降）を同梱するときに足す。0.66.0 はこの 2 つを exit 2 で断る。LA V2 の実機では試さない。
  - 方式の残り 3 点の実験（V407・V307、ch32rv 0.66.0、未決定）:
    - 書き込み後の確認: 今の道具は板の END の OK で 0 を返し、新しいスケッチで戻ったかは見ない。HELLO の末尾に走っているイメージの長さと CRC-32（`_ch32rv_image_end - _ch32rv_flash_origin`、
      初回に計算）を足すと +128 バイト、長さだけなら +48 バイト（同じ長さの A/B は見分けられない）。0.66.0 は末尾を無視して読める（実機で確認）。A/B を 6 回入れ替え、道具の終了から 4.4〜6.9 秒で新しい値が返った。
      答えが無いとき（新しいスケッチに OTA が無い・起動しない）は失敗と決められない。
    - IDE のボード名: `boards.txt` に `<id>.upload_port.0.series=<系列>` を足すと、`ch32rv-ota://` の口が「Generic CH32V407」と出る（コア側だけ、受け側 0 バイト）。HELLO にボード名を足すと +16〜32 バイト（道具が property に出す必要あり）。
    - espota 互換: arduino-cli 内蔵の mDNS が `network` の口として出す（TXT の `board` で `upload_port.0.board` の照合も効く）。`upload.tool.network` に
      `ota flash … --device "espota://{upload.port.address}:{upload.port.properties.port}"` を当てて V307 に書けた（違うパスワードは 15）。espota は石を知らせないので道具は `chip-unchecked` の警告だけ。
      別の石・ESP32 の口を選んだときの歯止めが無い（`{upload.port.properties.board}` は recipe に渡せる。照合するなら道具の引数が要る）。別の石のイメージを実際に送る試験はしていない。
  - 別の石のイメージを断る: ELF の読み込まれない節 `.ch32rv.info` と、イメージの 0x18 の名前（`.bin` にも残る 8 文字）を置いた。照合は書き込み側（ch32rv）だけ。
    受け側（Update）は確かめない: 全 Update 利用者に +144〜168 バイト、ほかの道具のイメージを通す許可の手段も要るため。ch32rv 以外で送るときは守れない。
  - V203 / V208 は乱数の回路が無い: パスワードの nonce の作り方を決める。
- [ ] 別の石のイメージが起動時にオプションバイトを書き換える。V203RBT6 用のイメージが V407 に入ったとき、USER が 0xbf から 0x3f になった（bit7 は V407 では Reserved で既定 1）。
  起動時の分割の確認の側で防げるかを調べる。V407 の台は BOOT0 + リセットで戻り、USER も 0xbf に戻した。USER が 0x3f でも SWIO はつながるので、
  SWIO が答えなくなった原因はオプションバイトではない（SYSPLL を設定せずに SYSCLK を PLL に切り替えた、が残る見立て。未確認）。
- [ ] これまでの最小の空きヒープ（ESP32 の `getMinFreeHeap()`）。公開の API なので、測って合意を取ってから。
  - 候補: sbrk の最高点から求める（malloc に手を入れない。free した塊を数えないので控えめな値）、malloc / free のたびに数える。flash・RAM・時間を比べる。
- [ ] NetworkClient の受信バッファ: 接続ごとに TCP_WND（V307 / V317 の 128 KB で約 5.8 KB）を、最初の受信で確保する。
  8 接続で約 47 KB になり、128 KB の V307 では NetworkServer で多くの接続を持てない（[TinyMQ] は raw API に切り替えている）。
  - [TinyMQ] の測定（V307、192k_128k、空き約 59 KB のスケッチ）: 1 接続につき約 5.6 KB 減り、10 接続まで。11 本目からは受信バッファが取れない。
  - 候補（pbuf のまま持つ、大きさを選べるようにする、使う分だけ確保する）を RAM・速さ・受信の pbuf の枯渇で測ってから決める。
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
- [ ] usb-media（SS のオーディオ）: 準備が遅れた瞬間の競合が残る（loop に 150 µs の待ちを入れると増える）。
  直すには 2 段の予約（Core の transfer と全 DCD）が要る。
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
  - V307 のチップのリビジョン 0x20 の回避策。
  - 対象の系列の USB デバイスのドライバで NCM を実機で確かめる。
- [ ] V307 の eth の試験のスケッチの HTTPS は、224k_96k でも 192k_128k でもメモリーが足りない。
  - 収めるなら `MBEDTLS_SSL_IN_CONTENT_LEN` の縮小と max_fragment_length。
  - 深いスタックを使うライブラリが出たら、TLS と同じ `ch32rv_heap_stack_margin` を使う。

## デバッグの出力

- [ ] Arduino IDE 2 で Monitor Source が効かない（上流 arduino/arduino-ide#2988）。
  - 回避は docs/guide/debug-output.ja.md に書いてある。上流が直したら外す。

## PIOC

- [ ] 実際の DS18B20 で PiocOneWire を確かめる（部品が要る）。
- [ ] 実用的なサンプルを増やす。
  - README の「使い道と限界」に沿って、向いた用途を選ぶ。
  - EVT のコードは持ち込まず、自前で書き起こす。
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

## 系列ごとの残り

[ペリフェラル対応表](docs/reference/peripheral-support.ja.md) の ○ / ◐ の中身と、[未実装の機能](docs/reference/unimplemented.ja.md) も見る。

- [ ] X305 / X315 の Wire（プルアップの配線が要る）と、既定以外の route。
- [ ] X315・M030 で I2C が実際に通信できるか（FREQ を 60 / 48 で頭打ちにしている。ベンチに線が無い）。
- [ ] L103 の ADC の `analogRead()` と `analogReadCalibrated()` の値を実機で見る。
- [ ] L103 / M103・V205 の lightSleep() は停止モード 1 で入る。
  - モード 3（LPDS=1）は FLASH_LP を設定しないと戻らない。
  - 使うなら、設定して消費電流を測ってから。
- [ ] X305 の CPU Clock・HSE・USB の実機確認（ベンチに無い）。
- [ ] PWM の remap 先と CHxN、TIM8〜10 の PWM（ビルドだけ。`--case logic` の `logic_pin` で確かめられる）。
- [ ] CH32RVSPISlave をハードの SPI マスターで上限まで測る。
  - V407 は PA5 / PA6 / PA7 がプローブの線に無く SKIP（配線待ち）。
