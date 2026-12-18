# Core bring-up without UART

[日本語](README.ja.md)

A diagnostic for native Linux, run explicitly, that does not use the old tests. Normal pytest / CI never touches hardware through it.
It connects only over a LinkE's RVSWD and does not use UART. This diagnostic does not vouch for the OEP route.

The contracts checked are .data/.bss initialisation, global constructors, reaching setup/loop, DMSEQ's request R and its answer, and the progress of millis/micros/delay/delayMicroseconds.
The time API is a coarse self-check against the same DUT's time base, not a guarantee of frequency accuracy or of an independent time reference.
GPIO, external interrupts, timer peripherals, ADC, UART and USB are out of scope.

## Running

Fetch the pinned dependencies and have arduino-cli on PATH.

```sh
uv run --no-project python tools/index/fetch_tools.py --tool ch32rv
uv run --no-project python tools/index/fetch_tools.py --tool ch32rv-toolchain
```

It builds the work tree's core in an isolated Arduino user/data/downloads. The default is compile only, without opening a probe. Give a new directory as output.

```sh
uv run --no-project python tools/diagnostics/core-bringup/run.py \
  --chip CH32V205RCT6 --out work/bringup-build-v205
```

Only to rewrite hardware, give --execute and a unique serial: selector.
CH32X315MCU6 uses the same entry with other --chip / --probe / --out.

```sh
uv run --no-project python tools/diagnostics/core-bringup/run.py \
  --chip CH32V205RCT6 --probe serial:<ID> \
  --out work/bringup-v205 --execute
```

The selector is a local value; no real unit ID is stored in shared sources.
Do not operate the same probe/DUT from other tools during the diagnostic.
Concurrent runs of this entry are excluded per selector, but exclusion against other applications for the whole procedure is not guaranteed.

## Backup and restore

Before writing, it checks SKU/verified, the writable capacity and read/write protection, and backs up the whole flash.
V205 is 256 KiB. X315 backs up its physical 480 KiB, but writes are limited to the zero-wait 192 KiB.
The erased pattern is 0xffffffff on V205 and 0xe339e339 on X315.
Everything up to the last non-blank byte is the restore prefix; if there is non-blank data beyond the writable area, it cannot be restored, so it stops before writing the diagnostic firmware.

Whether the run succeeds or not, after a write attempt finally does a chip erase and restores the prefix, re-reads the whole capacity and compares byte by byte, and checks that the option raw and UID match.
It never hands the whole capacity to flash as is to get around X315's write limit.
A forced kill or power loss cannot guarantee finally's restore.

Results, compile/command/console logs, the ELF, the original flash, the restore prefix and the re-read flash are saved to the output.
Unless result.json's restored is true, run no further tests; keep the saved backup and recover.
These unit details and binaries are not in Git. Probe firmware and option/protection settings are not changed.
