/* The test sketches' console (run_hardware.py stages this beside each one).
 *
 * SerialDMSeq by default. Where the build names CONSOLE_UART_RX and
 * CONSOLE_UART_TX (run_hardware.py: the pins of the probe's UART lines,
 * <port>.tx / .rx, for the cases that leave the USARTs alone), Serial on
 * those pins instead, and the monitor reads the probe's fixture UART: the
 * DMSeq monitor polls the debug wire all the time, and on V407 that put
 * +-80 counts on the DAC's PA4 line beside it (+-4 over the UART).
 *
 *   CONSOLE_BEGIN(115200);
 *   CONSOLE.println("READY");
 */
#pragma once

#include <Arduino.h>
#include <SerialDMSeq.h>

#if defined(CONSOLE_UART_RX) && defined(CONSOLE_UART_TX)
#define CONSOLE Serial
/* setPins() takes whichever USART has that route (the console's own USART). */
#define CONSOLE_BEGIN(baud)                                \
    do {                                                   \
        Serial.setPins(CONSOLE_UART_RX, CONSOLE_UART_TX);  \
        Serial.begin(baud);                                \
    } while (0)
#else
#define CONSOLE SerialDMSeq
#define CONSOLE_BEGIN(baud) SerialDMSeq.begin(baud)
#endif

/* The numbers the commands carry: base 0 (decimal, or hex after 0x), 10 or 16, leading spaces skipped, and a leading
 * '-' for bench_long(). Drop-in for strtoul / strtol: the C library's pair is about 600 bytes, and a CH32V003F4P6 test
 * sketch did not fit its 16 KB with them. */
static inline unsigned long bench_ulong(const char *p, char **end, int base)
{
    while (*p == ' ') {
        p++;
    }
    if ((base == 0 || base == 16) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        p += 2;
        base = 16;
    } else if (base == 0) {
        base = 10;
    }
    unsigned long v = 0;
    for (;; p++) {
        /* '0'-'9' to 0-9, 'a'-'z' / 'A'-'Z' to 10-35, anything else to 36 or more. */
        unsigned d = (unsigned)(unsigned char)*p - '0';
        if (d > 9) {
            d = ((unsigned)(unsigned char)*p | 0x20u) - 'a';
            d = d < 26 ? d + 10 : 99;
        }
        if (d >= (unsigned)base) {
            break;
        }
        v = v * (unsigned long)base + d;
    }
    if (end) {
        *end = (char *)p;
    }
    return v;
}

static inline long bench_long(const char *p, char **end, int base)
{
    while (*p == ' ') {
        p++;
    }
    const bool negative = *p == '-';
    const unsigned long v = bench_ulong(negative ? p + 1 : p, end, base);
    return negative ? -(long)v : (long)v;
}
