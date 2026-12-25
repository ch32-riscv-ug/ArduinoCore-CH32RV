# BootCounter

[日本語](README.ja.md)

Counts how many times the board has started, in the internal flash. The smallest sketch that keeps a value across resets. No extra component is needed.

## Operation and expected result

Open the serial terminal at 115200 baud. The sketch prints `start 1` the first time, and one more after each reset: `start 2`, `start 3`. The count is still there after the power has been off.

## API and changes

- `begin("app")` opens a namespace. A key is looked up in it, so a library that uses Preferences with a namespace of its own cannot collide with the sketch.
- `getUInt(key, default)` returns the stored value, or the default when there is none.
- `putUInt(key, value)` stores it before it returns, and returns the number of bytes stored. 0 means it was not stored.
- `end()` closes the namespace.
- The sketch writes the flash once per start. The flash wears out (10K erases on some series), so do not put a counter in `loop()`. The [library's README](../../README.md) has how the erases are spread.

## Before running

The generated `sketch.yaml` has the build profiles. See also the [build rules](../../../../docs/dev/examples-build-rules.md) and the [upload routes](../../../../docs/guide/upload-routes.md).

The count also stays when the sketch is uploaded again, while Tools → Erase All Flash Before Sketch Upload is Disabled (the default).
