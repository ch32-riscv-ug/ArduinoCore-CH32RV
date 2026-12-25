# SavedSettings

[日本語](README.ja.md)

Keeps two settings, a name and an interval, in the internal flash and changes them over the serial terminal. No extra component is needed.

## Operation and expected result

Open the serial terminal at 115200 baud with a line ending (LF or CR). At the first start the sketch prints `defaults: ch32, 500 ms`.

| Line sent | What it does |
|---|---|
| `name bench` | saves the name, up to 15 characters |
| `interval 200` | saves the interval |
| `forget` | removes both |

After each line the sketch reads the settings back and prints them: `saved: bench, 200 ms`. Reset the board, and the same line comes back.

## API and changes

- `PREFERENCES_AREA(1024);` sets how much flash the values get. Leave it out for the default. The [library's README](../../README.md) has the defaults, and how to order the area beside `CH32RV_FLASH_STORE` areas.
- `begin("settings", true)` opens the namespace read only. It returns `false` while the namespace has no value.
- `getString(key, buffer, size)` copies the string and returns its length with the NUL. 0 means there is none, or it does not fit. A `String` version is there too.
- A put of the value that is there already writes nothing, so saving a form where little changed does not wear the flash.
- `clear()` removes the values of this namespace only.
- A power cut while saving leaves the settings as they were before.

## Before running

The generated `sketch.yaml` has the build profiles. See also the [build rules](../../../../docs/dev/examples-build-rules.md) and the [upload routes](../../../../docs/guide/upload-routes.md).
