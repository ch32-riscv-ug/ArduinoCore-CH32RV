# HID Serial (the convention)

[日本語](hid-serial.ja.md)

A convention for passing a stream of bytes over HID feature reports, with no driver. It is for people writing a tool on the
PC; to use it from a sketch, [CH32RVSoftUsbDevice](../../libraries/CH32RVSoftUsbDevice/README.md) is all you need.
 The host sees one HID report and
nothing else: whether the device runs USB in software or has a USB peripheral does not matter to it. What speaks it
today is [SerialSoftUSB](../../libraries/CH32RVSoftUsbDevice/README.md) (low-speed USB on the GPIOs of CH32V003 / V00x).

## Finding the device

- An interface whose HID report descriptor holds usage page `0xFF32` (`06 32 ff`) and usage `0x52` (`09 52`). Not by
  VID:PID: each device carries its own ID (SerialSoftUSB takes it in `begin(vid, pid)`; the default is pid.codes'
  test ID `1209:0001`).
- The report is one 64-byte feature report (no report ID).

## Frames

The host polls with SET_REPORT (its frame) then GET_REPORT (the device's). Both ways the same layout:

| Byte | What |
|---|---|
| 0 | bit 6 D (bytes were dropped before this payload), bit 5 S (this frame's sequence bit), bit 4 A (the sequence bit of the last frame taken from the other side), bit 3 SYN (the device started, until the host's first acknowledgement), bit 2 CMD (the payload is a command, not data). Other bits 0 |
| 1 | payload length, 0..59 |
| 2 | the device's receive room (how much the host's next frame may carry); 0 from the host |
| 3-61 | payload (0 past the length) |
| 62-63 | CRC-16 (USB's: polynomial 0x8005 reflected, 0xA001, initial 0xFFFF, inverted at the end) over bytes 0-61, low byte first |

## Rules

- The device's frame stays the same until a SET acknowledges it (the SET's A equals the frame's S): a GET can be
  repeated.
- A SET is the only step: its A acknowledges, its payload is taken when its S is new (a SET sent again is a duplicate
  and dropped), and always whole (the host sends no more than the room).
- A SET with a bad CRC is dropped; the host sends it again when A does not move. A GET with a bad CRC is dropped by the
  host, which GETs again.
- With nothing to send, the device posts a frame of length 0.
- At the start (its first GET with a good CRC) the host sets its S to the opposite of the device's A, and its A to
  the opposite of the device's S (the posted frame is taken as new). It does the same again on a frame with SYN (the device restarted).
- D says the device dropped bytes `write()` was given while no host was there.

A host's loop (pseudo-code; the same as `Link` in
[tests/instrumented/softusb/test_softusb.py](../../tests/instrumented/softusb/test_softusb.py)):

```text
f = GET();  s = !f.A;  a = !f.S                 # line up
loop:
    SET(flags = s<<5 | a<<4, payload = pending)  # pending: up to f.room bytes
    f = GET();  if the CRC is wrong: continue
    if f.S != a:  take(f.payload);  a = f.S      # a new frame
    if pending and f.A == s:  pending = the next bytes;  s ^= 1
```

## Commands (CMD)

A CMD frame's payload is a command, not data. It leaves the sequence bits as they are.

| Payload | Meaning |
|---|---|
| `B` | Enter the bootloader. The device restarts once the SET's status stage is acknowledged (or at the host's next request, if that acknowledgement was lost); SerialSoftUSB holds D- low about 10 ms, leaves 0xB007B007 at 0x20000780 and resets into the BOOT area ([CH32RVSoftUsbDevice](../../libraries/CH32RVSoftUsbDevice/README.md)) |

A host sends `B` once and waits for the device to leave and its bootloader to show up at the same position; it asks
again only if the device is still there after about a second.

## Host tools

- ch32rv's `monitor --source hid [--port VID:PID|<HID path>]`. Without `--port` it looks for the one device with the
  usage above. The path is hidapi's (`/dev/hidrawN` on Linux). `CH32RV_HID_STATS` prints the polls and failures,
  `CH32RV_HID_TRACE` the frames.
- In the IDE the device is the port `ch32rv-hid://<USB position>`, and its Serial Monitor reads and writes the HID serial.
- On Linux the hidraw node needs permission. ch32rv's udev rule (`doctor --emit-udev`) gives `uaccess` by the usage
  above, not by VID:PID. Where the hidraw node does not open (no rule), ch32rv detaches the HID interface from the
  kernel on the USB node and sends the same class control requests (the node needs permission); it then ends its loop
  on Ctrl-C / SIGTERM and gives the driver back before it exits. Killed by SIGKILL or the like, it leaves no hidraw
  node, and the device is not found until it is plugged in again.

## Speed (for reference)

On the UIAPduino (SerialSoftUSB, low-speed USB, behind a PC's USB 2.0 hub's transaction translator): 13-15 KB/s one
way with the test's host, and with ch32rv's monitor 10-15 KB/s over the USB node and 10-14 KB/s over hidraw (opened by
the udev rule). A low-speed control transfer moves 8 bytes at a time: a frame takes about
1.6 ms by SET and 1.7 ms by GET.
