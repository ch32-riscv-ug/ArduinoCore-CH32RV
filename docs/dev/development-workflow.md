# Development workflow

[日本語](development-workflow.ja.md)

The [test plan](../../tests/TEST_PLAN.md) is the source of truth for what the tests guarantee, the equipment and the
environment separation; [test coverage](test-coverage.md) is the source of truth for what is implemented and what the
tests define.

## How work proceeds

- Work goes from the top of the order in the [TODO](../../TODO.ja.md) (Japanese), one item at a time.
- A new public API is prototyped first, with its numbers (flash, RAM, time) and the options laid out, and goes in once agreed.
- Work that needs wiring or equipment is taken as far as the implementation and the test plan, then waits for the wiring.

## Checks without hardware

```sh
uv run --project tests --locked pytest -c tests/pyproject.toml
uv run --no-project python tools/generate/sync_example_profiles.py --check
```

Fetching device-data and checking the regeneration follow the [generator steps](../../tools/generate/README.md)
(Japanese). The hashes of vendor sources and their upstream commits are a separate check.

## Package and version

tools/index/install_check.py checks the installation of the distribution on its own. It installs into an Arduino
data/user/downloads in a temporary directory and uses a compile-only sketch of its own. It needs no ordinary
sketchbook, hardware port or bench settings.

tools/index/bump_version.py updates platform.txt and the pins of the bundled examples for a version update.
tools/generate/sync_example_profiles.py keeps the example profiles in sync. The sketch.yaml of retired test sketches is
not touched by version updates or the generation check.

A user-visible change is written in CHANGELOG.md's `## Unreleased` at commit time, under the heading it belongs to
(`### New / 新機能` and so on; add it when it is missing), as a pair `- (EN) ...` and
`- (JA) ...`. The release workflow moves them to `## X.Y.Z` with tools/index/prepare_release.py and uses that section as
the body of the GitHub Release. A release is started by running the Release action by hand and choosing patch / minor /
major in the `bump` drop-down (raised from the latest `vX.Y.Z` tag). For a particular version, put X.Y.Z in `version`
(it wins over `bump`). Pushing a `v<version>` tag also starts it.

## Before a release

A release, version 1 included, only raises the version and promises nothing, compatibility included (names and defaults may change after 1 too). The maintainer chooses when.
Before one, go through these once on the candidate commit.

To raise ch32rv, pass these two on Linux, Windows and macOS with the candidate, before ch32rv is released. After a fix, run them again with the new candidate. Only a candidate that passed all of them is released.

1. ch32rv's `tests/bench` (the tool alone)
2. `tools/index/candidate_check.py` (from the install to upload, monitor and debug; [how to use it](../../tools/index/README.md))

Before a release of the core:

- Run every board and every test on the resident bench, and look at all of WireSkein's NG and unchecked results.
- Check the dependencies' versions (`npx arduino-sketch-tool check libraries --recursive` and `… check tests/sketch_support --recursive`, ch32rv, ch32rv-toolchain, wireskein, oep-client-python, pytest-embedded-*); decide one by one whether to raise an old one.
- CI's example build (every series, `--fail-on-warning`), Tools menu build and install-test (Linux, Windows) pass.
- `candidate_check.py` with the bundled ch32rv (without `--ch32rv`) passes on Linux. Windows and macOS are not needed every time: only when the installation or `platform.txt`'s upload, monitor or debug lines changed since the last release, on the systems the change concerns (CI does not run macOS). Nothing has to be tried in the IDE's window. On Linux go through the udev instructions too (post_install and `ch32rv doctor --emit-udev`).
- Read the README's entry points again.

## What CI covers

CI (`.github/workflows/ci.yml`) runs:

- the tests that need no hardware (pytest in `tests`), the consistency of the generated files, the vendored sources'
  origin and the package installation (Linux, Windows);
- every bundled example, for each series its `requires:` allows (`build_examples.py`, with the default menus);
- one sketch with every value of every Tools menu of every board (`build_menus.py`; each build takes the next value of
  all the menus together, so not every combination of values). To look at one board by hand:
  `uv run tools/index/build_menus.py <workdir> --board CH32X035`.

A comparison with a size baseline, and how things work on a chip, are not told by CI's success.

A hardware runner requires trusted input, a unique connection target, exclusive use of shared equipment, normalising the
state at the start and a safe finish. The concrete equipment contract is defined in the test plan.
