/* SerialSoftUSB: a serial port over low-speed USB done in software, on CH32V003 and the CH32V00x family
 * (V002 / V004 / V005 / V006 / V007, M007) at 48 MHz, with D+ and D- on two pins 0..7 of one port and D- pulled up
 * by 1.5 kohm (to 3.3 V, or from a third pin). Experimental.
 *
 *     #include <SerialSoftUSB.h>
 *     void setup() { SerialSoftUSB.setPins(PC1, PC2); SerialSoftUSB.begin(); }   // a board's own USB pins: begin()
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
#include "internal/ch32rv_printf.h"

#if (defined(CH32RV_SERIES_CH32V003) || defined(CH32RV_SERIES_CH32V002) || defined(CH32RV_SERIES_CH32V004) ||        \
     defined(CH32RV_SERIES_CH32V005) || defined(CH32RV_SERIES_CH32V006) || defined(CH32RV_SERIES_CH32V007) ||        \
     defined(CH32RV_SERIES_CH32M007)) && F_CPU == 48000000L
#define CH32RV_SOFTUSB_SUPPORTED 1
#endif

#ifndef CH32RV_SOFTUSB_PRESENT_MS
#define CH32RV_SOFTUSB_PRESENT_MS 100u
#endif
#ifndef CH32RV_SOFTUSB_RX_BUFFER_SIZE
#define CH32RV_SOFTUSB_RX_BUFFER_SIZE 64u          /* a power of two: a frame carries up to one less */
#endif
#ifndef CH32RV_SOFTUSB_TX_BUFFER_SIZE
#define CH32RV_SOFTUSB_TX_BUFFER_SIZE 64u          /* a power of two: a frame carries up to one less */
#endif

class CH32RVSerialSoftUSB : public Stream {
public:
    /* USB ids: pid.codes' test pair by default (not for products: name your own). Returns false where the
     * software USB cannot run (not CH32V003 / V00x / M007 at 48 MHz, or no pins). */
    bool begin(uint16_t vid = 0x1209, uint16_t pid = 0x0001);
    /* D+ and D- (two pins 0..7 of one port) and, where D-'s 1.5 kohm pull-up hangs on a pin, that pin (driven high
     * to attach). Before begin(); a board that wires its own USB (PIN_USB_DP / PIN_USB_DM) needs none. false: not
     * two such pins. */
    bool setPins(int dp, int dm, int dpu = -1);
    void end();
    /* A host has polled within CH32RV_SOFTUSB_PRESENT_MS. */
    bool connected() const;
    operator bool() const { return connected(); }

    int available() override;
    int read() override;
    /* Up to size bytes of what has arrived, at once (no wait); the count. As arduino-esp32's HardwareSerial. */
    size_t read(uint8_t *buffer, size_t size);
    size_t read(char *buffer, size_t size) { return read((uint8_t *)buffer, size); }
    int peek() override;
    size_t write(uint8_t b) override;
    size_t write(const uint8_t *buffer, size_t size) override;
    int availableForWrite() override;
    /* Waits while a host is present until what is queued has been taken. */
    void flush() override;
    using Print::write;
    CH32RV_PRINTF_MEMBER   /* arduino-esp32's Print::printf */

private:
    int16_t _dp = -1, _dm = -1, _dpu = -1;   /* pins (pads above 127: int16_t) */
};

extern CH32RVSerialSoftUSB SerialSoftUSB;
