# 開発ワークフロー

[English](development-workflow.md)

テストの保証対象・設備・環境分離は [テスト計画](../../tests/TEST_PLAN.ja.md)、
実装とテスト定義の範囲は [カバレッジ](test-coverage.ja.md)を正本にします。

## 進め方

- 作業は [TODO](../../TODO.ja.md) の「進める順番」の上から、1 つずつ直列に進めます。
- 新しい公開 API は、試作して数（flash・RAM・時間）と案を出し、合意してから本体に入れます。
- 配線や機材が要るものは、実装と試験の案まで作って「配線待ち」にします。

## 実機不要の検査

```sh
uv run --project tests --locked pytest -c tests/pyproject.toml
uv run --no-project python tools/generate/sync_example_profiles.py --check
```

device-data の取得・再生成確認は [生成器の手順](../../tools/generate/README.ja.md)に従います。
vendor source の hash と upstream commit の由来は別の検証です。

## package と version

配布物の導入確認は tools/index/install_check.py を独立して実行します。
一時ディレクトリ内の Arduino data/user/downloads へ導入し、ツール自身が持つ compile-only sketch を使用します。
通常の sketchbook、実機 port、ベンチ設定を必要としません。

version 更新は tools/index/bump_version.py で platform.txt と同梱 example の pin を更新します。
example profile の同期は tools/generate/sync_example_profiles.py が担当します。
退避したテストの sketch.yaml は version 更新や生成チェックの対象にしません。

利用者に見える変更は、コミットのときに CHANGELOG.md の `## Unreleased` の合う見出し（`### New / 新機能` など。無ければ足す）の下へ `- (EN) ...` と `- (JA) ...` の組で書きます。
リリースの workflow が tools/index/prepare_release.py でそれを `## X.Y.Z` に移し、その節を GitHub の Release の本文にします。
リリースは Actions の Release を手動で動かし、`bump` のプルダウンで patch / minor / major を選びます（最新の `vX.Y.Z` のタグから上げる）。
決まった版にしたいときは `version` に X.Y.Z を書きます（`bump` より優先）。`v<版>` のタグを push しても動きます。

## リリース前の確認

版 1 を含め、リリースは版を上げるだけで、互換も含めて何も約束しません（版 1 の後も名前や既定値を変えてよい）。時期はメンテナーが決めます。
リリースの前に、候補のコミットで次を一度通します。

ch32rv を上げるときは、ch32rv のリリースより先に、その候補で次の 2 つを Linux・Windows・macOS で通します。直しが入ったら、新しい候補で流し直します。リリースするのは、全部通った候補だけです。

1. ch32rv の `tests/bench`（道具だけの試験）
2. `tools/index/candidate_check.py`（導入から書き込み・モニター・デバッグまで。[使い方](../../tools/index/README.ja.md)）

コアのリリースの前の確認:

- 常駐ベンチの全台・全試験を流し、WireSkein の NG と unchecked を全部見る。
- 依存の版を確かめる（`npx arduino-sketch-tool check libraries --recursive` と `… check tests/sketch_support --recursive`、ch32rv、ch32rv-toolchain、wireskein、oep-client-python、pytest-embedded-*）。古いものは個別に上げるかを決める。
- CI の例のビルド（全系列、`--fail-on-warning`）、ツールメニューのビルド、install-test（Linux・Windows）が通っている。
- 同梱した ch32rv で `candidate_check.py` を Linux で通す（`--ch32rv` を付けない）。Windows・macOS では毎回は要らない。前のリリースから導入の手順か `platform.txt` の書き込み・モニター・デバッグの行を変えたときだけ、変えた所が関わる OS で通す（CI では macOS を動かさない）。IDE の画面での確認は要らない。Linux は udev の案内（post_install と `ch32rv doctor --emit-udev`）も通す。
- README の入口を読み直す。

## CI の境界

CI（`.github/workflows/ci.yml`）は次を実行します。

- 実機の要らない試験（`tests` の pytest）、生成したファイルの整合性、vendor の出どころ、package の導入（Linux・Windows）。
- 同梱の例を、`requires:` が合う全系列のプロファイルでビルドする（`build_examples.py`。メニューは既定のまま）。
- 1 つのスケッチを、全ボードのツールメニューの全部の項目でビルドする（`build_menus.py`。1 回のビルドで全メニューの次の項目を一緒に選ぶので、
  項目の全部の組み合わせではない）。手元で 1 つのボードだけ見るときは `uv run tools/index/build_menus.py <作業場所> --board CH32X035`。

大きさの基準との比較と、実機での動作は、CI の成功からは分かりません。

実機 runner の実装では、信頼した入力、一意な接続先、共有設備の排他、
開始時の状態正規化、安全な終了を必須にします。具体的な設備契約はテスト計画で定義します。
