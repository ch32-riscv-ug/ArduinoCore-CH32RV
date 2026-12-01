/* SerialSoftUSB: a serial port over USB done in software, for a CH32V003 board whose USB lines go to GPIO
 * (UIAPduino Pro Micro CH32V003 V1.4: D+ PD3, D- PD4, D- pulled up to 3.3 V). Experimental (2026-12-01).
 *
 *     #include <SerialSoftUSB.h>
 *     void setup() { SerialSoftUSB.begin(); }
 *     void loop()  { while (SerialSoftUSB.available()) SerialSoftUSB.write(SerialSoftUSB.read()); }
 *
 * The device is a low-speed HID (no driver on any OS) with one 64-byte feature report; the host polls it with
 * SET_REPORT then GET_REPORT. A frame, both ways:
 *
 *   byte 0     status: bit 6 D (bytes were dropped before this payload), bit 5 S (this frame's sequence bit),
 *              bit 4 A (the sequence bit of the last frame taken from the other side), bit 3 SYN (the device
 *              started; until the host's first acknowledgement), bit 2 CMD (a command in the payload, not data:
 *              'B' from the host restarts the board into its bootloader, see the README)
 *   byte 1     payload length, 0..59
 *   byte 2     the device's receive room (how many bytes its next frame from the host may carry); 0 from the host
 *   bytes 3-61 payload
 *   bytes 62-63 CRC-16 (USB's) over bytes 0-61
 *
 * The device's frame stays the same until a SET acknowledges it (its A equals the frame's S), so a GET can be
 * repeated. A SET is the only step: its A acknowledges, its payload is taken when its S is new (a SET sent again
 * is a duplicate) and is always taken whole (the host sends no more than the room). The convention is SerialDMSeq's,
 * worked out with the ch32rv monitor's side (2026-12-01). A host is present while a valid SET came within
 * CH32RV_SOFTUSB_PRESENT_MS; with none, write() drops what it is given (D on the next data frame) and never waits.
 *
 * Costs (the README has the numbers): the USB interrupt runs from RAM (about 1.3 KB of the V003's 2 KB) at the
 * top priority, and SysTick, the USARTs and the software interrupt that answers the requests are set one level
 * below it (ch32rv_priority.h) - a handler that runs long at the top level breaks the USB. */
#pragma once

#include <Arduino.h>

#ifndef CH32RV_SOFTUSB_PRESENT_MS
#define CH32RV_SOFTUSB_PRESENT_MS 100u
#endif
#ifndef CH32RV_SOFTUSB_RX_BUFFER_SIZE
#define CH32RV_SOFTUSB_RX_BUFFER_SIZE 32u          /* a power of two */
#endif
#ifndef CH32RV_SOFTUSB_TX_BUFFER_SIZE
#define CH32RV_SOFTUSB_TX_BUFFER_SIZE 32u          /* a power of two */
#endif

class CH32RVSerialSoftUSB : public Stream {
public:
    /* USB ids: pid.codes' test pair by default (not for products: name your own). Returns false where the
     * software USB cannot run (not a CH32V003 at 48 MHz). */
    bool begin(uint16_t vid = 0x1209, uint16_t pid = 0x0001);
    void end();
    /* A host has polled within CH32RV_SOFTUSB_PRESENT_MS. */
    bool connected() const;
    operator bool() const { return connected(); }

    int available() override;
    int read() override;
    int peek() override;
    size_t write(uint8_t b) override;
    size_t write(const uint8_t *buffer, size_t size) override;
    int availableForWrite() override;
    /* Waits while a host is present until what is queued has been taken. */
    void flush() override;
    using Print::write;
};

extern CH32RVSerialSoftUSB SerialSoftUSB;
