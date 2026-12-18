# 文書のリンクの規則

[English](link-rules.md)

リポジトリの Markdown の文書（README、docs/、ライブラリと例の README、bootloaders/）のリンクの書き方です。
[tools/docs/check_links.py](../../tools/docs/check_links.py) が確かめ、単体試験（tests/unit/test_doc_links.py）に入っています。

- **相対パスで書く。** リポジトリの中の文書へは、その文書からの相対パス（`../usb.ja.md`）。GitHub の URL で書かない。
- **同じ言語の版へ飛ぶ。** 日本語の文書（`*.ja.md`）からは日本語の版へ、英語の文書（`*.md`）からは英語の版へ。相手に
  その言語の版が無いときだけ、ある方へ飛ぶ。
- **対の版へのリンクを置く。** 日本語の版と英語の版がある文書は、題のすぐ下の 1 行に相手へのリンクだけを置く。日本語の版は
  `[English](../README.md)`、英語の版は `[日本語](../README.ja.md)`。`English: [../README.md](../README.md)` のような書き方はしない。
- **英語の文書から日本語だけの文書へは、リンクのすぐ後に ` (Japanese)` を付ける。** `[upload routes](docs/guide/upload-routes.ja.md) (Japanese)`。
  「in Japanese:」を前に書く、リンクの文字に入れる、`, Japanese)` と書く、はしない。英語の版ができたら、`--fix` が
  リンクを向け直すので、印は手で外す。
- **文書へのリンクの文字は、ファイルの名前でなく文書の名前。** `[書き込み経路](../guide/upload-routes.ja.md)`。
  `[../guide/upload-routes.ja.md](../guide/upload-routes.ja.md)` や `[docs/guide/usb.ja.md](...)` にしない。日本語の文書どうしは、相手の題（`# ` の行）を
  そのまま使ってよい。英語の文書から日本語だけの文書へは、英語の名前を付ける。スケッチやソース（`.ino`・`.h` など）への
  リンクは、ファイルの名前でよい。
- **README のあるフォルダーへは、フォルダーでなく README へリンクする。** GitHub はフォルダーで英語の ../README.md を
  開くので、日本語の文書からは `examples/Foo/README.ja.md`、英語の文書からは `examples/Foo/README.md` に向ける。
- **リンクはコードの `` ` `` で囲まない。** 囲んだものはリンクにならず、検査も見ない。ファイルの名前を示すだけならリンクに
  しなくてよい。
- **見出しへのリンク**（`../guide/usb.ja.md#xxx`）は使ってよいが、見出しの言葉が変わると切れる。なるべく文書へのリンクにする。

```sh
python tools/docs/check_links.py            # 見つけたもの全部と、種類ごとの数
python tools/docs/check_links.py --fix      # 言語の向け直し、対の版の行、(Japanese)、文書の題、README へのリンクを直す
                                            # （英語の文書から日本語だけの文書の名前は手で付ける）
```
