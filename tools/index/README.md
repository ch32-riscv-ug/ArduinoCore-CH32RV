# Generating the Board Manager release

[日本語](README.ja.md)

This directory handles the platform archive, the package index and fetching tools.

| File | Role |
|---|---|
| `gen_index.py` | Builds the platform archive and the package index from the allowlist |
| `tools_ch32rv_toolchain.json` | Per-host URL, size and checksum of the toolchain (ch32rv-toolchain: clang, lld, the LLVM tools) |
| `tools_ch32rv.json` | Per-host URL, size and checksum of the uploader / discovery / monitor |
| `ch32rv_chips.csv` | Chip names the bundled `ch32rv` accepts |
| `fetch_tools.py` | Fetches the pinned tools and device-data into `.tools/` |
| `install_check.py` | Checks installation with a temporary server and an empty Arduino data directory |
| `candidate_check.py` | Installs an unreleased ch32rv with the work tree into empty directories and goes through list, upload, monitor and debug on real boards (Linux, Windows, macOS) |
| `build_examples.py` | Builds the bundled examples against the work tree with each sketch.yaml's profiles (`--clean` every time; CI has a job per profile) |
| `bump_tool.py` | Adopts a new version of a bundled tool (rebuilds tools_<name>.json from the release's assets) |
| `bump_version.py` | Sets the platform version everywhere it is written (the release workflow's first step) |
| `prepare_release.py` | Moves CHANGELOG.md's `## Unreleased` under `## <version>` and writes that section as the GitHub Release's body |
| `pages_index.html` | The entry page of the GitHub Pages site that serves the package index |

## Archive contents

`PLATFORM_ENTRIES` in `gen_index.py` is the only allowlist; the archive never takes the whole repository.
Entries missing from the tree are left out, and a missing `REQUIRED_ENTRIES` entry fails.

The work tree's `platform.txt` leaves `compiler.path=` empty, so development works with PATH or an explicit setting.
The size report after a build (`recipe.advanced_size.pattern`) runs ch32rv, so a build straight from the work tree needs `runtime.tools.ch32rv.path` set to the folder that holds ch32rv (`build_examples.py` passes the one in `.tools/`; a line in `platform.local.txt` does the same).
Only when building the archive is it rewritten to the path of the ch32rv-toolchain Board Manager installed (`{runtime.tools.ch32rv-toolchain.path}/bin/`).

## Generating

```sh
uv run --no-project python tools/index/gen_index.py \
  --platform . --out dist \
  --base-url https://example.invalid/releases/download/vX.Y.Z \
  --tools github \
  --merge package_ch32-riscv-ug_index.json
```

`version` and the board list are read from `platform.txt` / `boards.txt`; no hand-typed copies.
When updating an existing index, use `--merge` so installations that refer to past versions keep working.

To serve tools from local archives too, use `--tools local --local-tools <name,...>`.

## Fetching the pinned tools

```sh
uv run --no-project python tools/index/fetch_tools.py
uv run --no-project python tools/index/fetch_tools.py --print-env
```

Downloads are checked against the size and SHA-256 recorded in the JSON. Versions, URLs and checksums are not repeated in other documents.

To try a new version before adopting it, run CI (.github/workflows/ci.yml) by hand with `toolchain` set to a ch32rv-toolchain version (e.g. `23.1.6-1`). The example builds and install-test (Linux, macOS, Windows) use a fragment made with `bump_tool.py --no-fetch` for that version; the repository's fragment does not change. Once adopted, rewrite the fragment with `bump_tool.py ch32rv-toolchain <version>` and commit it.

ch32rv is tried before it is released. Run CI with `ch32rv` set to a ch32rv commit and install-test builds it on the three systems and installs it in the bundled one's place (only that job runs, unless `toolchain` is given too). By hand, give the binary in `CH32_CH32RV_BINARY`. `candidate_check.py` is what goes on to real boards:

```sh
uv run tools/index/candidate_check.py <empty workdir> --ch32rv <ch32rv binary> --bench <bench file>
```

- After the install it only runs arduino-cli. Neither the work tree nor your usual Arduino folders are used.
- The bench file is the one ch32rv's own test (`tests/bench` there) reads: `[[board]]` with `name`, `address` and `expect` (the part or the series). Every board listed is written. A case a board must not see goes into `[core.<name>]` as `skip = { case = "why" }`.
- The cases: the port list, upload, the monitor both ways, refusal when the wrong board is chosen, erase all, an upload over a sketch whose DMA never stops, `arduino-cli debug`, a debugger started the way IDE 2 starts it, and an upload after the debugger. An H41x goes through them with both choices of CPU Core.
- `--board` and `--case` narrow it down, `--list` only shows what would run. The table is `<workdir>/results/summary.md`, with a log per case beside it.
- `--serve` keeps the index up. Put the URL it prints into IDE 2's additional boards manager URLs to install the unreleased pair from the IDE's window.

The reasons for the compiler choice are in [ADR-0002](../../docs/adr/0002-toolchain-distribution.md), and `ch32rv`'s responsibilities in [ADR-0008](../../docs/adr/0008-upload-strategy.md).
