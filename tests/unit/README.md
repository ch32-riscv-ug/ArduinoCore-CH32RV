# unit

[日本語](README.ja.md)

Checks that need no physical board. They are the default collection of `uv run --project tests --locked pytest -c tests/pyproject.toml`.

| Kind | Tests |
|---|---|
| Core parts compiled and run on the PC | `test_core_*.py` (formatting, float parsing, softfloat, strftime, strings, time, delivery, services), `test_print_number.py`, `test_callback.py`, `test_synckit.py`, `test_taskkit.py`, `fs/` (file systems and SD over SPI), `network/` (the network layers) |
| Example sketches run as PC C++ | `test_example_serial_receivers.py` (the UART receive examples: split and back-to-back input, overflow, checksum mismatch, timeout and time wrap-around), `test_example_inputs.py` (5 physical input examples: bounce, starting with a button held, time wrap-around, conversion to PWM, release and reconnect after an HID send fails, gamepad calibration and axis conversion) |
| Board definitions, menus, generated files | `test_board_layer.py`, `test_*_menu.py`, `test_hardware_options.py`, `test_toolchain_platform.py`, `test_ch32rv_recipes.py`, `test_weact_boards.py`, `test_uiapduino_board.py`, `test_version_macros.py` and others |
| device-data and variants | `test_adc_instances.py`, `test_default_route_pads.py`, `test_exti_lines.py`, `test_clock_prescaler.py`, `test_peripheral_table.py`, `test_pioc_inc.py` and others |
| Hardware test tooling | `test_bench_place.py`, `test_coverage_report.py`, `test_hw_profiles.py`, `test_run_hardware_*.py`, `test_workspace.py` (the default collection, and that hardware directories do not run) |
| Maintenance tools and docs | `test_maintenance_tools.py`, `test_prepare_release.py`, `test_doc_links.py`, `test_udev_rules.py` |

Tests run on the PC do not vouch for the core's API on hardware. UART interrupts, receive buffer capacity, USB transfers and enumeration, the ADC and wiring are checked by the hardware tests.
No sketch for a physical board sits next to pure Python checks.

[printf and floating point checks](printf-float-checks.md) records the large comparisons of the formatting, parsing and time functions.
