# ADR-0007: `build.extra_flags` is reserved for users

[日本語](0007-user-build-option-injection.ja.md)

- Status: Accepted

## Decision

Neither the platform nor the generator sets `build.extra_flags`; it is only for users to inject with
`--build-property` or `boards.local.txt`. Defines and options the core needs go in properties of their own.

## Reasons

Arduino build properties are replaced on assignment. If the core's required values were mixed into
`build.extra_flags`, a user adding a single `-D` would drop them. Keeping the uses apart keeps both the users'
extensions and the platform's invariants.

## A sketch's `build_opt.h`

A `build_opt.h` in the sketch's folder is passed as compiler options to every C / C++ / assembler file of that build
(the sketch, the core and the libraries). arduino-cli has no such feature itself, so a pre-build hook in platform.txt
copies it into the build directory (creating an empty file when there is none) and the compiler reads it as an
`@file`. This is the same scheme as the ESP32 core. The compiler writes dependency files (`-MMD`), so later builds
rebuild only the files that changed. An `@file` is not in the dependencies, so the hook copies `build_opt.h` again only
when its contents differ from the last build (including when it was removed), and deletes the intermediate files of the
core, the libraries and the sketch so that everything is rebuilt with the new options.

- It is a property of its own (`build.opt.flags`), apart from `compiler.<lang>.extra_flags`, so that a user overriding
  those with `--build-property` does not lose `build_opt.h`.
- The hook is written per OS (bash on Linux / macOS, cmd on Windows), so the CI package install test
  (`tools/index/install_check.py`) checks on each of the three OSes that it reaches both the sketch and the core.

**Where it stands**: the core and the libraries are meant to work normally without `build_opt.h`. Peripheral choices are
made with the board menus and declarations in the sketch; `build_opt.h` is the way out for those who need to change a
value fixed at build time, such as a buffer size.
