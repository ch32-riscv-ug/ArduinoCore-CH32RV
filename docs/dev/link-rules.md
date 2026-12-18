# Rules for links in documents

[日本語](link-rules.ja.md)

How links are written in the repository's Markdown documents (READMEs, docs/, library and example READMEs,
bootloaders/). [tools/docs/check_links.py](../../tools/docs/check_links.py) checks them, and it is part of the unit tests
(tests/unit/test_doc_links.py).

- **Use relative paths.** A link to a document in the repository is relative to the linking document (`../usb.md`).
  Not a GitHub URL.
- **Link to the version in the same language.** Japanese documents (`*.ja.md`) link to Japanese versions, English
  documents (`*.md`) to English versions. Only when the target has no version in that language does the link go to the
  one that exists.
- **Link to the counterpart.** A document with both a Japanese and an English version has one line right under the
  title with only the link to the other: `[English](../README.md)` in the Japanese version, `[日本語](../README.ja.md)`
  in the English one. Not `English: [../README.md](../README.md)`.
- **An English document linking a Japanese-only document puts ` (Japanese)` right after the link.**
  `[upload routes](docs/guide/upload-routes.ja.md) (Japanese)`. Not "in Japanese:" in front, not inside the link text,
  not `, Japanese)`. When the English version appears, `--fix` re-points the link; remove the mark by hand.
- **The link text of a document is the document's name, not its file name.** `[Upload routes](../guide/upload-routes.md)`,
  not `[../guide/upload-routes.md](../guide/upload-routes.md)` or `[docs/guide/usb.md](...)`. Between Japanese documents the
  target's title (the `# ` line) can be used as it is. From an English document to a Japanese-only document, give an
  English name. Links to sketches and sources (`.ino`, `.h` and so on) may use the file name.
- **For a folder with a README, link to the README, not the folder.** GitHub opens the English README.md for a folder, so
  a Japanese document points to `examples/Foo/README.ja.md` and an English document to `examples/Foo/README.md`.
- **Do not wrap links in code `` ` ``.** A wrapped link is not a link, and the check does not see it. A file name that is
  only mentioned need not be a link.
- **Links to headings** (`../guide/usb.md#xxx`) are allowed, but they break when the heading's words change. Prefer
  links to the document.

```sh
python tools/docs/check_links.py            # everything found, with counts per kind
python tools/docs/check_links.py --fix      # fixes language targets, counterpart lines, (Japanese), titles, README links
                                            # (names for Japanese-only documents from English ones are given by hand)
```
