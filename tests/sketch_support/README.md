# sketch_support

[日本語](README.ja.md)

The sketches of the hardware tests, one directory per case. run_hardware.py stages them into the run's out directory. No .ino sits beside the Python tests, so collecting tests never starts an upload.

`common/bench_console.h` is the test sketches' console (run_hardware.py places it beside every sketch). SerialDMSeq by default; when the build names `CONSOLE_UART_RX` / `CONSOLE_UART_TX` (the probe's UART lines `<port>.tx` / `.rx`, for cases that leave the USARTs alone) it is Serial on those pins and the monitor reads the probe's UART, because the DMSeq monitor reads the debug wire all the time and puts noise on the line beside it (such as V407's DAC on PA4). A sketch prints READY, waits for a command, starts on it and ends safely.

Every sketch (except console/, whose output is itself the subject of the test) prints one line `STARTUP <getResetReasonName()>` at start-up,
so that a DUT reset in the middle of a test is reported as "the DUT restarted" rather than "nothing on the line".
run_hardware.py reads the dut.log of a failed case; if STARTUP appears after the first line of a test's log, the error starts with
`the DUT restarted (<test>: <reason>)`, and result.json's `restarted` keeps it. A STARTUP on the first line is the start-up
picked up when the console opened and is not counted. Tests that reset on purpose (system, flash) are not disturbed: it is added only when they fail.
