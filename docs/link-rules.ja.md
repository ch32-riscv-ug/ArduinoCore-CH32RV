# 文書のリンクの規則

リポジトリの Markdown の文書（README、docs/、ライブラリと例の README、bootloaders/）のリンクの書き方です。
[tools/docs/check_links.py](../tools/docs/check_links.py) が確かめ、単体試験（tests/unit/test_doc_links.py）に入っています。

- **相対パスで書く。** リポジトリの中の文書へは、その文書からの相対パス（`../usb.ja.md`）。GitHub の URL で書かない。
- **同じ言語の版へ飛ぶ。** 日本語の文書（`*.ja.md`）からは日本語の版へ、英語の文書（`*.md`）からは英語の版へ。相手に
  その言語の版が無いときだけ、ある方へ飛ぶ。
- **対の版へのリンクを置く。** 日本語の版と英語の版がある文書は、題のすぐ下に相手へのリンクを置く。日本語の版は
  `[English](README.md)`、英語の版は `[日本語](README.ja.md)`。
- **リンクはコードの `` ` `` で囲まない。** 囲んだものはリンクにならず、検査も見ない。ファイルの名前を示すだけならリンクに
  しなくてよい。
- **見出しへのリンク**（`usb.ja.md#xxx`）は使ってよいが、見出しの言葉が変わると切れる。なるべく文書へのリンクにする。

```sh
python tools/docs/check_links.py            # 見つけたもの全部と、種類ごとの数
python tools/docs/check_links.py --fix      # 言語の違う版へのリンクを、同じ言語の版に向け直す
```
