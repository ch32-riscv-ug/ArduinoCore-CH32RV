# Logging (log_e to log_v)

[日本語](logging.ja.md)

The core and the bundled libraries can log why something failed. It is not for everyday use: when you look into why
something does not work, raise **Tools > Core Debug Level** and upload. The macros and the menu are arduino-esp32's.

```
[   500][E][HardwareSerial.cpp:724] begin(): Serial2: 10 baud is out of reach (549 .. 4500000)
[   512][I][MySketch.ino:7] setup(): sketch info 42
```

The form is `[ms since start][level][file:line] function(): message`.

## Levels (Core Debug Level)

| Item | What it prints |
|---|---|
| None (default) | Nothing. All the logging code goes; the size is the same to the byte as without it |
| Error | `log_e` |
| Warn | `log_e`, `log_w` |
| Info | the above and `log_i` |
| Debug | the above and `log_d` |
| Verbose | everything (`log_v` too) |

A sketch prints with the same macros (`log_i("value %d", n);`). The format is `printf`'s.

## Where it goes

To **the Serial-like port that was `begin()`-ed last**: Serial, Serial1 and on, SerialUSB, SerialDMSeq, SerialSDI or
SerialDMDATA.

- To pin it to one port, `Serial1.setDebugOutput(true);`. Beginning another port later does not change it.
  `setDebugOutput(false)` stops the log on that port.
- While no port has been begun, and after the port it goes to is `end()`-ed, the log goes nowhere.
- A port whose `begin()` failed does not become the output. The log of that failure goes to a port opened before it.

## Cost and cautions

- Error or above brings in printf's formatting: about 2.6-2.8 KB of flash more (V003, V203). If the sketch already uses
  `printf`, this part does not grow. Each log site is about 50 bytes. On a small chip such as V003, set it back to None
  once done.
- The log is written with the port's ordinary `write()`, so it waits as long as a write to that port does. Do not log
  from an interrupt.
