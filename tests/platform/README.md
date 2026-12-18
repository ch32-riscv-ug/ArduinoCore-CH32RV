# platform

[日本語](README.ja.md)

Contract checks of sources, generated files and compiles that need no hardware.
The entry point today is test_source_locks.py, which checks the list and hashes of pinned sources offline.
It does not vouch for upstream provenance, API compatibility, compiling for CH32 or behaviour on hardware.

A check that needs the toolchain states that it does.
Checking generated files and normal tests leave the repository unchanged; builds go to an isolated work area.
