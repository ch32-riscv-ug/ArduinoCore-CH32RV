# Matching the API with EspUsbDevice v3

[日本語](usb-espusbdevice-v3.ja.md)

CH32RVUsbDevice's user API follows EspUsbDevice v3, ESP32's USB device library (the version without TinyUSB). The policy
is to follow whichever side is more correct; where this core was more correct, the ESP side made the fix (section 3).
Constraints of this core that come from hardware limits stay (section 2). `add*Listener()`, which adds event receivers,
follows this core's CH32RVUsbHost rather than ESP.

## 1. What is the same as v3

| Area | The shape followed |
|---|---|
| Device | The state is only `ready()` (no `mounted()`). `begin()` while started refuses with `AlreadyStarted`. Remote wakeup appears in the descriptors only when declared with `config.remoteWakeupSupported`, and `remoteWakeupEnabled()` tells whether it is enabled |
| Borrowed transfer types | `CH32RVUsbTransferSubmission`, `CH32RVUsbTransferResult`, `CH32RVUsbTransferStatus`, `CH32RVUsbTransferError`, `CH32RVUsbTransferTermination` |
| Vendor | `writeDirect()` returns a Submission and can choose the termination (ZLP). A borrowed array is always returned exactly once through `onDirectTxComplete()` (success, `BusReset`, `Stopped`, `Cancelled`). The receive `rxMode` (Stream / Callback / Borrowed / Disabled), `readDirect()`, `onDirectRxComplete()`, `maxDirectReceive()`, `cancelDirectTx()` / `cancelDirectRx()`. One borrowed transfer has no 65535-byte limit (`maxDirectTransfer()`). Print's `availableForWrite()` is the real free space. `actualBytes` for control requests |
| CDC and Vendor | A common base `CH32RVUsbDeviceBulkStream` (v3's EspUsbDeviceBulkStream) holds the FIFO, `onRx()` / `onRxData()` / `onTxComplete()`, borrowed transfers and cancellation, and CDC has the same. Borrowed transfers and the `onRxData()` handling are linked only into sketches that call them. `configure(CH32RVUsbBulkStreamConfig)` (rxCapacity / txCapacity / rxBuffer / txBuffer / streamTermination). `readCapacity()` / `writeCapacity()` per instance. `waitWritable()` refuses requests larger than the capacity. Vendor's default termination is Continue (no ZLP). CDC's `lineCoding()` returns by value |
| HID | System Control receives usages 0x81-0x83 and sends descriptor selectors 1..3. The gamepad hat has Null. GET_REPORT is answered, and HidVendor has `setFeatureReport()`. Composite descriptors Push / Pop per class. The boot-protocol mouse is 3 bytes. HidVendor refuses sends that are too long. SET_IDLE is kept per report ID (ID 0 for all) and the current input report is re-sent every period (counted from when the previous send finished; mouse movement is not re-sent). GET_IDLE per ID. HidVendor also returns the last input report sent on GET_REPORT |
| MIDI | A cable count out of range fails `begin()`. Sent cable and CIN are checked, and invalid received packets are counted by `receiveErrors()`. `availablePackets()` / `availableForWritePackets()`. `configure(CH32RVUsbMidiConfig)` (cable count, names, rxPackets / txPackets with sketch arrays, transferPackets, rxMode Queue / Callback / Disabled, autoFlush, streamTermination), `onPacket()`, `flush()`, `receiveCapacity()` / `sendCapacity()` / `transferCapacity()`. Receiving works even with a receive queue smaller than one packet |
| MSC | Read-only without `onWrite()`. LBAs out of range get ILLEGAL REQUEST. A read/write function returning anything other than what was requested is an error. VERIFY(10) |
| CCID | `configure(CH32RVUsbCcidConfig)` (messageBytes, removable). removable false omits the notification endpoint. `removeCard()` returns bool. messageBytes is in section 3. Buffers are static (ESP allocates in `begin()`) |
| Video | `configure(CH32RVUsbVideoConfig{transport})`. `submitFrame()` / `cancelFrame()` / `onFrameResult()`, returning every frame exactly once. Ranges for frame size and rate |
| Audio | `configure(CH32RVUsbAudioConfig)` (the same field names as v3). Recording `write()` returns what went in. `read()` cuts at sample frame boundaries. `clearFormats()`, `currentFormat()`, `capacity()`. `endpointCount()` is the number of endpoint numbers used. Up to 8 formats with the same PCM shape but different rates can be registered with `addFormat()`, and the host chooses (a list in the format descriptor on UAC1, the clock's RANGE on UAC2). It starts at playback's first rate. Both directions share the same rate set. A change raises `SampleRateChanged` |
| NCM | `stats()`, `endNetwork()`. MAC and IP setters return bool and refuse after starting. `configure(CH32RVUsbNetConfig)` (ntbInBytes / ntbOutBytes, txBuffers / rxBuffers with sketch arrays, maxDatagrams, maxFrameBytes, name) and queries such as `ntbInCapacity()`. Frames that arrive while sending are gathered into the next NTB. With several receive buffers, the next NTB is received during onFrame(). `txFrames` counts when sending finishes |

## 2. Differences kept for this core's reasons

| Difference | Reason |
|---|---|
| Return values are bool and `lastError()`, not `esp_err_t` | No ESP-IDF types brought in |
| Callbacks are called from `deliverEvents()`. They can be registered at any time, and there is `task()` | Cooperative execution without a USB worker thread |
| `CH32RVCallback`, not `std::function` | No heap |
| Default buffers live inside the object. To enlarge, pass sketch arrays | No malloc in `begin()` (RAM on X035 and others) |
| NCM's default is one 2048-byte NTB each way (v3: 3200 bytes, 3 for sending and 2 for receiving). A buffer count of 0 means "default" (v3: "do not use that direction"). Up to 8 each, up to 32 frames per NTB | RAM. The meaning of 0 is the same as for CDC / Vendor / MIDI |
| MIDI's rxPackets / txPackets of 0 mean "use the class queue as it is" (v3's 0 means "do not use that direction"). For no receiving use rxMode Disabled | 0 for the default, as with the CDC / Vendor capacities |
| Transfer ids are 32 bits | RAM. v3 uses 64 bits |
| Borrowed transfers have no alignment condition. Receive capacity only needs to be a multiple of the packet size (not of 64) | DMA's 64-byte alignment is an ESP constraint |
| Cancellation finishes inside the call, and `Cancelled` is returned within it too. Cancelling the same transfer again returns false | There is no worker thread, and the controller's transfer can be stopped on the spot |
| `onRxData()` can be attached and detached at run time, and is called per transfer even in Stream mode. Callback differs only in "begin() needs onRxData()" | With cooperative execution, switching midway does not race |
| Video's default is Bulk | This core's USBFS endpoints are up to 64 bytes, and isochronous gets only 64 bytes per 1 ms (62 KB/s). v3's FS isochronous uses 512-byte packets, so v3's default is Isochronous |
| CDC `write()` discards while the host has not opened the terminal (no DTR) (v3 sends without looking at DTR) | Like a UART that is not open, and it does not wait either |
| HidVendor's GET_REPORT pads with 0 up to reportSize (v3 returns the length sent) | The report length is fixed by the descriptor |
| An Audio stream has one PCM shape (up to 8 rates). v3 switches formats of different shapes with alternate settings | Not implemented |
| Not implemented | Audio alternates per PCM shape, DFU Download |

## 3. Behaviour settled together with the ESP side

The points where this core was judged more correct and the ESP side made the fix, and shapes agreed in discussion.

| Item | Behaviour |
|---|---|
| CDC `write()` and `flush()` | As with Arduino's Serial, `write()` waits for space and `flush()` waits until sent. The limit is `setTxTimeoutMs()` (default 250 ms, 0 does not wait) and `txTimeoutMs()`. During a borrowed send, `writeAvailable()` / `availableForWrite()` are 0 and `write()` accepts nothing (CDC and Vendor). Discarding without DTR is the difference in section 2 |
| When Audio's playback ring overflows | `playbackOverflowPolicy` defaults to `CH32RVUsbAudioOverflowPolicy::DropOldest`, discarding the older data (natural for live playback). `DropNewest` keeps the earlier data. The unit discarded is the sample frame, and a partial frame at the end of a packet is discarded. Each overflowing packet adds 1 to `overrunCount`, and the bytes discarded or pushed out are counted in `overrunBytes` |
| Return value of Video's `submitFrame()` | The same Submission type as borrowed transfers |
| DFU `onDetach()` | Called at the SETUP of DFU_DETACH; false refuses the request with STALL (no state change, no restart). True switches after the status stage. Once accepted, neither `end()`, a bus reset nor SET_CONFIGURATION 0 cancels it. The deadline (wValue, wDetachTimeOut) does not change how it switches. It can be registered while running. ESP's `setDetachHandler()` (where the application owns the switch) is ESP-specific and not provided. ESP keeps the appDETACH state, so the only difference is GETSTATE's value |
| MSC media change | When `mediaPresent()` goes false→true while the host has the device configured, the next command (other than INQUIRY and REQUEST SENSE) gets UNIT ATTENTION 06/28/00 once. Setting the same value again is not a change. If the medium is pulled again before notification it is still notified once, and a USB reset and `end()` clear the pending notification and sense (BOT reset recovery does not). If pulled during a read/write, the rest fails with 02/3A/00 (no medium). The current block completes and what was written is not undone. If it was pulled even once since the command began, the rest does not continue even when re-inserted |
| CCID `messageBytes` | 0 is automatic: `begin()` sets max(271, the chosen controller's Bulk-OUT MPS) (FS 271, USBHS 512, USBSS 1024). Non-zero is 64-65535, and less than the MPS is refused by `begin()` (CCID 1.1 §5.1) |
