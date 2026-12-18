# Development workflow

[日本語](development-workflow.ja.md)

The [test plan](../../tests/TEST_PLAN.md) is the source of truth for what the tests guarantee, the equipment and the
environment separation; [test coverage](test-coverage.md) is the source of truth for what is implemented and what the
tests define.

## Checks without hardware

```sh
uv run --project tests --locked pytest -c tests/pyproject.toml
uv run --no-project python tools/generate/sync_example_profiles.py --check
```

Fetching device-data and checking the regeneration follow the [generator steps](../../tools/generate/README.ja.md)
(Japanese). The hashes of vendor sources and their upstream commits are a separate check.

## Package and version

tools/index/install_check.py checks the installation of the distribution on its own. It installs into an Arduino
data/user/downloads in a temporary directory and uses a compile-only sketch of its own. It needs no ordinary
sketchbook, hardware port or bench settings.

tools/index/bump_version.py updates platform.txt and the pins of the bundled examples for a version update.
tools/generate/sync_example_profiles.py keeps the example profiles in sync. The sketch.yaml of retired test sketches is
not touched by version updates or the generation check.

A user-visible change is written in CHANGELOG.md's `## Unreleased` at commit time, as a pair `- (EN) ...` and
`- (JA) ...`. The release workflow moves them to `## X.Y.Z` with tools/index/prepare_release.py and uses that section as
the body of the GitHub Release. A release is started by running the Release action by hand and choosing patch / minor /
major in the `bump` drop-down (raised from the latest `vX.Y.Z` tag). For a particular version, put X.Y.Z in `version`
(it wins over `bump`). Pushing a `v<version>` tag also starts it.

## What CI covers

CI runs the new suite, generation consistency, vendor provenance and package installation. Their success is not taken
to guarantee the full-target compile matrix, start-up comparisons, size baselines or hardware contracts that are not yet
in place.

A hardware runner requires trusted input, a unique connection target, exclusive use of shared equipment, normalising the
state at the start and a safe finish. The concrete equipment contract is defined in the test plan.
