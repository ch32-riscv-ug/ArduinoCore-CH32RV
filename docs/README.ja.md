# ドキュメント

[English](README.md)

使う人向けの文書は [1](#1-使い始める)〜[3](#3-引いて使う)、コアを直す人向けの文書は [4](#4-開発者向け) と [5](#5-判断の記録) です。
同梱ライブラリの関数と例は、それぞれのライブラリの README にあります（[同梱ライブラリ](reference/libraries.ja.md) から行けます）。

| 置き場所 | 読む人 | 中身 |
|---|---|---|
| guide/ | スケッチを書く人 | 使い方 |
| reference/ | スケッチを書く人 | 引いて使う一覧（ライブラリ・系列・周辺・注意点・API） |
| dev/ | コアを直す人 | 作り、規則、手順、測った値 |
| adr/ | コアを直す人 | 今の設計を決めた理由 |

## 1. 使い始める

初めての人は、上から順に読んでください。

| 文書 | 内容 |
|---|---|
| [はじめかた](guide/getting-started.ja.md) | 用意するもの、インストール、配線、LED の点滅、`Serial` の出力まで |
| [端子と周辺の基本](guide/pins-and-peripherals.ja.md) | 端子の名前、デジタルとアナログ、PWM、`Serial`・I2C・SPI の端子 |
| [スケッチの組み立て方](guide/sketch-guide.ja.md) | 割り込みは合図だけ、待たない書き方、割り込み禁止、callback と `deliverEvents()` |
| [例の案内](guide/examples.ja.md) | 目的別の例と、試す順番 |
| [困ったとき](guide/troubleshooting.ja.md) | 書き込めない、動かない、出力が見えないときに確かめること |

必要になったら読むもの:

| 文書 | 内容 |
|---|---|
| [石の選び方](guide/choosing-a-chip.ja.md) | 作るものから系列を選ぶ。クロック・flash・RAM・電源の一覧、型番の読み方 |
| [ほかの環境から移るとき](guide/moving-from-other-cores.ja.md) | AVR、ESP32、ほかの CH32 のコア、WCH の EVT との違い |
| [ボードメニュー](guide/board-menus.ja.md) | ツール メニューの項目の意味と選び方 |
| [書き込み経路](guide/upload-routes.ja.md) | プローブ、USB、ブートローダーでの書き込みと、デバッグ線の端子 |

## 2. 機能ごとの使い方

**つなぐ・残す**

| 文書 | 内容 |
|---|---|
| [USB の使い方（デバイス・ホスト・PD）](guide/usb.ja.md) | USB の機器になる、USB の機器をつなぐ、USB PD で電圧を頼む |
| [ネットワークの使い方](guide/networking.ja.md) | Ethernet と USB のネットワーク、Web サーバー、HTTPS、ネットワークからの更新 |
| [データを残す](guide/storage.ja.md) | Preferences、SD カード、内蔵フラッシュの使い分け |
| [フラッシュへの保存](guide/flash-store.ja.md) | 内蔵フラッシュを型で確保して読み書きする（上級者向け） |
| [休止と時刻](guide/low-power-and-time.ja.md) | 電池で動かす、決まった時刻に起きる、時計を合わせる |
| [CH32H41x の 2 つのコアを使う](guide/dual-core.ja.md) | `setup1()` / `loop1()`、データの受け渡し、守ること |

**調べる**

| 文書 | 内容 |
|---|---|
| [デバッグ出力](guide/debug-output.ja.md) | UART の線なしで文字を見る方法と、使い分け |
| [ログ出力（log_e 〜 log_v）](guide/logging.ja.md) | コアとライブラリが出すログと、自分のログ |
| [GDB デバッガ](guide/debugger.ja.md) | IDE 2 と arduino-cli で、止めて変数を見る |

**大きさ**

| 文書 | 内容 |
|---|---|
| [スケッチを小さくする](guide/small-sketch.ja.md) | メニュー・出力の経路・書き方の効き目（測った値） |
| [Flash 使用量の調べ方](guide/flash-size.ja.md) | flash を何が使っているかを調べる |
| [メモリと容量](guide/memory.ja.md) | 石が持つ量、リンクした量、ヒープとスタックの残り |
| [printf と浮動小数](guide/printf-float.ja.md) | 小数の出し方と Floating Point のメニューの選び方、使える書式、C との違い |

**USB だけで書くボード**

| 文書 | 内容 |
|---|---|
| [UIAPduino Pro Micro CH32V003 V1.4 の書き込み](guide/uiapduino-hid-upload.ja.md) | 書き込みの手順、RESET を押さずに書く方法、直し方 |
| [USB のブートローダー](../bootloaders/README.ja.md) | WeAct の CH32V003 / V006 CoreBoard などに入れるブートローダー |

## 3. 引いて使う

| 文書 | 内容 |
|---|---|
| [同梱ライブラリ](reference/libraries.ja.md) | ライブラリの一覧。できることと対応する系列 |
| [系列ごとの対応と制約](reference/support-status.ja.md) | 系列ごとに気をつけること、flash と RAM の量、製品ボード、まだ無い機能 |
| [ペリフェラル対応表(family別)](reference/peripheral-support.ja.md) | 石の周辺ごとの対応と、使う関数 |
| [系列ごとの注意点](reference/chip-caveats.ja.md) | 知らないとつまずく石の振る舞い。レジスタを自分で触る人向け |
| [HID シリアル（約束事）](reference/hid-serial.ja.md) | `SerialSoftUSB` と PC のプログラムがやり取りする形。PC 側の道具を作る人向け |
| [公開する API](reference/public-api.ja.md) | 版をまたいで保つもの（API、ヘッダー、マクロ）と、内部のもの |

## 4. 開発者向け

コアを直すときは、上から順に読みます。

**全体**

| 文書 | 正本とする内容 |
|---|---|
| [プロジェクトの対象](dev/project-scope.ja.md) | 対象と非対象 |
| [未実装の機能](dev/unimplemented.ja.md) | まだ無い機能の全部の一覧と優先 |
| [アーキテクチャ](dev/architecture.ja.md) | コンポーネントの境界と依存の向き |
| [Board、series、part、sketch の責務](dev/board-layer-rules.ja.md) | series、part、製品 board、sketch がそれぞれ定義してよいもの |
| [Device data の利用](dev/device-data.ja.md) | `ch32-device-data` の固定と生成物の更新 |
| [Toolchain](dev/toolchain.ja.md) | compiler と C/C++ runtime の固定 |
| [第三者ソースの取込方針](dev/vendor-policy.ja.md) | 第三者ソースの取り込み、lock、license |
| [WCH の EVT にある .a（ソースの無いライブラリ）の一覧](dev/wch-evt-binary-libraries.ja.md) | EVT に .a だけで配られている機能と、ライセンスの記述 |

**コアの部品の契約**

| 文書 | 正本とする内容 |
|---|---|
| [Timer resource の契約](dev/timer-design.ja.md) | SysTick と TIM の所有と、競合の規則 |
| [ソフトウェア実装ペリフェラル](dev/software-peripherals.ja.md) | SoftSPI / SoftWire などを同梱する基準 |
| [時間・休止・クロックの仕組み](dev/time-sleep-clock.ja.md) | 時間の段、HSE、時刻源、休止と WDT、RTC と BKP、タイマーの入力、TouchKey の決まり |
| [IP スタックの設計](dev/network-stack.ja.md) | Network と NetworkClientSecure の範囲、作り、測った値 |
| [Remote Update の仕組み](dev/remote-update.ja.md) | 更新のローダー、flash の配置、入れ替えと巻き戻しの流れ |
| [ファイルシステム](dev/filesystem.ja.md) | FS ライブラリの要件と、FatFs を選んだ理由 |
| [EspUsbDevice v3 との API の合わせ方](dev/usb-espusbdevice-v3.ja.md) | CH32RVUsbDevice と EspUsbDevice の API の違いと、その理由 |

**CH32H417**

| 文書 | 正本とする内容 |
|---|---|
| [CH32H417 のコアの組み方](dev/h417-cores.ja.md) | V5F・V3F・PIOC の使い分け |
| [CH32H417 のデュアルコア(実測)](dev/h417-multicore.ja.md) | 2 つのコアの速さ、取り合い、鍵の費用 |
| [CH32H417 の GPIO 連続取り込み(SRAM のバンクと DMA の限界)](dev/h417-capture.ja.md) | CH32RVLogicCapture とバッファの置き場の根拠 |
| [CH32H417 の UHSIF の解析](dev/h417-uhsif.ja.md) | UHSIF の作りと、CH32RVUhsif の根拠 |
| [CH32H417 評価ボードでの書き込みと復旧](dev/h417-bench.ja.md) | SS を挿したまま書き込みと復旧を回す手順、やってはいけないこと |

**測った値**

| 文書 | 正本とする内容 |
|---|---|
| [ch32fun との大きさの比較](dev/size-vs-ch32fun.ja.md) | ADR-0016 の「ch32fun へ逃げられない軽さ」の物差し |
| [コードフラッシュの振る舞い（測った値）](dev/flash-raw.ja.md) | 系列ごとの消去・書き込みの時間と、フラッシュの振る舞い |
| [パラレル入力の候補](dev/parallel-capture.ja.md) | 多くの GPIO を決まった間隔で取り込む方式の比較（CH32RVLogicCapture・CH32RVUhsif の根拠） |

**手順と規則**

| 文書 | 正本とする内容 |
|---|---|
| [開発ワークフロー](dev/development-workflow.ja.md) | 実機の要らない検査と、変更の流れ |
| [OEP を含む開発ワークフロー](dev/oep-workflow.ja.md) | IDE の port、discovery、probe、monitor、pytest の分担 |
| [printf と浮動小数の実装](dev/printf-float-internals.ja.md) | 部品ごとの大きさ、既定の選び方の理由、系列ごとの測定 |
| [USB の仕組み](dev/usb-internals.ja.md) | コントローラのドライバとクロック、H41x と SuperSpeed の癖、ファームウェア更新の置き方と検査、サスペンドの信号 |
| [書き込み経路の仕組み](dev/upload-internals.ja.md) | 経路ごとの実装、ELF と `.bin` が持つ「何向けのビルドか」、USB から書き込みモードに入る仕組み |
| [examples のビルド規則](dev/examples-build-rules.ja.md) | 同梱 examples の profile の生成 |
| [文書のリンクの規則](dev/link-rules.ja.md) | 文書のリンクの書き方と検査 |
| [テスト計画](../tests/TEST_PLAN.ja.md) | テストの保証対象、設備、環境の分離、責務の分担 |
| [実装・テストカバレッジ](dev/test-coverage.ja.md) | 実装の範囲と、既存テストの保証・不足 |
| [プローブのメモ欄に置く記録](../tests/RECORDS.ja.md) | OEP プローブのメモ欄に置く、口ごとの記録の決まり |

生成器と配布ツールの操作は、[Device data からの platform 生成](../tools/generate/README.ja.md) と
[Board Manager 配布物の生成](../tools/index/README.ja.md) にあります。

## 5. 判断の記録

[Architecture Decision Records](adr/README.ja.md): 今の設計を縛る決定と、その理由。

## 文書の決まり

文書と実装が食い違うときは、生成元、コード、設定、lock file の順に事実を確かめ、同じ変更で文書を直します。

置くのは次のどれかに当てはまる内容だけです。

- 利用者が API やツールを正しく使うために要る
- コードだけでは表せない制約や互換の約束
- 将来の変更で同じ判断をやり直さないための、決定と理由
- 第三者の成果物の由来、固定の仕方、ライセンス上の扱い

調査の過程、比較の候補の羅列、作業の引き継ぎ、承認待ちの一覧、済んだ作業は置きません。
未完了の作業は TODO、版ごとの差分は CHANGELOG と Git の履歴、再現できる事実は試験か生成器で管理します。
