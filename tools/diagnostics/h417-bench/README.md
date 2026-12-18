# H417 experiment tools

[日本語](README.ja.md)

Tools for running uploads and recovery on the CH32H417 evaluation board with SS plugged in. Usage and cautions are in [Uploading and recovery on the CH32H417 evaluation board](../../../docs/dev/h417-bench.md).

| File | Contents |
|---|---|
| `UsbFallback.h` | Copied into experiment sketches. Moves to FS when SS does not get configured. UART / CDC commands `p` / `f` / `s` |
| `dfu.py` | Moves from the DFU runtime (DETACH) into DFU mode and writes a `.bin`. `uv run --no-project --with pyusb --with libusb-package python dfu.py <bin> [interface]` |
| `uart.py` | Sends one `UsbFallback.h` command and prints the answer. `python3 uart.py /dev/ttyACM8 p` |
| `ram_restart.sh` | Rewrites a crashed app's function in RAM to "just return 0", then restarts skipping the copy |
