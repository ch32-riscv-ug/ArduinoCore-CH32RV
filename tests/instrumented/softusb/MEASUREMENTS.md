# Software USB: measurements

[日本語](MEASUREMENTS.ja.md)

The measurements behind [CH32RVSoftUsbDevice](../../../libraries/CH32RVSoftUsbDevice/README.md)'s design, kept for development.

## Measured (UIAPduino behind a USB 2.0 hub's transaction translator)

- The evening of 2026-12-02: the interrupt holds the CPU about 110 us an IN (the token, sending the DATA, waiting
  for the ACK), which leaves the task about 20 us (about 1000 cycles) an IN. Chunks are built lighter now (the CRC in
  32 bits, one CRC pass for the first chunk, a GET's SETUP recognised by its bits): a payload chunk 706 -> about 550
  cycles, a GET's first chunk ready 1504 -> 921 cycles after its SETUP, about 2.3 -> 1 NAK a GET; echo medians
  14.6 -> 15.9 KB/s each way (9 runs each, spread by the PC's load). Building the first chunk ahead of everything else
  took its NAK away but added more at chunks 1 and 2 (the first NAK's wait had let the task build chunks 0-2), so it
  is not in. The payload chunk's builder in RAM would need 176 B, more than a V003 has left (about 120 B).
- 2026-12-02: echoes (pyusb, 20000 bytes three times, 100000 once) at 13.7-15.7 KB/s each way, no transfer failing; a
  64-byte SET in 1.6 ms and a GET in 1.7 ms (medians). The bench's softusb case passes.
- rv003usb's demo_hidapi on the same port (all handled in its interrupt), made to SET and GET the same 64-byte
  reports: SET 1.5-1.6 ms, GET 1.3-1.4 ms, 18.7-20.7 KB/s each way (63 bytes of payload); with 255-byte reports
  25.3 KB/s. A SET (10 transactions) is as fast, about 155 us a transaction (rv003usb about 147 us). The difference
  is a GET's start: the host's first IN comes about 20 us after its SETUP, before the first 8 bytes - the room among
  them - can be ready, and gets one NAK (about 65 us to the next IN). Making them ahead told an old room (tried: the
  host could send 4-6 bytes a frame, 9.3-9.7 KB/s). A convention with the length and the room at the frame's end, its
  first chunk made while idle, was tried too (with [ch32rv], 2026-12-02): that NAK went, the GET stayed at 1.7 ms,
  12.5-13.4 KB/s; with two chunks made ahead the NAKs moved on, 8.9-9.7 KB/s. That NAK is not what sets the speed;
  the convention stays.
- Timed inside the interrupt (2026-12-02): a transaction is mostly the low-speed wire's time (8 bytes of DATA alone
  about 67 us; an OUT about 135 us, an IN about 130 us), and a NAKed IN costs about 216 us to the next. A GET's SETUP
  comes about 190 us after the SET's status stage; what the sketch gets done in that time a byte at a time (reading
  the 59 bytes it took, writing the next ones), with 64-byte queues, sets what a round trip carries: one way alone,
  host to device 16.4 KB/s, device to host 13.7-13.9 KB/s (about 50 bytes a frame). A 128-byte send queue
  (`-DCH32RV_SOFTUSB_TX_BUFFER_SIZE=128`; on a V003 it fits with Stack Size down to 448 B) took device to host to
  about 54-58 bytes a frame, 14.5-16.8 KB/s. rv003usb's demo echoes inside its interrupt, with no such wait.
- Before the NRZI and stuffing were made as the cells go out (the morning of 2026-12-02): 8.5-11 KB/s each way, about
  nine NAKs a GET. Against the build before that (1105-1288 B/s, a few percent of control transfers failing with
  Pipe) the changes are the steady cells, how the toggle is followed and the number of slots.
- The speeds above were measured with 64-byte queues (the defaults until 2026-12-03); the defaults now (8 bytes each)
  run at about 1.7 KB/s. The balance of RAM and speed is set in the sketch's `build_opt.h` ("RAM and speed" above).
