# ADR-0008: Upload, discovery and monitor go through `ch32rv` alone

[日本語](0008-upload-strategy.ja.md)

- Status: Accepted

## Decision

`ch32rv` is bundled with the Board Manager package as one platform tool and handles:

- Writing through WCH-Link, the OEP probe and the supported bootloaders
- Arduino pluggable discovery
- Monitors for UART, SDI, RTT, DMSEQ and others
- Identifying the target chip and checking it against the requested target

`platform.txt` passes the exact part or the series to `--chip`. A target not in the tool's database fails with
`target-not-in-db` before the probe is opened; there is no fallback that writes to another chip found by
auto-detection.

## Reasons

Spreading each backend's CLI and differences into `platform.txt` scatters the contracts for writing, port selection,
monitors and safety checks. With one front end, the IDE and the CLI share the same target selection and errors.

Writing fails closed so that choosing an unsupported series does not write by mistake to another chip that happens to
be connected.

The adopted version and the per-host assets are defined by `tools/index/tools_ch32rv.json`.
