# ArduinoOTA

[日本語](README.ja.md)

A running sketch takes a new sketch over the network. The board shows up as a network port in the Arduino IDE and arduino-cli, and the usual Upload replaces the sketch. The API's names are those of `ArduinoOTA` in the ESP32 Arduino core. Receiving and checking is [Update](../Update/README.md)'s work. The code and the protocol are written for this core; nothing of ESP32's is included.

## Supported boards

Every board the Network library runs on (the series with an Ethernet MAC, USB NCM). The example is [BasicOTA](examples/BasicOTA/README.md).

## Usage

```cpp
#include <Network.h>
#include <ArduinoOTA.h>

void setup() {
  ETH.begin();
  ArduinoOTA.setHostname("bench-1");     // optional
  ArduinoOTA.setPassword("secret");      // optional
  ArduinoOTA.begin();
}

void loop() {
  ArduinoOTA.handle();
}
```

- `begin()`: starts listening. The sketch starts the network (`ETH.begin()` and the like) first. It does not wait for an address. `end()` stops it.
- `handle()`: call it often from `loop()`. One call handles at most one request, so the sketch's own work (and its watchdog) goes on during an upload. Long gaps between the calls make an upload slow.
- `setHostname(name)`: the name in the port list (up to 32 characters). Without it, the network's hostname; without that, `ch32rv`.
- `setPassword(password)`: an upload must give this password. Keep the text unchanged and alive (it is not copied).
- `setPort(port)`: the UDP port (3232 by default). Call it before `begin()`. The uploading tools use 3232.
- `setRebootOnSuccess(false)`: no restart after a good upload. The new sketch is installed when the sketch calls `Update.restart()` (or `CH32RV.restart()`).
- `setTimeout(ms)`: an upload is given up when nothing arrives for this long (10000 by default).
- `onStart()` / `onProgress(done, all)` / `onEnd()` / `onError(error)`: progress. `onEnd()` runs after the image is in and checked, before the restart. A sketch that runs a USB device calls `USBDevice.end()` there.
- `getCommand()`: always `U_FLASH`.

`onError()` gets one of these. In every case the sketch keeps running as it was.

| Value | Meaning |
|---|---|
| `OTA_AUTH_ERROR` | Wrong password |
| `OTA_BEGIN_ERROR` | The image is larger than `Update.capacity()` |
| `OTA_RECEIVE_ERROR` | A write failed, or the pieces stopped coming |
| `OTA_END_ERROR` | The received image did not pass its checks |

## Uploading

- Arduino IDE: the board appears under the network ports of Tools > Port. Select it and press Upload. For a sketch that set a password, the IDE asks for it.
- arduino-cli: `arduino-cli upload -p ch32rv-ota://<address> --protocol ch32rv-ota -b <FQBN> --upload-field password=<password> <sketch>`
- ch32rv: `ch32rv ota list` finds the boards that answer, and `ch32rv ota flash --device ch32rv-ota://<address> <file>` writes. The password goes in the environment variable `CH32RV_OTA_PASSWORD`.

The board must be on the PC's LAN (where a broadcast reaches). A network port has no serial monitor.

## Notes

- The largest image is `Update.capacity()` (flash − the running sketch). Keep a sketch that takes updates under half the flash. With Tools > Remote Update On, the limit and going back to the sketch before are as [Update](../Update/README.md#remote-update-updates-through-a-loader) says.
- If the new sketch does not run ArduinoOTA too, the next upload cannot come over the network (write it with a probe or USB).
- The uploading tool compares the chip the board answers with the image's name and refuses an image built for another chip before it writes. The board itself does not check.
- The password does not travel on the network (it signs the board's random number and the image's size and hashes). The image itself is not encrypted.
- Anyone on the LAN can upload to a sketch that sets no password.
- If the power fails during the install (the copy to the front), the sketch is left half written (a probe or the factory bootloader repairs it).

## Differences from ESP32

- The protocol differs. ESP32's `espota.py` cannot upload; the uploading side is ch32rv.
- Boards are found with a UDP broadcast, not mDNS. There is no `setMdnsEnabled()`.
- There is no `setPasswordHash()` (an MD5 of the password). The signature is SHA-256.
- There is no `setPartitionLabel()` and no file system upload (`U_SPIFFS`).

## Protocol

UDP, port 3232, little endian. The PC sends requests, the board answers each one, and the PC sends again what got no answer.

| Request (`"CHO1"` op tag …) | Answer (`"CHO1"` op\|0x80 tag status …) |
|---|---|
| 0 HELLO | capacity u32, flags u8 (bit 0: a password is set), hostname\0, `"<series>/<part>"`\0, start u32, limit u32, length u32, crc u32, state u8, rollback u8, window u8 |
| 1 BEGIN: size u32, crc u32, sha256[32], (mac[32]) | status 1 and a nonce[32] when a password is set and no mac came; otherwise status 0 and the next offset u32 |
| 2 DATA: offset u32, up to 1024 bytes | the next offset u32 (a piece that is not the next one is only answered) |
| 3 END | status 0: checked; the board restarts 300 ms later |

- status: 0 ok, 1 a password is needed, 2 wrong password, 3 bad request, 4 the write to flash or the image's check failed.
- mac is HMAC-SHA256(password, nonce | size | crc | sha256). crc is CRC-32/MPEG-2.
- HELLO is taken as a broadcast too. start is what an image file holds before the sketch (the Remote Update loader; 0 without), limit the most a sketch may be (0: not known), length and crc those of the running sketch (from start on), state Update's record (0 confirmed, 1 on trial, 0xFF neither), rollback 1 when the sketch before can be brought back, window the pieces the board takes at once (0: not said).

## Size

Against a sketch with only `ETH.begin()` (Update and UDP included).

| | V307 | H417 |
|---|---|---|
| Flash | +5.2 KB | +7.1 KB |
| Static RAM | +1.1 KB | +0.6 KB |
| Calling `setPassword()` adds | +1.8 KB, +184 B | +2.3 KB, +184 B |
