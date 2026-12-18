# ADR-0009: ArduinoCore-API 1.5.2 is kept as a pinned copy

[日本語](0009-arduinocore-api-import.ja.md)

- Status: Accepted

## Decision

ArduinoCore-API 1.5.2's `api/` tree is kept in `cores/arduino/api/`. The upstream commit and each file's hash are
recorded in `vendor/arduino-core-api.lock.toml`, and apart from the recorded patches the files match upstream.

## Reasons

A submodule or a symlink out of the repository needs extra steps in one of the GitHub archive, the Board Manager,
Windows or offline builds. A pinned copy makes both the clone and the release archive self-contained, and the match with
upstream can be checked by hash.

This directory is LGPL-2.1-or-later; its licence boundary is kept apart from the project's own MIT code. An upstream
update changes the lock and the copy in the same change.
