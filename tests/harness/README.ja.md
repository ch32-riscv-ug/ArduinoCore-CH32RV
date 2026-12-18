# harness

[English](README.md)

実機の試験の相手を決める補助の置き場です。DUT／peer の lifecycle は plugin の標準を使います。

- `place.py`: アドレス（`oep://<unit>/<口>[/<target>]`、`wchlink://<serial>`）から、プローブ、チップ、記録を読んで、試験の相手の事実と流す case を決める。
- `records.py`: プローブのメモ欄の記録（`oep.probe.memo/port/<口>`、`io.github.ch32-riscv-ug.arduino/port/<口>`）の名前、形、検査、読み書き。
- `bench.py`: run_hardware.py が知る case の名前。
- `series.py`: 系列ごとの周辺の有無（variant のクロックの許可の名前から、型番に無いものを引く）。
- `provenance.py`: プローブの申告（firmware、インターフェース）の記録。
- `workspace.py`: 実機の実行がビルドする Arduino の作業場所（固定した ch32rv と toolchain、この作業ツリーをコアにした隔離した user ディレクトリ）。
- `pytest_bench.py`: tests/hw の試験の hook と fixture（pytest-embedded-arduino-cli の profiles・`--combo`・.env）。
- `profiles.py`: tests/hw/profiles.toml を各 tests/hw/<試験>/sketch.yaml に書く（`--check` で古いものを落とす）。
- `uiapduino_upload.py`: OEP プローブの SWIO からの UIAPduino Pro Micro CH32V003 への書き込み。

`../run_hardware.py` が隔離した環境を用意し、plugin の標準の lifecycle へ渡します。`../bench_record.py` で記録を見たり書いたりします。
