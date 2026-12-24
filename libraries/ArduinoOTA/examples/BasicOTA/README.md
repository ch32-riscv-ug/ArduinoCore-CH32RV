# BasicOTA

[日本語](README.ja.md)

An Ethernet board takes a new sketch over the network ([ArduinoOTA](../../README.md)). It shows up among the network ports in the Arduino IDE, and Upload replaces the sketch.

## What you need and the wiring

- A board with an Ethernet MAC (V208, V307 / V317, V407 / V467, H415 to H417), its RJ45 on a LAN with DHCP, and a PC on the same LAN.
- The serial monitor is `Serial` at 115200 baud.

## Operation and what to expect

1. Write this sketch with a probe or USB. The serial monitor prints `ready at <address>`.
2. In the Arduino IDE's Tools > Port, select `ch32rv-ota` among the network ports.
3. Press Upload and enter the password `secret`.

```text
ready at 192.168.1.81
upload starts
1024 / 48384
...
48384 / 48384
upload done
ready at 192.168.1.81
```

With arduino-cli: `arduino-cli upload -p ch32rv-ota://192.168.1.81 --protocol ch32rv-ota -b <FQBN> --upload-field password=secret`. A wrong password prints `upload failed (0)` and this sketch keeps running.

Keep ArduinoOTA in the sketch you upload. After a sketch without it, the next upload cannot come over the network.

## API and flow

| API | Use in this example |
|---|---|
| `ArduinoOTA.setHostname()` / `setPassword()` | The name in the port list, and the password an upload must give. |
| `ArduinoOTA.begin()` | Called after the network has started. |
| `ArduinoOTA.handle()` | Called from `loop()`. An upload moves one piece a call. |
| `onStart()` / `onProgress()` / `onEnd()` / `onError()` | Print the progress. After `onEnd()` the board restarts into the new sketch. |

Without a password, anyone on the LAN can upload. The image is not encrypted.
