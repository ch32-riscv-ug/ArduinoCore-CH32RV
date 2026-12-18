# 未実装の機能

まだ無い機能の一覧です。実装済みの機能の範囲は [系列ごとの実装範囲](support-status.ja.md) と
[ペリフェラル対応表(family別)](peripheral-support.ja.md) にあります。

機能は基本すべて作ります。作らないのは特殊なもの（今は BLE だけ）です。実装が無いこと、実機や相手が無いことは、外す理由に
しません。確かめる機材が無いものも先に実装し、試験（sketch と pytest）と配線の案を用意して「配線待ち」にします
（[テスト計画](../../tests/TEST_PLAN.ja.md) の「試験の段階と役割」）。

- **優先**: 1 = Arduino の利用者がよく使う API と、今の実装の穴（系列の抜け、ライブラリの片側だけ）。2 = ほかのペリフェラルと
  機能。3 = 範囲の判断が要るもの。「決定済み: 作らない」はその決定のまま。範囲を広げるもの（RTOS の port、互換層、別
  アーキテクチャなど）は「対象外（今は足さない）」で、要望や必要が出たら個別に見直す。
- **試験**: 自動 = 常駐ベンチか CI で回せる（DUT の自己検査、OEP プローブ、PC・Pico・ESP32・CH32RV どうしの対向）。
  単発 = 計測器や専用の機材を人が用意して測る。単発→自動 = 立ち上げは単発、通ったら自動にする。
- **出発点**: 作るときに見る EVT の例やライブラリ。

## クロック・電源・システム

| 機能 | 系列 | 優先 | 試験 | 要るもの | 出発点 |
|---|---|---|---|---|---|
| HSE の周波数の選択（EVT の前提以外の水晶） | HSE のある全系列 | 2 | 単発→自動 | 別の周波数の水晶の板。自己 | — |
| 実行中のクロック変更 | 全系列 | 決定済み: 作らない（SYS-05） | — | 自己（変更前後で millis・Serial・PWM の selfcheck） | — |
| Standby の RAM 保持・低電圧の形 | V20x、V205、V30x、V407、L103 | 2 | 単発→自動 | プローブ（起床）＋電流計 | EVT PWR/Standby_RAM_Mode・Standby_RAM_LV_Mode・Standby_RAM_Application |
| 停止モード 3（LPDS=1、FLASH_LP） | L103/M103、V205 | 2 | 単発→自動 | 電流計、プローブ | — |
| VDD12 の外部給電・低消費の Stop | H417、X315 | 2 | 単発 | 外部 1.2 V 電源の板（手作業） | EVT PWR/VDD12_ExternPower・VDD12_ExternPowerInStopLP |
| 過電圧保護（OVP）の設定 | M030 | 2 | 単発 | 可変電源（壊す試験に近い。専用チップ） | EVT CH32M030 PWR/PWR_OVP |
| V103 の VTF（割り込みの入口を速くする形が別） | 全系列 | 2 | 自動 | 自己（遅延を SysTick で測る） | EVT INT/Interrupt_VTF, INT/VectorInRAM |
| オプションバイト（読み出し保護・書き込み保護・DATA0/1・START_MODE・STANDYRST/STOPRST・USARTDLEN 等・PORCTR・RST_PIN_SEL・CFGCANM） | 全 12 family | 2 | 自動 | 自己（読み戻し）。保護は解くとフラッシュが消えるので専用チップ | — |
| PMP（メモリ保護） | V20x、V30x、V4x7、L103、X035、H41x | 2 | 自動 | 自己（禁止域に触れて例外） | — |
| フラッシュの ECC の診断 | M030 | 2 | 自動 | 自己 | EVT CH32M030 FLASH/FLASH_ECC |
| BootAsUser（BOOT 域をユーザーに） | V003、V006、X035 | 作らない。増えるのは 1920 バイト（V003 で約 12 %）だけで、工場のブートローダー（USB / UART の ISP、UIAPduino の HID）が消え、書き込みはデバッガだけ、BOOT 域にデータは置けず、V003 では BOOT 域との呼び出しに 1 回約 1 µs かかる。16 KB が苦しいときは V006 などの大きい石を使う | — | — | EVT FLASH/BootAsUser |
| ADC・I2C のクロック範囲（バスを分周できない系列） | X315、H417、M030 | 2 | 自動 | プローブ（I2C の SCL） | — |

## GPIO・割込み

| 機能 | 系列 | 優先 | 試験 | 要るもの | 出発点 |
|---|---|---|---|---|---|
| EXTI のイベントモード（割込みでなく起床イベント） | 全系列 | 2 | 自動 | プローブ | — |
| 既定以外の route の実機（X305/X315 の Wire など） | X305/X315 ほか | 2 | 自動 | プローブ＋プルアップ | — |

## タイマー・PWM

| 機能 | 系列 | 優先 | 試験 | 要るもの | 出発点 |
|---|---|---|---|---|---|
| タイマーの DMA バースト（複数のレジスタへ、DMACFGR） | 全系列 | 2 | 自動 | プローブ | EVT TIM/TIM_DMA |
| ADC をタイマーで捕捉（TIM/ADC_Capture） | M030 | 2 | 自動 | プローブ | EVT CH32M030 TIM/ADC_Capture |
| SLTIM（V006 の小さいタイマー）と ADC トリガ | V006（V00x） | 2 | 自動 | プローブ | EVT CH32V006 TIM/SLTIM_DMA, ADC/SLTIM_Trigger |

## アナログ

| 機能 | 系列 | 優先 | 試験 | 要るもの | 出発点 |
|---|---|---|---|---|---|
| ADC の自動注入・不連続モード | 全系列 | 2 | 自動 | プローブ | libraries/CH32RVAdcStream |
| ADC デュアルの交互トリガ・遅い交互 | V20x、V30x、V4x7、X3x5、H41x | 2 | 自動 | 自己（DAC の 2 本を読む） | — |
| ADC の PGA（入力増幅） | L103、V205、H417 | 2 | 単発 | 外部の電圧源（精度はマニュアル試験） | EVT ADC/ADC_PGA |
| ADC の平均（ADC_AVG）・高速変換 | M030、L103 | 2 | 自動 | プローブ | EVT CH32M030 ADC/ADC_AVG, CH32L103 ADC/ADC_FastConvent |
| X315 の ADC の縦続・走査出力・注入の交互 | X305/X315 | 2 | 自動 | プローブ | EVT CH32X315 ADC/ADC_Cascade・ADC_ScanOut・ADC_InjeAlter |
| 外付け CH448 で 384 チャネル | X305/X315 | 2 | 単発 | CH448 の板 | — |
| ADC の工場校正値（Get_CalibrationValue） | V20x、V30x | 2 | 単発 | 外部の電圧計（マニュアル） | — |
| 外部の温度チャネル | V103、V20x、V30x | 2 | 単発 | 温度センサの板 | EVT ADC/Temperature_External_channel |
| M030 の OPA（モーター段の電流検出。ほかの系列は CH32RVOpamp で実装済み） | M030 | 2 | 自動 | 自己（+ / - を GPIO で駆動、出力を ADC） | libraries/CH32RVOpamp |
| コンパレータの残り（CH32RVComparator で端子・read()・ヒステリシス・H41x の内部基準は実装済み）: ブレーキ・起床・TIM 入力・V205 の DAC、M030 | V007、V205、L103、M030、X035、H41x | 2 | 自動 | プローブ | libraries/CH32RVComparator |
| TouchKey のしきい値・イベント | TouchKey の系列 | 2 | 単発→自動 | 手作業（指）か、プローブで容量を切り替える治具 | — |
| HSADC の残り | H41x | 2 | 自動 | プローブ（常駐ベンチに線が無い、TODO:148） | — |
| DFSDM のクロック断の検出・注入変換・並列入力・DMA | H417 | 2 | 自動 | 単発→自動 | PDM マイクか ΣΔ 変調器、またはプローブが PDM を出す | — |
| M030 の QII・ISP・ISINK・ISOURCE（電流検出・DC-DC 調整） | M030 | 2 | 単発 | モーター基板（M030 は端子を出力にしない約束） | — |

## シリアルバス（UART・I2C・SPI・CAN・I2S など）

| 機能 | 系列 | 優先 | 試験 | 要るもの | 出発点 |
|---|---|---|---|---|---|
| UART のスマートカード | V20x、V205、L103、X035 | 2 | 単発 | スマートカードか、その応答を出す相手 | EVT USART/USART_SmartCard |
| I2C の DMA | 全系列 | 2（任意。転送はバッファの 32 バイトまでなので、ポーリングと割り込みで足りている） | 自動 | プローブ（i2c-target）。wire::test_wire_pec | libraries/Wire/src/TwoWirePec.cpp |
| CH32RVSPISlave の残り（DMA、ハードの NSS、上限クロック、V407。H417 は プローブのマスターで確認） | 全系列 | 2 | 自動 | プローブ（速いマスター） | — |
| SPI の受信だけ（RXONLY） | 全系列 | 2 | 自動 | プローブ | EVT SPI/1Lines_half-duplex |
| CAN の時間トリガ（TTCAN）・CAN 起床 | 上と同じ（起床は L103） | 2 | 単発 | 同上 | EVT CAN/Time-triggered, CAN/CAN_Wakeup |
| CAN FD | L103（C8T6、K8U6） | 2 | 単発 | FD 対応トランシーバー、相手 | — |
| CFGCANM（CAN のオプションバイト） | L103、V205 | 2 | 自動 | 自己 | — |
| SAI の AC'97・同期（2 ブロック連動） | H417 | 2 | 一部実装（I2S ライブラリの経路: 端子が SAI のブロック A / B のものなら SAI。標準モード（Philips・MSB・LSB・PCM）と `I2S_MODE_TDM`（2・4・8 スロット）、出力と入力、FIFO の割り込みで運ぶ。クロックは SAI_CK = SYSCLK / 6、MCLK = SAI_CK / MCKDIV（EVT の式。RM の × 2 では 2 倍になった）。spi::test_sai（SCK の周波数を WireSkein、入力はプローブの PWM）が H417 で通る。FS はベンチの線に無く未判定。SPDIF 出力も 入れた（`I2S_MODE_SPDIF_TX`。SD の 1 本、チャネル状態つき。SAI の parity は DATAR[23:0] だけで計算されるので U を C と同じにする。WireSkein の decode で 16 / 24 bit・parity 全部合うことを確かめた。spi::test_spdif は WireSkein の runlog.spdif のリリース待ちで skip）。AC'97・同期（2 ブロック連動）は未実装） | 自動 | プローブ（取り込み） | — |
| I3C（controller・target、IBI、Hot-Join） | V4x7、H41x | 2 | 自動 | I3C の相手（2 台目の H417 か V407）、プローブで取り込み | ch32-rs/ch32-hal の src/i3c（DMA つき、例 hal_i3c は V467） |
| SWPMI（SWP master） | H417 | 2 | 自動 | SWP のカードか 2 台目 | — |

## USB デバイス

| 機能 | 系列 | 優先 | 試験 | 要るもの | 出発点 |
|---|---|---|---|---|---|
| ソフトウェア USB デバイス（rv003usb） | V003（V00x） | 2 | 自動 | USB 端子の配線（D+/D- を GPIO に）＋PC | — |
| 工場 ISP への入口（enterBootloader） | H41x | 2 | 自動 | PC（ch32rv isp） | — |
| 工場 ISP への入口（BOOT_MODE の無い系列） | V20x、V30x、V103、L103、V205、M030、V4x7 | 2 | 自動 | PC | — |
| USBSS のバルクストリーム（UAS。デバイスもホストも） | H417/H416、X315 | ハードの限界（実験） | — | デバイスが MaxStreams 2 を名乗ると PC の xHCI はストリームを割り当てるが、ストリーム 1 の転送は OUT・IN とも時間切れで、カーネルは「Transfer event for unknown stream ring」。RM 27 章と EVT のヘッダーに Stream ID の欄が無い。ホストの側にも欄が無い（HCD の下書きで確認） | — |
| USBSS の U1/U2/U3 | H417/H416、X315 | 2 | 自動 | PC（Linux の LPM） | — |
| V20x の USBD と USBFS を同時に使う（2 つのデバイス） | V203/V208 | 2 | 自動 | PC の口 2 つ | — |
| V407 の 2 つのデバイス・デバイスとホストの同時 | V407/V467 | 2 | 自動 | PC＋周辺機器 | EVT CH32V407 USBHS/Dual_device・Device_Host |
| USBSS の口の USB 2.0 側（同じコネクタの HS への切り替え） | H417/H416 | 2 | 自動 | PC、SWD を外す部品 | — |
| EspUsbDevice との差（キュー、Info の例、例 30 本ほど） | 全 USB 系列 | 2 | 自動 | PC、ESP32-S3 | — |
| デバイスの suspend / resume・リモートウェイクアップの試験 | 全 USB 系列 | 1（デバイスの側は実装済みで、ビルドだけ） | 自動 | 眠らせるピアのホスト: CH32RVUsbHost の `suspend()` を使う CH32RV どうしの対向（Pico の TinyUSB と EspUsbHost にはホストの suspend が無い） | — |

## USB ホスト

| 機能 | 系列 | 優先 | 試験 | 要るもの | 出発点 |
|---|---|---|---|---|---|
| ハブ越しの LS 機器（PRE PID）の確認 | USBFS のホスト | 2 | 単発 | FS ハブ＋LS の機器 | — |
| USB ホストの UVC のカメラの制御と静止画 | 全ホスト | 2 | 自動 | ESP32-S3 / P4 の UAC・UVC デバイス | — |

## USB PD

| 機能 | 系列 | 優先 | 試験 | 要るもの | 出発点 |
|---|---|---|---|---|---|
| M030 の USBPD1（PA2/PA3） | M030 | 2 | 単発→自動 | PD の相手（2 台目の CH32RV か充電器）。M030 はモーター基板（端子を出力にしない） | — |
| DRP・Power Role / Data Role / VCONN Swap | PD の全系列 | 2 | 自動 | 2 台の CC どうしの配線（TODO:150） | — |
| EPR / AVS、Battery / Variable の要求 | PD の全系列 | 2 | 単発→自動 | EPR の充電器（手作業）、2 台 | — |
| 外付け CH211（I2C の PD） | X035、L103 | 2 | 単発 | CH211 の板 | EVT USBPD/USBPD_CH211 |
| 実装していない PD メッセージ（Not_Supported / Reject で答えるもの） | PD の全系列 | 2 | 自動 | 2 台 | — |
| 実際の電圧の出力（ソースの VBUS の切り替え） | ソース | 2 | 単発 | 電源の切り替えのある板 | — |

## ネットワーク

| 機能 | 系列 | 優先 | 試験 | 要るもの | 出発点 |
|---|---|---|---|---|---|
| 外付け PHY（100M/1G、RMII/RGMII）・ギガビット MAC | V307/V317、H417 | 2 | 単発 | 外付け PHY の板、スイッチ | — |
| V407 の 2 ポート（内蔵 MAC と CH390D） | V407/V467 | 2 | 単発 | CH390D の板 | EVT CH32V407 ETH/DualNetPorts |
| 外付け SPI Ethernet | 全系列 | 2 | 単発 | W5500 などの板 | — |
| V208 の TLS | V208 | 2 | 自動 | スイッチ＋PC | — |
| PTP（IEEE 1588）・MDIX の設定 | V317、V4x7、H417 | 2 | 単発 | PTP の相手 | — |
| IoCHub | H417、V407、V307 | 3（範囲の判断） | — | — | — |
| ETH の IAP（ネットワーク越しの書き換え） | V20x、V307、V407、H417 | 2 | 自動 | PC | EVT ETH/ETH_IAP |
| V307 のリビジョン 0x20 の回避、V208 の USB と Ethernet の同時 | V307、V208 | 2 | 単発 | スイッチ | — |
| BLE・無線（V208 の BLE、BLE Mesh、LWNS） | V208 | 除外 | — | （除外） | 見直すときは ch32-rs/wchble の `rf::family::ch32v208`（WCH の .a を使わない無線の実装）が出発点 |

## ストレージ・メモリ

| 機能 | 系列 | 優先 | 試験 | 要るもの | 出発点 |
|---|---|---|---|---|---|
| SDMMC（eMMC、HS200/HS400、SDIO slave） | H417 | 2 | 単発 | eMMC の板 | — |
| FSMC / FMC（SRAM、NOR、NAND、LCD、SDRAM） | V205、V30x、V4x7、H417 | 2 | 単発 | 外部メモリの板 | — |
| PSRAM（チップ内 4〜8 MB） | V467 | 2 | 単発→自動 | V467 の石（自己） | — |
| キーと値の保存（Preferences 相当）・EEPROM.h | 全系列 | 決定済み: 作らない（SYS-01、推奨は外部の SD・I2C の EEPROM） | — | 自己 | — |
| 内蔵 Flash 上のファイルシステム（littlefs）、FAT を NOR に、SPIFFS | 全系列（大きい系列） | 決定済み: 作らない（STO-04） | — | 自己（電源断の試験は uhubctl） | — |
| eMMC のブロックデバイス（FS の下） | H417、ホスト | 2 | 単発→自動 | eMMC の板、Pico の MSC | — |

## 特殊な周辺

| 機能 | 系列 | 優先 | 試験 | 要るもの | 出発点 |
|---|---|---|---|---|---|
| DMA の公開 API の残り（周辺への転送、ダブルバッファ） | 全系列 | 2 | 自動 | 自己 | — |
| DVP（カメラ入力） | V30x（100 ピン）、V4x7、H417 | 2 | 単発→自動 | カメラ、またはプローブが PCLK・データを出す | — |
| GPHA の割り込み・ウォーターマーク、待たない呼び出し | H417 | 2 | 自動 | 自己（メモリ間） | libraries/CH32RVGpha |
| SerDes（1.5 Gbps） | H417 | 2 | 自動 | 2 台目の H417 と差動の線 | — |
| UHSIF の残り（スレーブのモード、出力、外部クロック、24 bit、制御線の出力） | H41x | 2 | 単発→自動 | 外のマスター（FPGA）か 2 台目、プローブ | — |
| CH32RVLogicCapture の残り（深いリング、外部クロック、8/32 bit、出力） | 全系列 | 2 | 自動 | プローブ | — |
| LVDS | V205 | 2 | 単発 | 未定（用途の確認から） | — |
| ベクトル拡張（RVV 1.0、Zve64x） | V407/V467 | 2 | 自動 | 自己 | — |
| 高耐圧の電源とゲートドライバ | M030（ハーフブリッジ 4 組）、M007（3 相） | 2 | 単発 | モーター基板（壊す恐れ。専用チップで、事前に聞く） | — |
| モーター制御（FOC、SVPWM）・IQmath | L103、M030、V006、V20x | 3（範囲の判断） | 単発 | モーター | — |
| 小型 LCD の GUI（WUI）、音声認識、JPEG のデコード | L103、V205、V20x、V006、V307、V407、H417 | 3（範囲の判断） | 単発 | LCD、マイク | EVT APPLICATION/JPEG_decode_LTDC |

## マルチコア

| 機能 | 系列 | 優先 | 試験 | 要るもの | 出発点 |
|---|---|---|---|---|---|
| CPU Core = V3F のときに V5F を 2 つ目のコアにする（V3F が主の形の `setup1()` / `loop1()`・`startV5F()`。今は V5F が眠ったままで IPC は false） | H41x | 2（案） | 自動 | 自己（selfapi の cores を CPU Core = V3F でも 2 コアで） | ch32rv_multicore.h |
| V3F を外から止める・起動し直す（arduino-pico の `restartCore1()` / `idleOtherCore()` に当たるもの） | H41x | 2（案） | 自動 | 自己（止めて、もう一度 `startV3F()` が通ること） | — |
| V5F で休止・restart・WDT・フラッシュ、DFU の BOOT 域からの V5F | H41x | 2 | 自動 | 自己＋PC（DFU） | — |
| H41x の休止で V5F・V3F を分けて止める | H41x | 2 | 単発 | 電流計 | — |

## ソフトウェアのライブラリ・範囲

| 機能 | 系列 | 優先 | 試験 | 要るもの | 出発点 |
|---|---|---|---|---|---|
| RTOS の port（FreeRTOS、RT-Thread、HarmonyOS、TencentOS） | 9 family（EVT のある系列） | 対象外（今は足さない。要望や必要が出たら個別に見直す） | 自動 | 自己 | — |
| WCH EVT / SPL 互換 API | 全系列 | 対象外（今は足さない。要望や必要が出たら個別に見直す） | 自動 | 自己（EVT の例をビルド） | — |
| ベンダ IDE とのバイナリ互換 | 全系列 | 対象外（今は足さない。要望や必要が出たら個別に見直す） | 単発 | MounRiver のプロジェクト | — |
| センサ・表示器・ファイルシステム等の汎用ドライバの同梱 | — | 対象外（今は足さない。要望や必要が出たら個別に見直す） | 単発 | 部品ごと | — |
| Arm 系の CH32F | CH32F | 対象外（今は足さない。要望や必要が出たら個別に見直す） | 単発 | CH32F の石 | — |
| 無線 SoC（CH32V208W の無線、CH58x、CH59x） | — | 対象外（今は足さない。要望や必要が出たら個別に見直す） | 単発 | （除外の可能性） | — |
| software 実装の方針（hardware を隠す・割込みを長く止めるものは入れない） | — | 3（範囲の判断） | — | — | — |

## 道具・書き込み・デバッグ

| 機能 | 系列 | 優先 | 試験 | 要るもの | 出発点 |
|---|---|---|---|---|---|
| 工場 UART ISP での書き込み | 全系列 | 2 | 単発 | USB-UART 変換、BOOT の端子（手作業） | — |
| 独自 bootloader（UF2 / UART） | 全系列 | 2 | 自動 | PC | — |
| user flash に置く自前の DFU bootloader（BOOT0 だけの系列向け） | V20x、V30x、V103、L103、V205、M030、V4x7 | 2 | 自動 | PC | — |
| 書き込み経路の未確認（参考。実装はある） | V002/V004/V005/V007/M007/V208/V303/V305/V317/M103/X033/X305/V467/H415/H416 | 2 | 単発 | 各石 | — |

計 100 行（BLE の除外を含む）。
