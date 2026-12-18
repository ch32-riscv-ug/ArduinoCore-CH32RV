# unit

[English](README.md)

物理ボードの要らない検査を置きます。`uv run --project tests --locked pytest -c tests/pyproject.toml` の通常の収集範囲です。

| 種類 | 試験 |
|---|---|
| コアの部品を PC でコンパイルして動かす | `test_core_*.py`（書式化、浮動小数の読み取り、softfloat、strftime、文字列、時刻、配信、サービス）、`test_print_number.py`、`test_callback.py`、`test_synckit.py`、`test_taskkit.py`、`fs/`（ファイルシステムと SD の SPI）、`network/`（ネットワークの層） |
| 例のスケッチを PC の C++ で動かす | `test_example_serial_receivers.py`（UART の受信の例: 分割・連続の受信、容量超え、checksum の不一致、timeout と時刻の桁あふれ）、`test_example_inputs.py`（物理入力の 5 例: チャタリング、押したままの起動、時刻の桁あふれ、PWM への換算、HID の送信失敗の後の解放と再接続、gamepad の校正と軸の換算） |
| ボード定義・メニュー・生成物 | `test_board_layer.py`、`test_*_menu.py`、`test_hardware_options.py`、`test_toolchain_platform.py`、`test_ch32rv_recipes.py`、`test_weact_boards.py`、`test_uiapduino_board.py`、`test_version_macros.py` など |
| device-data と variant | `test_adc_instances.py`、`test_default_route_pads.py`、`test_exti_lines.py`、`test_clock_prescaler.py`、`test_peripheral_table.py`、`test_pioc_inc.py` など |
| 実機の試験の道具 | `test_bench_place.py`、`test_coverage_report.py`、`test_hw_profiles.py`、`test_run_hardware_*.py`、`test_workspace.py`（通常の収集範囲、実機用ディレクトリが走らないこと） |
| 保守の道具と文書 | `test_maintenance_tools.py`、`test_prepare_release.py`、`test_doc_links.py`、`test_udev_rules.py` |

PC で動かす試験は、コアの API の実機での動作の保証とは別です。UART の割り込み、受信バッファの容量、USB の転送と列挙、ADC、配線は実機の試験で確かめます。
純粋な Python の検査の隣に物理ボード用のスケッチを置きません。

[printf と浮動小数を確かめた記録](printf-float-checks.ja.md) は、書式化・読み取り・時刻の関数を大きな件数で突き合わせた記録です。
