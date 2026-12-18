# harness

[日本語](README.ja.md)

Helpers that decide the target of a hardware test. DUT and peer lifecycles use the plugin's standard ones.

- `place.py`: from an address (`oep://<unit>/<port>[/<target>]`, `wchlink://<serial>`), reads the probe, the chip and the records, and decides the facts about the target and the cases to run.
- `records.py`: the names, shapes, checks, reading and writing of the records in the probe's memo area (`oep.probe.memo/port/<port>`, `io.github.ch32-riscv-ug.arduino/port/<port>`).
- `bench.py`: the case names run_hardware.py knows.
- `series.py`: which peripherals each series has (the clock enable names of its variant, less what a part lacks).
- `provenance.py`: records what the probe declares (firmware, interfaces).
- `workspace.py`: the Arduino workspace a hardware run builds in (the pinned ch32rv and toolchain, and an isolated user directory whose core is this work tree).
- `pytest_bench.py`: hooks and fixtures for the tests in tests/hw (pytest-embedded-arduino-cli's profiles, `--combo` and .env).
- `profiles.py`: writes tests/hw/profiles.toml into each tests/hw/<test>/sketch.yaml (`--check` fails on a stale one).
- `uiapduino_upload.py`: uploading a UIAPduino Pro Micro CH32V003 through an OEP probe's SWIO.

`../run_hardware.py` prepares the isolated environment and hands over to the plugin's standard lifecycle. `../bench_record.py` shows and writes the records.
