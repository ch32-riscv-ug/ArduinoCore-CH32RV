# Generating the platform from device data

[日本語](README.ja.md)

`generate.py` takes `ch32-device-data/index/` as input and generates:

- `boards.txt`
- the generic boards' `variants/<SERIES>/pins_arduino.h`
- a linker script per part
- the vector, IRQ, EXTI and clock headers the core uses
- `vendor/ch32-device-data.lock.toml`

The generated files are committed so normal builds stay offline. They are never edited by hand.

`peripheral_matrix.py` writes the peripheral table (docs/reference/peripheral-support.ja.md and its English peripheral-support.md, from `peripheral_matrix_en.py`) from the EVT trees and device-data's register blocks; its usage is at the top of the script.

## Getting the input

To fetch the pinned revision into `.tools/ch32-device-data`:

```sh
uv run --no-project python tools/index/fetch_tools.py --tool ch32-device-data
```

To adopt another revision, pass that checkout as `--tables`. The generator validates `index/manifest.csv` and reads nothing outside the consumer surface.

## Generating and checking

```sh
uv run --no-project python tools/generate/generate.py \
  --tables .tools/ch32-device-data --platform .

uv run --no-project python tools/generate/generate.py \
  --tables .tools/ch32-device-data --platform . --check

uv run --no-project python tools/generate/generate.py \
  --tables .tools/ch32-device-data --platform . --check --diff
```

`--check` rewrites nothing. `--check --diff` also shows the difference from the committed files.

## What to check when updating

The bundled examples' profiles are kept in sync by a generator that depends on no tests or bench.

```sh
uv run --no-project python tools/generate/sync_example_profiles.py
uv run --no-project python tools/generate/sync_example_profiles.py --check
```

For declaring requirements and choosing targets, see [Example build rules](../../docs/dev/examples-build-rules.md).

- Existing board IDs, pin values, default routes and memory sizes have not changed by accident
- New series / parts use the right ISA, ABI, vector variant and clock settings
- The lock file's commit, schema version and manifest hash match the input
- No non-deterministic values such as times or checkout paths get into the generated files

The upstream commit is not recorded again in generated headers; the lock file alone states which input was used.
The design reasons are in [ADR-0001](../../docs/adr/0001-device-data-repository.md) and [ADR-0005](../../docs/adr/0005-board-structure-and-fqbn.md).
