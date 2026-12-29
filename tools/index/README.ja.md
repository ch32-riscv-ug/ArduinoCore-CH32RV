# Board Manager 配布物の生成

[English](README.md)

この directory は platform archive、package index、tool の取得を扱います。

| ファイル | 役割 |
|---|---|
| `gen_index.py` | allowlist から platform archive と package index を生成する |
| `tools_ch32rv_toolchain.json` | ツールチェーン（ch32rv-toolchain: clang、lld、LLVM の道具）の host 別 URL、size、checksum |
| `tools_ch32rv.json` | uploader / discovery / monitor の host 別 URL、size、checksum |
| `ch32rv_chips.csv` | 同梱 `ch32rv` が受理する chip 名 |
| `fetch_tools.py` | 固定 tool と device-data を `.tools/` へ取得する |
| `install_check.py` | 一時 server と空の Arduino data directory で install を検証する |
| `candidate_check.py` | リリース前の ch32rv と作業ツリーを空の環境へ導入し、実機で一覧・書き込み・モニター・デバッグまで通す（Linux・Windows・macOS） |
| `build_examples.py` | 同梱の例を、各 sketch.yaml のプロファイルで作業ツリーに対してビルドする（毎回 `--clean`。CI はプロファイルごとのジョブ） |
| `bump_tool.py` | 同梱の道具の新しい版を採る（リリースの asset から tools_<名前>.json を作り直す） |
| `bump_version.py` | platform の版を、書かれているすべての場所で変える（リリースの workflow の最初の段） |
| `prepare_release.py` | CHANGELOG.md の `## Unreleased` を `## <版>` に移し、その節を GitHub の Release の本文にする |
| `pages_index.html` | package index を置く GitHub Pages の入口のページ |

## Archive の内容

`gen_index.py` の `PLATFORM_ENTRIES` が唯一の allowlist です。repository 全体を archive に入れません。
entry が tree に存在しない場合は省略し、`REQUIRED_ENTRIES` が欠ける場合は失敗します。

作業 tree の `platform.txt` は `compiler.path=` を空にし、PATH または明示指定で開発できます。
ビルドの後の大きさ表示（`recipe.advanced_size.pattern`）は ch32rv を呼ぶので、作業 tree を直接ビルドするときは `runtime.tools.ch32rv.path` に ch32rv のあるフォルダを渡します（`build_examples.py` は `.tools/` のものを渡します。`platform.local.txt` に書いても同じです）。
archive 作成時だけ、Board Manager が導入した ch32rv-toolchain の path（`{runtime.tools.ch32rv-toolchain.path}/bin/`）に書き換えます。

## 生成

```sh
uv run --no-project python tools/index/gen_index.py \
  --platform . --out dist \
  --base-url https://example.invalid/releases/download/vX.Y.Z \
  --tools github \
  --merge package_ch32-riscv-ug_index.json
```

`version` と board 一覧は `platform.txt` / `boards.txt` から読みます。手入力の複製は持ちません。
既存 index を更新する場合は `--merge` を使い、過去 version を参照する installation を壊さないようにします。

local archive で tool も配信するときは `--tools local --local-tools <name,...>` を使います。

## 固定 tool の取得

```sh
uv run --no-project python tools/index/fetch_tools.py
uv run --no-project python tools/index/fetch_tools.py --print-env
```

取得物は JSON に記録された size と SHA-256 で照合します。version、URL、checksum を別の文書へ重複記載しません。

新しい版を採る前に試すときは、CI（.github/workflows/ci.yml）を手動で実行し、`toolchain` に ch32rv-toolchain の版
（例: `23.1.6-1`）を渡します。例のビルドと install-test（Linux・macOS・Windows）が、その版で
`bump_tool.py --no-fetch` した fragment を使います。リポジトリの fragment は変わりません。採ると決めたら
`bump_tool.py ch32rv-toolchain <版>` で fragment を書き換えてコミットします。

ch32rv は、リリースされる前に試します。CI の `ch32rv` に ch32rv のコミットを渡すと、install-test が 3 つの OS で
それをビルドして、同梱のものの代わりに導入します（動くのはこのジョブだけです。`toolchain` も渡すと全部動きます）。手元では `CH32_CH32RV_BINARY` に実行ファイルを渡します。
実機まで通すのは `candidate_check.py` です。

```sh
uv run tools/index/candidate_check.py <空の作業場所> --ch32rv <ch32rv の実行ファイル> --bench <台の一覧>
```

- 導入の後は arduino-cli だけを使います。作業ツリーも、普段の Arduino のフォルダも使いません。
- 台の一覧は、ch32rv の試験（ch32rv の `tests/bench`）と同じファイルです。`[[board]]` ごとに `name`、`address`、`expect`（型番またはシリーズ）を書きます。
  書いた台には全部書き込みます。台に流さないケースは `[core.<name>]` の `skip = { ケース名 = "理由" }` に書きます。
- ケースは、ポートの一覧、書き込み、モニターの往復、違うボードを選んだときの拒否、全消去、DMA が動き続けるスケッチへの上書き、
  `arduino-cli debug`、IDE 2 と同じ起動のデバッグ、デバッグの後の書き込みです。H41x は CPU Core の 2 つの選択を両方通します。
- `--board`・`--case` で絞り、`--list` で内容だけを見ます。結果の表は `<作業場所>/results/summary.md`、ケースごとの記録は同じ場所です。
- `--serve` は、index を配ったまま待ちます。表示された URL を IDE 2 の「追加のボードマネージャーの URL」に入れると、リリース前のものを IDE 2 の画面から導入できます。

compiler の判断理由は [ADR-0002](../../docs/adr/0002-toolchain-distribution.ja.md)、`ch32rv` の責務は
[ADR-0008](../../docs/adr/0008-upload-strategy.ja.md) を参照してください。
