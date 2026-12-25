# ADR-0013: The bundled libraries and examples are limited

[日本語](0013-bundled-libraries.ja.md)

- Status: Accepted

## Decision

A library is bundled only when it does one of these:

1. Provides an API that is the de facto standard in Arduino
2. Exposes a CH32-specific core feature to users
3. Needs to arbitrate a hardware resource such as a timer with the core

General sensor and display drivers are not bundled.

USB (CH32RVUsbDevice / CH32RVUsbHost / CH32RVUsbPd) and the IP stack (Network / NetworkClientSecure) are bundled. They
use the core's services (run from `loop()` / `delay()`), the variant's generated data (clock enables, IRQ numbers) and
`ch32rv_registers.h` directly, so they fall under 2 and 3. The file system (`libraries/FS`, FatFs) is bundled too, so
that USB MSC and SD storage use the same API ([File system](../dev/filesystem.md)). HTTPClient, WebServer, HTTPUpdate,
ArduinoOTA and DNSServer give ESP32's de facto standard API over the IP stack, so they fall under 1 and are bundled.
Preferences is bundled for the same reason. It falls under 2 as well: the units, the place and the write steps of the
internal flash differ by series, and it uses the core's linker area.

The Arduino IDE lists the examples under libraries, so the core API's examples live in `libraries/CH32RV/examples/`.
Each bundled library has a README, examples and `keywords.txt`, and explains its own terms of use.

## Reasons

Bundling for convenience alone keeps growing the release size and what has to be maintained. Bundling only what is
specific to the hardware and the platform, and leaving general drivers to the Arduino Library Manager's ecosystem,
keeps the core's updates free of unrelated dependencies.
