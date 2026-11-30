/* digitalPinToName() (Arduino.h): a pin's pad name for printing. */
#include "Arduino.h"

const char *digitalPinToName(pin_size_t pin)
{
    /* "PC19" and a terminator: ports A..F, bits 0..23. Four of them, used in
     * turn, so up to four names in one printf() / log line stay apart (one
     * buffer made "SDA %s / SCL %s" print the second pin twice). */
    static char names[4][5];
    static uint8_t next;
    const uint32_t pad = CH32RV_PIN_RESOLVE(pin);
    if (!ch32rv_pad_is_valid(pad)) {
        return "NC";
    }
    const unsigned bit = CH32RV_PIN_BIT(pad);
    char *const name = names[next];
    next = (uint8_t)((next + 1u) & 3u);
    char *p = name;
    *p++ = 'P';
    *p++ = (char)('A' + CH32RV_PIN_PORT(pad));
    if (bit >= 10u) {
        *p++ = (char)('0' + bit / 10u);
    }
    *p++ = (char)('0' + bit % 10u);
    *p = '\0';
    return name;
}
