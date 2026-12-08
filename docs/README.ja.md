# ドキュメント

このディレクトリには、利用方法、保守に必要な仕様、変更時に必要な設計判断だけを置きます。
過去の調査、実験、作業メモ、完了済み TODO は Git 履歴で参照します。

文書と実装が矛盾する場合は、生成元、コード、設定、lock file の順で事実を確認し、同じ変更で文書を直します。

## 利用者向け

| 文書 | 内容 |
|---|---|
| [examples.ja.md](examples.ja.md) | 全同梱サンプルの案内。準備、目的別の入口、各例の API・操作と注意点 |
| [sketch-guide.ja.md](sketch-guide.ja.md) | スケッチの組み立て方。割り込みは合図だけ、待たない書き方、割り込み禁止、callback と `deliverEvents()`、学ぶ順番の例 |
| [support-status.ja.md](support-status.ja.md) | 系列ごとのビルド、書き込みの実装範囲 |
| [upload-routes.ja.md](upload-routes.ja.md) | 書き込み経路、デバッグ線、書き込みモードへの入り方 |
| [troubleshooting.ja.md](troubleshooting.ja.md) | 困ったとき: 読み出し保護、BOOT と WAIT_FOR_BOOT、Linux の権限、デバッグの端子を手放した後、UIAPduino |
| [peripheral-support.ja.md](peripheral-support.ja.md) | ペリフェラル別の実装範囲と制約 |
| [chip-caveats.ja.md](chip-caveats.ja.md) | 系列ごとの注意点。エラッタには無いが、知らないとつまずく振る舞いと、コアの対応、自分で書くときに要ること |
| [usb.ja.md](usb.ja.md) | USB Device・Host・PD、サンプルの入口、配線・操作と USB 書き込み |
| [hid-serial.ja.md](hid-serial.ja.md) | HID シリアル: HID の Feature 報告でバイトをやり取りする約束事（SerialSoftUSB が話す。英語版 hid-serial.md あり） |
| [debug-output.ja.md](debug-output.ja.md) | UART、SDI、DMDATA、DMSEQ の使い分け |
| [logging.ja.md](logging.ja.md) | `log_e` 〜 `log_v` と Core Debug Level、出力先 |
| [debugger.ja.md](debugger.ja.md) | `arduino-cli debug` と IDE 2 のデバッガ（同梱の ch32rv が GDB サーバー） |
| [uiapduino-hid-upload.ja.md](uiapduino-hid-upload.ja.md) | UIAPduino の HID 書き込みと復旧 |
| [../bootloaders/README.ja.md](../bootloaders/README.ja.md) | ソフトウェアの USB の板の HID ブートローダー: 像の違い、ボタンなしの書き込み、入れ方 |
| [small-sketch.ja.md](small-sketch.ja.md) | スケッチを小さくする: メニュー・出力の経路・書き方の効き目（測った値） |
| [flash-size.ja.md](flash-size.ja.md) | flash 使用量の調査と削減 |
| [printf-float.ja.md](printf-float.ja.md) | printf の系統と浮動小数の表示。Floating Point と parseFloat のメニューの選択肢と費用、C との違い、strftime() などの時刻の関数 |
| [flash-store.ja.md](flash-store.ja.md) | 内蔵のフラッシュへの保存（上級者向け）。制約、API、使い分けと費用 |
| [public-api.ja.md](public-api.ja.md) | 版をまたいで保つもの（API、ヘッダー、マクロ）と、内部のもの |

各同梱ライブラリの API と例は `libraries/<name>/README.md` / `README.ja.md` に置きます。

## 保守者向け仕様

| 文書 | 正本とする内容 |
|---|---|
| [project-scope.ja.md](project-scope.ja.md) | 対象と非対象 |
| [architecture.ja.md](architecture.ja.md) | コンポーネント境界と依存方向 |
| [device-data.ja.md](device-data.ja.md) | `ch32-device-data` の固定と生成物の更新方法 |
| [board-layer-rules.ja.md](board-layer-rules.ja.md) | series、part、製品 board、sketch の責務 |
| [link-rules.ja.md](link-rules.ja.md) | 文書のリンクの書き方（相対パス、同じ言語の版へ、対の版へのリンク）と検査 |
| [timer-design.ja.md](timer-design.ja.md) | SysTick/TIM の所有権と競合規則 |
| [network-stack.ja.md](network-stack.ja.md) | IP スタックの選定（検討中の提案）：候補の比較、大きさ、系列ごとの段階、H417 の LAN |
| [h417-bench.ja.md](h417-bench.ja.md) | CH32H417 評価ボードで SS を挿したまま書き込みと復旧を回す手順、やってはいけないこと |
| [software-peripherals.ja.md](software-peripherals.ja.md) | SoftSPI / SoftWire 等の採用基準 |
| [toolchain.ja.md](toolchain.ja.md) | compiler と C/C++ runtime の固定方針 |
| [vendor-policy.ja.md](vendor-policy.ja.md) | 第三者ソースの取込、lock、license |
| [wch-evt-binary-libraries.ja.md](wch-evt-binary-libraries.ja.md) | WCH の EVT に .a だけで配られている機能の一覧と、ライセンスの記述 |
| [h417-uhsif.ja.md](h417-uhsif.ja.md) | CH32H417 の UHSIF の解析（FX3 の GPIF II と同じ作り）と、CH32RVUhsif の根拠 |
| [h417-cores-design.ja.md](h417-cores-design.ja.md) | CH32H417 の V5F・V3F・PIOC をどう組むかの調査（ほかのコアの例、候補の比較、推奨） |
| [vs-ch32-hal.ja.md](vs-ch32-hal.ja.md) | ch32-rs（Rust の ch32-hal・BLE の wchble）と実装の範囲の比較、拾える知見（2026-11-20） |
| [../tests/TEST_PLAN.ja.md](../tests/TEST_PLAN.ja.md) | テストの保証対象、設備、環境分離、責務分担 |
| [../tests/RECORDS.ja.md](../tests/RECORDS.ja.md) | OEP プローブのメモ欄に置く、口ごとの記録の決まり（名前、形、メンバー、読み方と書き方） |
| [test-coverage.ja.md](test-coverage.ja.md) | 実装範囲と既存テストの保証・不足 |
| [adr/README.ja.md](adr/README.ja.md) | 現行設計の判断理由 |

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
