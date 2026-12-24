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

compiler の判断理由は [ADR-0002](../../docs/adr/0002-toolchain-distribution.ja.md)、`ch32rv` の責務は
[ADR-0008](../../docs/adr/0008-upload-strategy.ja.md) を参照してください。
