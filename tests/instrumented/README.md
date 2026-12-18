# instrumented

[日本語](README.ja.md)

Contracts that need the DUT plus outside stimulus, waveform capture or voltage measurement.
Each case has a directory (`uart/`, `gpio/`, `spi/`, `wire/`, `signals/`, `system/`, `usb/`, `power/` and others) whose tests drive lines from the probe, capture them and have WireSkein judge them. The tests where the DUT reads back its own pins and registers (`selfcheck/`, `selfbus/`, `selfsys/`, `selfapi/`, `selfexti/`) are here too. The target comes from the address and records described in the [README](../README.md); run them through its entry points.
The cases of the bundled libraries are described in [Library tests](LIBRARIES.ja.md) (Japanese).
