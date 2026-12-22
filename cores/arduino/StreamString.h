/* A String that is a Stream too, as ESP32's and arduino-pico's StreamString:
 * print() and write() append to the end, read() takes from the start.
 *
 *   #include <StreamString.h>
 *   StreamString s;
 *   s.printf("%u mV", mv);
 *   Serial.println(s);
 *
 * What is printed when the heap is full is lost: write() returns 0 and
 * getWriteError() is set. Reading past the end returns at once (the Stream
 * timeout is 0). Header-only: a sketch without it pays nothing. */
#pragma once

#include "Arduino.h"
#include "internal/ch32rv_printf.h"

class StreamString : public Stream, public String {
public:
    StreamString() { setTimeout(0); }

    size_t write(uint8_t c) override { return write(&c, 1); }
    size_t write(const uint8_t *data, size_t size) override
    {
        if (size && !concat((const char *)data, (unsigned int)size)) {
            setWriteError();
            return 0;
        }
        return size;
    }
    using Print::write;
    CH32RV_PRINTF_MEMBER

    int available() override { return (int)length(); }
    int peek() override { return length() ? (uint8_t)charAt(0) : -1; }
    int read() override
    {
        const int c = peek();
        if (c >= 0) {
            remove(0, 1);
        }
        return c;
    }
};
