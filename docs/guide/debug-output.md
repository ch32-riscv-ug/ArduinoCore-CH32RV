# Debug output

[日本語](debug-output.ja.md)

There are four ways to get text from a sketch to the PC. Besides `Serial` on the UART, three use the debug lines you already upload through.

## Which one to use

| Use | Wires | Direction | When |
|---|---|---|---|
| **`Serial`** | UART TX / RX | both ways | The usual choice. Works with or without a probe |
| **[`SerialDMSeq`](../../libraries/SerialDMSeq/README.md)** | the debug lines alone | both ways | When there are no pins for a UART. Tells you when something was lost or repeated |
| [`SerialSDI`](../../libraries/SerialSDI/README.md) | the debug lines alone | sketch → PC | The least RAM, for logs only (104 bytes for a sketch printing a number on V003; `SerialDMSeq` takes 160, `Serial` 196) |
| [`SerialDMDATA`](../../libraries/SerialDMDATA/README.md) | the debug lines alone | both ways | To read with ch32fun's minichlink. Does not notice loss or repeats |

On a chip with USB there is also `SerialUSB` ([Using USB](usb.md)).

```cpp
#include <SerialDMSeq.h>

void setup() {
  SerialDMSeq.begin(115200);   // the baud rate is ignored
  SerialDMSeq.println("hello");
}

void loop() { }
```

- The three on the debug lines share one path, so a sketch uses only one of them. Any of them works together with `Serial`.
- `setDebugOutput(true)` on any of these objects sends `printf()` and the core's log there, as `Serial.setDebugOutput(true)` does.

### When the PC is not reading

The three on the debug lines throw away what is written while nobody reads it. Closing the monitor does not stop the sketch.
They wait, as `Serial` does, only when a monitor is open and you write more than it can take. For the first second after `begin()` they keep the text, expecting a monitor to connect.

## Reading in the Serial Monitor

What you can read depends on the port chosen in Tools → Port.

| Port | What appears |
|---|---|
| A serial port (`COMx` or `/dev/ttyACM…` of a WCH-LinkE or USB-UART) | `Serial` only |
| `wchlink://…` (WCH-Link) | `Serial` (when wired to the Link's TX / RX) and what comes over the debug lines |
| `oep://…` (OEP probe) | `Serial` (when the probe has the UART wired) and what comes over the debug lines |

- With nothing chosen, the monitor finds what the sketch uses and shows it in one window.
- A line `[ch32rv monitor] auto: …` appears when it opens. It means the monitor has started.
- **`wchlink://` restarts the sketch every time it opens.** `oep://` does not; instead the text may take a few seconds to start.
- What you type goes to whichever path the latest output came from.
- With the monitor open you can upload and debug through the same probe. After an upload, the new sketch's output follows.
- It does not work while another tool, such as WCH-LinkUtility, has the probe open. Close that first.

### Choosing one source

The setting is Monitor Source, with the values `auto` (default), `uart`, `dmseq`, `sdi` and `dmdata`.

- **arduino-cli:** `arduino-cli monitor -p <port> --config source=dmseq`. In a sketch.yaml profile, put `source:` under `port_config:`.
- **VS Code:** [Arduino CLI Wrapper](https://marketplace.visualstudio.com/items?itemName=tanakamasayuki.vscode-arduino-cli-wrapper) offers a list for each port.
- **Arduino IDE 2:** cannot choose. `auto` is enough.

IDE 2 may remember an earlier setting for a port and keep using it ([arduino-ide#2988](https://github.com/arduino/arduino-ide/issues/2988)). If nothing appears any more, close the IDE and delete that port's entry from `pluggable-monitor-settings.json` in the IDE's settings folder (`C:\Users\<user name>\.arduinoIDE` on Windows).

Choosing `dmseq`, `sdi` or `dmdata` connects to the chip while it runs. Its clock may change (the window says `attaching may have changed the target clock`), and on V103 and V205 the sketch may misbehave. Reset the board when that happens. `auto` either restarts the sketch or reads without stopping it, so it is not affected.

### From the command line

```sh
arduino-cli monitor -p /dev/ttyACM0 --config baudrate=115200
arduino-cli monitor -p wchlink://<serial>
```

The numbers in `/dev/ttyACM0` and `COM7` change when things are plugged in again. In settings, use the `wchlink://…` or `oep://…` names that `arduino-cli board list` shows; those stay the same.

## When the text does not come

| Symptom | What to check |
|---|---|
| Garbled text | The monitor's baud rate against `Serial.begin()`. [Clock Source](board-menus.md#clock-source-clocksrc) set to `crystal` on a board whose crystal has another frequency |
| Nothing from `Serial` | TX and RX crossed, GND connected. The pins in use against the [USARTn menu](board-menus.md#usartn--i2cn--spin-pin_usart1-and-so-on) |
| Nothing from `SerialDMSeq` and the like | Whether the port is a `wchlink://` or `oep://` one. Whether the sketch uses the debug pins as GPIO |
| `waiting: another session holds the probe` appears | Something else, such as an upload or a debug session, is using the same probe. The monitor starts by itself when the probe is free |
| A line starting with `stopped:` appears and nothing follows | The monitor lost the probe or the port (unplugged, or no longer readable). Fix what the line says and open the monitor again |
| `warning: reading the UART only` | No permission on Linux. [Permissions on Linux](getting-started.md#permissions-on-linux) |
| "no permission: udev rules missing" in the port list | The same |

## WCH-LinkE's SDI forwarding

A WCH-LinkE can pass `SerialSDI`'s output on to its own serial port. This core's tools read it without that.
Forwarding is not recommended: while it is on, the Link's UART cannot be read, and every upload turns it off.
To use it, turn it on with `ch32rv monitor sdi on` and back with `ch32rv monitor sdi off` ([the SerialSDI README](../../libraries/SerialSDI/README.md)).

There is no SEGGER RTT, because the memory of a running CH32 cannot be read without stopping it.
