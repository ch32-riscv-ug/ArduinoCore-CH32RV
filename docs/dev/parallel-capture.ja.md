# パラレル入力の候補

[English](parallel-capture.md)

多くの GPIO を一度に、決まった間隔で取り込む（ロジックアナライザーのような）用途に使える周辺の比較です。
CH32RVLogicCapture と CH32RVUhsif の作りを選んだ根拠で、別の方式を足すときの出発点です。
「推定」と書いた値は文書の数値から計算したもので、測っていません。速さは各系列の最大のクロックでの値です。

## 1. 候補

### H417

| 候補 | 幅 | 外部クロック | 内部クロック | 連続 | 上限(文書・推定) | 弱いところ |
|---|---|---|---|---|---|---|
| UHSIF | 8/16/24/32 bit | slave で 125 MHz 以下 | master で SYSCLK を分周(例 100 MHz) | 4 ライン × 8 バッファの輪番 | 公称 500 MB/s | レジスタは公開されていない(EVT は閉じたライブラリ `libUHSIF.a`)。実測で解いたレジスタで、16 bit・内部クロックなら SRAM へ 400 MHz まで抜けずに取り込める(CH32RVUhsif、[CH32H417 の UHSIF の解析](h417-uhsif.ja.md))。ピンは全部 VIO18 |
| DVP | 8/10/12 bit | PCLK 150 MHz(DS)/ 96 MHz(RM 本文、食い違う) | TIM の PWM を PCLK に配線すれば | 専用 DMA が BUF0/BUF1 を交互に | 推定 12 bit で 50 MS/s 以上 | HSYNC/VSYNC の扱いと行の継ぎ目が文書にない。FIFO は 4 B |
| FMC の読み出し | 8/16/32 bit | NWAIT で待たせるだけ | 非同期の読み出しサイクル | DMA のメモリ間転送だけ(循環できない) | 推定 16 bit で 20〜33 MS/s | 間隔が揺れる。外付けの回路が要ることがある |
| QSPI の dual-flash 読み出し | 8 bit(2 個で 16 bit) | できない(SCK は出力) | SCK = HCLK/(N+1)、75 MHz 以下(DS) | 長さ無制限で読み続けられる | 推定 8 bit で 50 MS/s | FIFO が満杯だと SCK が止まり、時間軸に穴が開く(検出できない) |
| TIM + DMA で GPIO(CH32RVLogicCapture) | 16 bit | ETR、CHx の捕捉イベントで | TIM6 | 続けられる | 実測 1 本で 12.5 MS/s、2 本で 20 MS/s | — |
| V5F の読み取り | 16/32 bit | — | コアのクロック | 続けられる | 実測 20 / 25 MS/s([CH32H417 のデュアルコア(実測)](h417-multicore.ja.md)) | USB の DMA に押されて揺れる |
| SPI ×4 の slave 受信 | 1 bit/個 | 75 MHz 以下(DS) | TIM の出力を SCK に配線 | DMA の循環 / ダブルバッファ | 1 本あたり推定 4.7M 半語/s | 4 本の語の境目がそろわない |

パラレル入力に使えないもの: SDMMC/SDIO(SD の枠組みが前提)、ETH(フレームが前提)、DFSDM(並列入力の元は CPU か DMA の書き込み)、PIOC(ピン 2 本)。

### ほかの系列

| 候補 | 系列 | 幅 | クロック | 上限(文書・推定) | 弱いところ |
|---|---|---|---|---|---|
| DVP | V407/V467(KEU6 以外)、V307VC/V317VC(100 ピン) | 8/10/12 bit | 外部 PCLK(V407 150 MHz、V30x 96 MHz) | 短い時間なら 8 bit で 100 MS/s 前後もありうる(バスは未確認)。流し続けるなら USBHS で約 40 MB/s | USART1(PA9/10)、SDIO と同じピン。ピンは 4 ポートに散らばる |
| TIM + DMA で GPIO | X315/X305 | 24 bit | 内部(TIM)、外部(ETR/TIx) | 313 MHz ÷ 8 ≒ 39 MS/s(推定)。DMA のダブルバッファあり、USBSS あり | 転送のクロック数を測っていない |
| TIM + DMA で GPIO | 全系列 | 8 bit(V003/V00x)、24 bit(X035)、ほかは 16 bit | 内部(TIM の update)、外部(ETR は TIMxCLK/4 以下) | HCLK ÷ 8: V30x で約 18 MS/s、V205 で 24、V407 で 25、V003 で 6(推定) | EVT に DMA で GPIO を読む例はない |
| QSPI の dual-flash 読み出し | V205、V203CCT6 | 8 bit | 内部 SCK(HCLK 直結まで) | 未確認 | H417 と同じ(FIFO が満杯だと SCK が止まる) |
| FSMC の読み出し | V303VC、V307VC、V205VCT6、V407/V467 VET6 | 16 bit | 内部(NOE)、NWAIT | 144 MHz で約 20 MS/s(推定) | 100 ピンだけ、アドレスとデータの多重化だけ。外付けのラッチか FIFO が要る |
| タイマーの捕捉でエッジの時刻とレベルを記録 | V003、V00x、X035、V205、L103、X315、M030(CAPLVL)。M030 は両エッジの捕捉 | 4 チャネル | 内部 | エッジの数しだい | 変化の少ない信号向き。V103、V20x、V30x、V407 には CAPLVL がない |
| SDIO の 8 bit 受信、PIOC | — | — | — | — | パラレル入力には向かない |

## 2. 分からないことと食い違い

- DVP: H417 の PCLK の上限が、DS（150 MHz）と RM 本文（96 MHz）で食い違う。行の継ぎ目と、HSYNC が要らない形（JPEG モード）の
  振る舞いが書かれていない。
- 専用の DMA（DVP、UHSIF、SerDes、SDMMC）が SRAM へ書く速さと、バンクの取り合いが書かれていない。USB と DMA の取り合いは H417 で
  測った（[CH32H417 の GPIO 連続取り込み(SRAM のバンクと DMA の限界)](h417-capture.ja.md)、[CH32H417 のデュアルコア(実測)](h417-multicore.ja.md)）。
- H417 以外で、DMA が GPIO を 1 回読むのにかかるクロック数は測っていない。上の MS/s は、H417 の 8 HCLK を当てはめた推定。
- H417 の速い端子の多くは VIO18 にある。CH32RVLogicCapture が使う PE7〜15 は、UHSIF、FMC、QSPI、SDIO の端子と重なる。
- DS の表は、pdftotext で読むと列がずれることがある。DVP、FSMC のパッケージごとの有無は、PDF の表で確かめ直す。
