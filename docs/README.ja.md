# ドキュメント

[English](README.md)

文書は読む人と目的で 4 つに分かれます。上から順に読めば、使い始めから中の作りまでたどれます。

| 置き場所 | 読む人 | 中身 |
|---|---|---|
| [guide/](#1-使い始め) | スケッチを書く人 | 使い方。読む順に並べてある |
| [reference/](#3-一覧) | スケッチを書く人 | 引いて使う一覧（系列・ペリフェラル・注意点・API） |
| [dev/](#4-開発者向け) | コアを直す人 | 作り、規則、手順、測った値 |
| [adr/](#5-判断の記録) | コアを直す人 | 今の設計を決めた理由 |

同梱ライブラリの API と例は、それぞれの `libraries/<name>/README.ja.md` にあります。

## 0. 入れる

Board Manager での入れ方、Linux の権限、最初の書き込みは、リポジトリの [README](../README.ja.md) にあります。

## 1. 使い始め

| 順 | 文書 | 内容 |
|---|---|---|
| 1 | [サンプルスケッチ案内](guide/examples.ja.md) | 全同梱サンプルの案内。準備、目的別の入口、各例の API・操作と注意点 |
| 2 | [スケッチの組み立て方](guide/sketch-guide.ja.md) | 割り込みは合図だけ、待たない書き方、割り込み禁止、callback と `deliverEvents()`。Blink の次に読む |
| 3 | [書き込み経路](guide/upload-routes.ja.md) | 書き込みの経路、デバッグ線、書き込みモードへの入り方 |
| 4 | [困ったとき](guide/troubleshooting.ja.md) | 読み出し保護、BOOT と WAIT_FOR_BOOT、Linux の権限、デバッグの端子を手放した後、UIAPduino |

## 2. 機能ごとの使い方

| 文書 | 内容 |
|---|---|
| [USB の使い方（デバイス・ホスト・PD）](guide/usb.ja.md) | USB Device・Host・PD、サンプルの入口、配線・操作と USB 書き込み |
| [HID シリアル（約束事）](guide/hid-serial.ja.md) | HID の Feature 報告でバイトをやり取りする約束事（SerialSoftUSB が話す） |
| [デバッグ出力](guide/debug-output.ja.md) | UART、SDI、DMDATA、DMSEQ の使い分け |
| [ログ出力（log_e 〜 log_v）](guide/logging.ja.md) | `log_e` 〜 `log_v` と Core Debug Level、出力先 |
| [GDB デバッガ](guide/debugger.ja.md) | `arduino-cli debug` と IDE 2 のデバッガ（同梱の ch32rv が GDB サーバー） |
| [メモリと容量](guide/memory.ja.md) | 石が持つ flash と RAM（実機で測る）、リンクした量、使っている量（ヒープ・スタック） |
| [スケッチを小さくする](guide/small-sketch.ja.md) | メニュー・出力の経路・書き方の効き目（測った値） |
| [Flash 使用量の調べ方](guide/flash-size.ja.md) | flash を何が使っているかの調べ方と減らし方 |
| [printf と浮動小数](guide/printf-float.ja.md) | printf の系統、Floating Point と parseFloat のメニューの費用、C との違い、時刻の関数 |
| [フラッシュへの保存](guide/flash-store.ja.md) | 内蔵のフラッシュへの保存（上級者向け）。制約、API、使い分けと費用 |
| [UIAPduino Pro Micro CH32V003 V1.4 の HID 書き込み](guide/uiapduino-hid-upload.ja.md) | UIAPduino の HID 書き込みと復旧 |
| [USB のブートローダー](../bootloaders/README.ja.md) | ソフトウェアの USB の板の HID ブートローダー: 像の違い、ボタンなしの書き込み、入れ方 |

## 3. 一覧

| 文書 | 内容 |
|---|---|
| [系列ごとの実装範囲](reference/support-status.ja.md) | 系列ごとのビルド・書き込み・実機確認の範囲 |
| [ペリフェラル対応表(family別)](reference/peripheral-support.ja.md) | ペリフェラルごとの実装範囲と制約 |
| [系列ごとの注意点](reference/chip-caveats.ja.md) | エラッタには無いが、知らないとつまずく振る舞いと、コアの対応 |
| [公開する API](reference/public-api.ja.md) | 版をまたいで保つもの（API、ヘッダー、マクロ）と、内部のもの |
| [未実装の機能](reference/unimplemented.ja.md) | まだ無い機能の一覧と優先 |

## 4. 開発者向け

コアを直すときは、上から順に読みます。

**全体**

| 文書 | 正本とする内容 |
|---|---|
| [プロジェクトの対象](dev/project-scope.ja.md) | 対象と非対象 |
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
