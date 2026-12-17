# ドキュメント

[English](README.md)

このディレクトリには、利用方法、保守に必要な仕様、変更時に必要な設計判断だけを置きます。
過去の調査、実験、作業メモ、完了済み TODO は Git 履歴で参照します。

文書と実装が矛盾する場合は、生成元、コード、設定、lock file の順で事実を確認し、同じ変更で文書を直します。

## 利用者向け

| 文書 | 内容 |
|---|---|
| [サンプルスケッチ案内](examples.ja.md) | 全同梱サンプルの案内。準備、目的別の入口、各例の API・操作と注意点 |
| [スケッチの組み立て方](sketch-guide.ja.md) | スケッチの組み立て方。割り込みは合図だけ、待たない書き方、割り込み禁止、callback と `deliverEvents()`、学ぶ順番の例 |
| [系列ごとの実装範囲](support-status.ja.md) | 系列ごとのビルド、書き込みの実装範囲 |
| [書き込み経路](upload-routes.ja.md) | 書き込み経路、デバッグ線、書き込みモードへの入り方 |
| [困ったとき](troubleshooting.ja.md) | 困ったとき: 読み出し保護、BOOT と WAIT_FOR_BOOT、Linux の権限、デバッグの端子を手放した後、UIAPduino |
| [ペリフェラル対応表(family別)](peripheral-support.ja.md) | ペリフェラル別の実装範囲と制約 |
| [系列ごとの注意点](chip-caveats.ja.md) | 系列ごとの注意点。エラッタには無いが、知らないとつまずく振る舞いと、コアの対応、自分で書くときに要ること |
| [USB の使い方（デバイス・ホスト・PD）](usb.ja.md) | USB Device・Host・PD、サンプルの入口、配線・操作と USB 書き込み |
| [HID シリアル（約束事）](hid-serial.ja.md) | HID シリアル: HID の Feature 報告でバイトをやり取りする約束事（SerialSoftUSB が話す） |
| [デバッグ出力](debug-output.ja.md) | UART、SDI、DMDATA、DMSEQ の使い分け |
| [ログ出力（log_e 〜 log_v）](logging.ja.md) | `log_e` 〜 `log_v` と Core Debug Level、出力先 |
| [GDB デバッガ](debugger.ja.md) | `arduino-cli debug` と IDE 2 のデバッガ（同梱の ch32rv が GDB サーバー） |
| [UIAPduino Pro Micro CH32V003 V1.4 の HID 書き込み](uiapduino-hid-upload.ja.md) | UIAPduino の HID 書き込みと復旧 |
| [USB のブートローダー](../bootloaders/README.ja.md) | ソフトウェアの USB の板の HID ブートローダー: 像の違い、ボタンなしの書き込み、入れ方 |
| [スケッチを小さくする](small-sketch.ja.md) | スケッチを小さくする: メニュー・出力の経路・書き方の効き目（測った値） |
| [メモリと容量](memory.ja.md) | flash と RAM の大きさ: 石が持つ量（実機で測る）、リンクした量、使っている量（ヒープ・スタック）。関数と定数の一覧 |
| [Flash 使用量の調べ方](flash-size.ja.md) | flash 使用量の調査と削減 |
| [printf と浮動小数](printf-float.ja.md) | printf の系統と浮動小数の表示。Floating Point と parseFloat のメニューの選択肢と費用、C との違い、strftime() などの時刻の関数 |
| [フラッシュへの保存](flash-store.ja.md) | 内蔵のフラッシュへの保存（上級者向け）。制約、API、使い分けと費用 |
| [公開する API](public-api.ja.md) | 版をまたいで保つもの（API、ヘッダー、マクロ）と、内部のもの |

各同梱ライブラリの API と例は `libraries/<name>/README.md` / `README.ja.md` に置きます。

## 保守者向け仕様

| 文書 | 正本とする内容 |
|---|---|
| [プロジェクトの対象](project-scope.ja.md) | 対象と非対象 |
| [アーキテクチャ](architecture.ja.md) | コンポーネント境界と依存方向 |
| [Device data の利用](device-data.ja.md) | `ch32-device-data` の固定と生成物の更新方法 |
| [Board、series、part、sketch の責務](board-layer-rules.ja.md) | series、part、製品 board、sketch の責務 |
| [文書のリンクの規則](link-rules.ja.md) | 文書のリンクの書き方（相対パス、同じ言語の版へ、対の版へのリンク）と検査 |
| [Timer resource の契約](timer-design.ja.md) | SysTick/TIM の所有権と競合規則 |
| [IP スタックの設計](network-stack.ja.md) | IP スタックの選定（検討中の提案）：候補の比較、大きさ、系列ごとの段階、H417 の LAN |
| [CH32H417 評価ボードでの書き込みと復旧](h417-bench.ja.md) | CH32H417 評価ボードで SS を挿したまま書き込みと復旧を回す手順、やってはいけないこと |
| [ソフトウェア実装ペリフェラル](software-peripherals.ja.md) | SoftSPI / SoftWire 等の採用基準 |
| [Toolchain](toolchain.ja.md) | compiler と C/C++ runtime の固定方針 |
| [第三者ソースの取込方針](vendor-policy.ja.md) | 第三者ソースの取込、lock、license |
| [WCH の EVT にある .a（ソースの無いライブラリ）の一覧](wch-evt-binary-libraries.ja.md) | WCH の EVT に .a だけで配られている機能の一覧と、ライセンスの記述 |
| [CH32H417 の UHSIF の解析](h417-uhsif.ja.md) | CH32H417 の UHSIF の解析（FX3 の GPIF II と同じ作り）と、CH32RVUhsif の根拠 |
| [CH32H417 の 3 つのコア（V5F・V3F・PIOC）をどう組むか（調査）](h417-cores-design.ja.md) | CH32H417 の V5F・V3F・PIOC をどう組むかの調査（ほかのコアの例、候補の比較、推奨） |
| [ch32-rs（Rust の HAL と BLE）との実装の範囲の比較（2026-11-20）](vs-ch32-hal.ja.md) | ch32-rs（Rust の ch32-hal・BLE の wchble）と実装の範囲の比較、拾える知見（2026-11-20） |
| [テスト計画](../tests/TEST_PLAN.ja.md) | テストの保証対象、設備、環境分離、責務分担 |
| [プローブのメモ欄に置く記録](../tests/RECORDS.ja.md) | OEP プローブのメモ欄に置く、口ごとの記録の決まり（名前、形、メンバー、読み方と書き方） |
| [実装・テストカバレッジ](test-coverage.ja.md) | 実装範囲と既存テストの保証・不足 |
| [Architecture Decision Records](adr/README.ja.md) | 現行設計の判断理由 |

生成器と配布ツールの操作は、それぞれ
[`tools/generate/README.ja.md`](../tools/generate/README.ja.md) と
[`tools/index/README.ja.md`](../tools/index/README.ja.md) を参照してください。

## 文書を追加する基準

次のいずれかに当てはまる内容だけを追加します。

- 利用者が API やツールを正しく使うために必要
- コードだけでは表現できない制約や互換性契約
- 将来の変更時に、同じ判断をやり直さないための決定と理由
- 第三者成果物の由来、固定方法、ライセンス上の扱い

調査過程、比較候補の羅列、セッション引き継ぎ、承認待ち一覧、完了済み作業は置きません。
未完了作業は issue、release ごとの差分は GitHub Releases と Git 履歴、再現可能な事実はテストまたは生成器で管理します。
