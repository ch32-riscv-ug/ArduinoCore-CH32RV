# Policy for third-party sources

[日本語](vendor-policy.ja.md)

## Principles

- No third-party source is downloaded during a normal build
- The directories / files taken in are limited by an allowlist
- The upstream URL, tag or commit, license and the hash of each file are recorded in a lock file
- The license boundary between upstream copies and the project's own code is explicit
- The verification tools reject local changes that are not recorded
- Neither a whole upstream nor the whole WCH EVT is copied for convenience

## What is pinned

| Lock | Subject | In this repository |
|---|---|---|
| `vendor/arduino-core-api.lock.toml` | ArduinoCore-API | `cores/arduino/api/` |
| `vendor/ch32-device-data.lock.toml` | ch32-device-data's consumer surface | Generated files only. The upstream tables are not copied |
| `vendor/fatfs.lock.toml` | FatFs R0.16 with the author's patches 1 and 2 (fixes for CVE-2026-6682 and others) | `libraries/FS/src/fatfs/`. Taken in and checked by `tools/vendor/vendor_fatfs.py`. The `ffconf.h` configuration and the disk glue are our own |
| `vendor/lwip.lock.toml` | An lwIP release (the parts used with NO_SYS and the raw API) | `lwip/`, `netif/` and `lwip-src/` under `libraries/Network/src/`. Taken in and checked by `tools/vendor/vendor_lwip.py` |
| `vendor/mbedtls.lock.toml` | A Mbed TLS 4.1 release (the parts used by the TLS 1.2 client) | `src/mbedtls/`, `src/psa/`, `src/tf-psa-crypto/`, `src/mbedtls-src/` and `extras/mbedtls-config-check/` under `libraries/NetworkClientSecure/`. Taken in and checked by `tools/vendor/vendor_mbedtls.py`. The two configuration headers are our own |

The lock file is the source of truth for versions and hashes. Values that change with every update are not copied into
this document.

## Patches

When an upstream copy needs a patch, the lock file records the file, the reason and the patch. Unrecorded direct edits
are not allowed. Patches are limited to cases where project-specific glue cannot replace them and they cannot go
upstream as they are.

## License

The root MIT License does not relicense third-party works. The distribution includes each work's license / notice, and
when redistributing a binary with additional conditions such as providing the source, a distribution route meeting
those conditions is provided.

Files whose terms of use cannot be confirmed are not taken in. This policy is not legal advice; it is a project rule
for keeping provenance and license conditions reviewable.
