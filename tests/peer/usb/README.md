# peer/usb — USB tests against an ESP32-S3 / P4, an RP2040 and a CH32RV

[日本語](README.ja.md)

The sketches live in tests/sketch_support as the convention says, and run_hardware.py lays them out in the case's work directory as `peer_s3/`, `peer_pico/` or `peer_ch32rv/` (pytest-embedded-arduino-cli's peer layout). Which one is used follows from the bench record (records' usb.to): `esp32-s3` gives the S3, `rp2040` the Pico ("An RP2040 (Pico) as peer" below), `ch32rv` another CH32RV board ("Another CH32RV board as peer" below).
With `esp32-p4` the P4 runs the same sketch as the S3 with sketch.yaml's p4 setting (its OTG HS port) and connects to the DUT's USBHS at high speed (in host cases the DUT starts with `CH32RV_USB_HOST_PORT_HIGH_SPEED`).

The DUT's (CH32's) USB port goes to the ESP32-S3's USB OTG port, and each role is tested as its own case ("USB peer plan" in the [test plan](../../TEST_PLAN.md)). The S3 side is an independent implementation (EspUsbHost is ESP-IDF's USB host, EspUsbDevice runs TinyUSB on the S3's OTG), so passing is a check of interoperability.

| Case | DUT's role | DUT sketch (sketch_support/) | Peer (sketch_support/usb_peer/) | What is checked |
|---|---|---|---|---|
| usb-peer | device | usb_contracts | device/peer_s3 (EspUsbHost) | Enumeration, CDC (round trip, 2000 bytes, baud rate), keyboard, vendor HID, LEDs, MIDI, reconnect, DFU_DETACH → factory ISP → back |
| usb-peer-classes | device | usb_classes | device/peer_s3 | Vendor bulk and requests (the FIFO path and the `onRxData()` + `writeDirect()` path, `setInterfaceProtocol()`'s subclass), endpoint halts and their clearing, ACKs lost on the wire (Pico only: the last packet of an answer, the data and the status of a request OUT, bulk OUT), MSC (INQUIRY, capacity, block reads and writes, file reads and writes on FAT), CCID (ATR, APDU) |
| usb-peer-media | device | usb_media (the camera isochronous) | device/peer_s3, device/peer_ch32rv (a `PEER_MEDIA` build) | Speaker (sums match), camera (pattern), microphone (sequence) |
| usb-peer-net | device | usb_net | device/peer_s3, device/peer_ch32rv | NCM frame round trips |
| usb-peer-fs | device | usb_fs (the FS library, a sparse 128-block RAM disk) | device/peer_s3 | The S3 (ESP-IDF's FAT) reads a volume FatFS formatted and wrote, and the DUT reads files the S3 wrote. Directories and files with long names, rewriting in place. 2 round trips |
| usb-peer-host | host | usb_peer_host | host_hid/peer_s3 (EspUsbDevice: HID, CDC, MSC) | Enumeration and strings, CDC, keyboard, mouse, consumer, LEDs, vendor HID, MSC |
| usb-peer-host-classes | host | usb_peer_host | host_classes/peer_s3 (EspUsbDevice: MIDI, vendor, CCID) | MIDI, vendor bulk and requests, writes after one cut short by its timeout, endpoint halts and their clearing, CCID |
| usb-peer-input | device | usb_input (NKRO keyboard, mouse, gamepad, consumer, system, custom HID, 2 CDC ports) | device/peer_pico, device/peer_s3, device/peer_ch32rv | The bytes of each HID report and their release, telling the 2 ports apart, line coding and DTR/RTS events per port, not sending while DTR is down |
| usb-peer-power | device | usb_contracts | device/peer_ch32rv (only a CH32RV host can suspend) | The DUT sleeping on the host's suspend and whether remote wakeup was enabled before, CDC after resume, the port coming back on the DUT's remote wakeup (refused on a running bus) |
| usb-peer-host-input | host | usb_peer_host | host_input/peer_pico, host_input/peer_s3 (P4 only), host_input/peer_ch32rv (2 HIDs, 2 CDC ports) | Gamepad, system control, report descriptors, raw HID input, GET/SET_REPORT and Feature, SET_PROTOCOL, lock state and layout, CDC's 2 ports with line coding and control lines, the peer leaving and returning |
| usb-peer-host-storage | host | usb_peer_host | host_storage/peer_pico, host_storage/peer_ch32rv (MSC with 2 LUNs, MIDI, vendor, CCID; no S3 version) | MSC LUNs and a medium not ready (02/3A/00), MIDI CC, PC, pitch bend and SysEx round trips, vendor request OUT, CCID state, Escape, power off and card insertion notices |
| usb-peer-host-net | host | usb_peer_host (`USB_HOST_NET`) | host_net/peer_s3 (S3 / P4), host_net/peer_ch32rv (skipped with a Pico, which has no NCM device) | `networkOpen()` (NTB size, `SET_INTERFACE`, the MAC from the device's string), NETWORK_CONNECTION, raw frame round trips (1 and 20 in a row) |
| usb-peer-host-media | host | usb_peer_host (`USB_HOST_AUDIO`) | host_media/peer_s3 (S3 / P4), host_media/peer_ch32rv (skipped with a Pico) | `getAudioStreams()`, recording (the peer counts) and playback (the peer checks the DUT's count) for 1 second each, the Feature Unit's mute and volume, a UVC camera (YUY2, 160×120, 15 fps) for 2 seconds |
| usb-peer-host-power | host | usb_peer_host | host_hid/peer_pico, host_hid/peer_s3 (P4), host_hid/peer_ch32rv | Root port suspend (the peer sleeps, and whether remote wakeup was enabled before), CDC after resume, the port coming back on the peer's remote wakeup and `onRemoteWakeup()` arriving |

Division of work between peers: the Pico covers everything except isochronous, in both roles. The S3 covers checks against a different stack, and isochronous (usb-peer-media). The DUT paired with the S3 is an X035C8T6 with a host (x035c8t6-s3). host-input needs 6 IN endpoints: the ESP32-P4's high-speed controller has 7, the S3 4, so its ESP version (host_input/peer_s3) runs on the P4 only; its HID interface has no interrupt OUT endpoint, and the output report goes by SET_REPORT. host-storage has no ESP version (EspUsbDevice's MSC has one LUN).

Some tests take a shape that fits the S3's constraints; see "ESP32-S3 behaviour" below and each test's docstring.

The host side (usb-peer-host*) needs a DUT with a host. Of CH32X035, only R8T6 / C8T6 / G8U6 / G8R6 have one; the F8U6 on the WeAct board does not (`begin()` gives `Unsupported`). It also works on the USBFS of V20x / V30x.
X035's factory ISP VID is 4348 or 1a86 depending on the unit, and the tests accept both.

## An RP2040 (Pico) as peer

Connect a Pico to the same OEP probe as the DUT and write `usb: {to: rp2040, port: <the Pico's port name>}` in the record (`bench_record.py set <DUT's port> --usb rp2040,port=pico`).

- **Upload and console:** the Pico is written over SWD, and its console is SEGGER RTT (the RTT Stream library). Both are handled by oep-client-python's pytest plugin (`oep_client.pytest_plugin`). Uploading is pytest-embedded-arduino-cli's upload hook: with an fqbn of `rp2040:` and a port of `oep://`, the build's ELF is written over SWD. run_hardware passes the Pico's port in `TEST_SERIAL_PORT_PEER_PICO`.
- **Cases and line prefixes:** the Pico sketches have the same commands as the S3's, and the tests are the same. Only the answer prefix differs: `P ` as host and `PD ` as device (the S3 uses `S3 ` / `S3D `). The tests tell them apart with `device_peer.Peer` / `host_peer.Peer`.
  - Device-role names take the S3's shape with other names (`Pico peer hid` / `Pico peer classes`, manufacturer `ch32rv-tests`).
  - The VID is Adafruit TinyUSB's default, 239a.
- **Cases not run:** usb-peer-media. The RP2040 host driver has no isochronous transfers.
- **TinyUSB:** the Pico side does not work with the Adafruit TinyUSB 3.8.0 bundled with arduino-pico (6.5.0) as it is. run_hardware makes a copy in its cache of the pinned 3.8.0 archive with `sketch_support/usb_peer/pico/adafruit-tinyusb-3.8.0.patch` applied, and points the peer's sketch.yaml `- TINYUSB` line at it (replaced by `- dir:`). The patch:
  - Makes the host's enumeration buffer 1024 (usb_contracts' configuration descriptor is 302 bytes), enables `tuh_edpt_xfer()`, and gives the host two CDC interfaces.
  - Keeps the MSC host from stopping on a failed transfer: the failed stage ends with a failed CSW, and during enumeration it goes back to TEST UNIT READY.
  - Makes `hcd_edpt_clear_stall()` set the data toggle back to DATA0 instead of a panic.
  - The Adafruit TinyUSB version follows the one arduino-pico bundles (the same content as the device-side TinyUSB inside libpico.a); another version fails the link with "multiple definition". When arduino-pico raises its bundled version, the patch is reviewed.

### TinyUSB (Pico) behaviour

Kept to tell it apart from DUT bugs. When Adafruit TinyUSB is upgraded, check whether these are fixed and whether the workarounds can go.

- **The MSC host does not look at transfer results.** Even with the data stage STALLed it goes to read the CSW, and when it receives none it completes with the previous command's CSW (success). The CBW tag is the same every time. The Pico sketch clears the signature of the CSW it has read, and fails when no CSW arrives next.
- **The MSC host repeats TEST UNIT READY until the medium is ready and does not raise `tuh_mount_cb`.** The Pico sketch normally prints CONNECTED from `tuh_mount_cb`, and prints it itself when it has not come 1 second after being configured (`tuh_mounted()`). Right after configuration each driver sends its own control requests (GET_MAX_LUN, SET_LINE_CODING); interleaving the sketch's requests then got the driver's request refused as "busy" and it stopped silently (MSC never mounted, 1 in 8).
- **`tuh_umount_cb` comes only for a device that got `tuh_mount_cb`.** A device whose MSC has no medium never gets either, so its departure raised no callback (and the next device on the port was not announced). The Pico sketch also prints DISCONNECTED when the device it announced is no longer `tuh_connected()`.
- **The `*_sync` descriptor fetches have no timeout.** When the device left midway, they could wait forever. Every request of the Pico sketch has a timeout.
- **The host's classes do not recover a STALLed endpoint (upstream too).** `hcd_edpt_clear_stall()` panics and `hcd_edpt_close()` does nothing, so opening the endpoint again leaves the data toggle as it was. For the vendor endpoints the Pico sketch sends CLEAR_FEATURE and calls the patched `hcd_edpt_clear_stall()` (`vhalt`). For MSC the order is to reconnect by restarting the DUT (after usb-peer-classes' pull).
- **The device's vendor class does not receive again after its OUT was halted.** The halt drops the transfer that waits, and after the clear nothing is received until the next `tud_vendor_read()`. The host_classes sketch calls `tud_vendor_read()` with no data waiting too.
- **Lost ACKs are made at the controller's registers (`vlost`, `vtwice`, `vbtwice`).** TinyUSB has no call for them. With the stack's interrupt off, the Pico sketch runs the packets itself: an IN of the isochronous type takes the data and sends no ACK, and an OUT sent twice with the same data PID is what a host sends when it did not see the device's ACK.
- **SdFat 2.3.1 (bundled with arduino-pico) has FAT12 turned off (`FAT12_SUPPORT 0`).** The DUT's RAM disk is FAT12, so the Pico sketch has its own small FAT12 / FAT16 that reads and writes only 8.3 names in the root (`peer_fat.h`).
- **arduino-pico's device enumerates with CDC alone before `setup()`.** The Pico sketch adds its interfaces, then disconnects and reconnects. In host_classes it drops CDC (`clearConfiguration()`) to match the S3's configuration.
- **RTTStream's `printf` writes hex in upper case.** Lines are made with `vsnprintf`.
- **arduino-pico's Adafruit TinyUSB runs USB processing (`tud_task()`) from an interrupt,** only when `__usb_mutex` can be taken, and the class APIs (`tud_midi_*`, `tud_vendor_*`, `Serial`, HID sends) do not take it themselves. When the interrupt comes while `loop()` is inside a FIFO, it waits 1 second for the FIFO's lock (it happens at every bus reset); meanwhile it cannot answer the host, and the DUT's host gave up enumerating. The device-role sketches wrap their TinyUSB calls in `UsbLock` and call `TinyUSB_Device_Task()` at the end of `loop()`.

## Another CH32RV board as peer

Connect the DUT's USB port to a port of another CH32RV board and write `usb: {to: ch32rv, port: <peer's address>, controller: <peer's port>}` in the record ([Records in the probe's memo area](../../RECORDS.md) §4.3). A pair of our own boards, for driving every feature from both sides ("The peer's role" in TEST_PLAN). No CH32RV pair is wired on the bench, so what is checked goes as far as the build and the unit test (tests/unit/test_usb_peer_ch32rv.py).

- **Upload and console:** the peer is handled like the DUT. run_hardware places in `peer_ch32rv/` the peer board's fqbn and the chip's sketch.yaml (port_config source dmseq) and a build_opt.h choosing the peer's port (`PEER_USB_HOST_PORT` or `PEER_USB_CONTROLLER`), and passes the peer's address in `TEST_SERIAL_PORT_PEER_CH32RV`. pytest-embedded-arduino-cli runs the peer's port through the platform's monitor (ch32rv) too, and uploading is arduino-cli upload. Nothing is added to oep-client's plugin. When the DUT and the peer are on different ports of the same OEP probe, two monitors use one probe.
- **Line prefixes:** `C ` as host (device cases), `CD ` as device (host cases). The commands are the Pico's and the tests are the same (`ch32rv` in `device_peer.Peer` / `host_peer.IDENTITY`). As device, the VID is CH32RVUsbDevice's default 1209 and the names are `CH32RV peer hid` and so on.
- **Sketches:** device/peer_ch32rv (CH32RVUsbHost); peer_ch32rv of host_hid, host_classes, host_input, host_storage, host_net and host_media (CH32RVUsbDevice). For device/peer_ch32rv's FAT, run_hardware places the Pico's `peer_fat.h` beside it (FAT kept in RAM up to 4 sectors: `PEER_FAT_SECTORS`).
- **Speed:** when the record fixes the ports on both sides, the test expects the slower one's speed (`usb_link_speed`; SS to SS is 3, bcdUSB 3.20).

Worked around because of the peer chip's size:

| What | Where | Handling |
|---|---|---|
| RAM (20 KB on X035) | the peer chip | The MSC RAM disk keeps only the blocks written (up to 4 blocks over 2 LUNs) |
| flash (about 63 KB for usb-peer-media's peer) | the peer chip | run_hardware asks for the `PEER_MEDIA` build in that case only. It does not fit a 64 KB chip |

## A hub in between

When the record's peer shape has `hub` (`fs` / `hs-stt` / `hs-mtt`, [Records in the probe's memo area](../../RECORDS.md) §4.3), host cases send the DUT `where <address>` after enumeration and check that the peer is behind a hub of that speed (`host_peer.check_path`). An FS peer (a Pico) behind an HS hub is reached with split transactions (second-generation USBHS host). Without `hub`, they check that the peer is directly on the root port.

## Wiring and settings

- The DUT's USB (D+ / D- / GND) to the S3's USB OTG port. No VBUS (DUT and S3 are each powered).
- The S3 is controlled over UART0 (the board's USB serial), found by the `serial` or `mac` of the record's `usb` (RECORDS §4.3).
- The S3's core and libraries are pinned in sketch.yaml (esp32 4.0.0, EspUsbHost 2.11.1, EspUsbDevice 3.4.0). run_hardware.py keeps Arduino's data / downloads in `~/.cache/ch32rv-core-bench/arduino`, so the ESP32 toolchain is not fetched again on every run (~/.arduino15 is not touched).

## ESP32-S3 behaviour

Odd behaviour on the S3 side found in peer tests, kept to tell it apart from DUT bugs. The EspUsbHost and EspUsbDevice items were found with earlier versions (EspUsbHost 2.10.0, EspUsbDevice 2.6.0); whether each changed in the current versions has not been checked item by item. When upgrading, check whether they are fixed and whether the workarounds can go.

### The ESP32-S3 itself

- **Right after uploading or starting, the built-in USB Serial/JTAG appears on the OTG port.** The S3 shares one USB PHY between the built-in USB Serial/JTAG (303a:1001, product "USB JTAG/serial debug unit") and OTG; at start the JTAG side connects and switches to OTG when the sketch's USB starts. With the DUT as host, 303a:1001 connects first, disconnects at once, and then the S3's device connects. The tests wait for the VID / PID they want.
- **Opening UART0 (the board's USB serial) may reset the S3.** The DTR / RTS for automatic upload are wired to EN and BOOT, so depending on the line states when opening the port it restarts, which the DUT sees as a disconnect and reconnect. When sending commands to the S3 by hand, drop DTR and RTS before opening.

### EspUsbHost (S3 as host: usb-peer / -classes / -media / -net)

- **Only 8 host channels.** Opening usb_contracts' CDC, HID and MIDI leaves none for NCM, so NCM is the separate usb_net case.
- **It never reads bulk UVC.** `videoStart()` returns true but never fetches IN (payloads=0). Isochronous arrives, so usb-peer-media's camera is built isochronous (build_opt.h). Bulk is checked by the PC host tests.
- **Two isochronous streams at once drop packets** (microphone in + speaker out, microphone + camera), and there is no `audioInputStop()`, so a started microphone cannot be stopped. usb-peer-media runs them one at a time: speaker → camera → microphone.
- **It does not fetch microphone input every frame.** 32 kHz 16-bit mono (64 bytes per ms) comes to about 46 KB/s. The DUT's writes are not refused (it sends what the host fetches), so the test judges only that the sequence never breaks, and records the rate.
- **`audioSend()` (push) drops what it cannot send.** It takes data without waiting and what is late goes missing. `onAudioOutputRequest()` (pull, filling a shortfall with silence) loses nothing, so the test uses it and checks that the sums match and at least the amount sent arrived.
- **`sendHIDVendorOutput()` takes the data's first byte as the report ID.** CH32RVUsbHost passes the ID as a separate argument, so the data looks shifted by one byte.

### EspUsbDevice (S3 as device: usb-peer-host / -classes)

- **At most 4 IN endpoints.** HID, CDC, MSC, MIDI, vendor and CCID cannot all be exposed at once, so the S3's device configuration is split into host_hid and host_classes.
- **`sendHidReport()` (the mouse's `move()` and so on) does not use timeoutMs.** If the previous report has not been taken by the host yet, it returns false at once without waiting. Sending "press → release" back to back always fails the second, so the S3 sketch retries every keyboard, mouse and consumer report until taken (up to 500 ms). The keyboard's `write()` waits only 5 ms between keys, so it fails midway when the host is slow to fetch (it happened on hardware).
- **A RAM disk's `attach()` does not mark the medium present.** `attach()` of `EspUsbDeviceMscRamDisk` / `EspUsbDeviceMscFatRamDisk` only installs the read and write callbacks and does not call `mediaPresent(true)` (`EspUsbDeviceMscFirmwareDisk` does). As it is, TEST UNIT READY keeps failing and TinyUSB's MSC host retries without limit, so nothing of that device, HID and CDC included, gets mounted. The S3 sketch calls `msc.mediaPresent(true)` and `msc.isWritable(true)`.
- **`keyboard.ledState()` returns a struct.** The LED bits are `.leds`. Printing it as is with `%u` mixes in flags such as Num Lock (65795 for 3).
