/* The log port and log_printf() (ch32rv_log.h). Alone in its file: in core.a
 * a member is linked only when something needs it, and with Core Debug Level
 * None nothing does. */
#include "Arduino.h"
#include "ch32rv_log.h"
#include "internal/ch32rv_printf.h"

using namespace arduino;

static Print *ch32rv_log_out = nullptr;
static bool ch32rv_log_pinned = false;

void ch32rv_log_port(Print *port, int how)
{
    switch (how) {
    case CH32RV_LOG_OFFER:          /* begun: the newest port, unless one is pinned */
        if (!ch32rv_log_pinned) {
            ch32rv_log_out = port;
        }
        break;
    case CH32RV_LOG_WITHDRAW:       /* ended: nowhere, until the next begin() */
        if (ch32rv_log_out == port) {
            ch32rv_log_out = nullptr;
            ch32rv_log_pinned = false;
        }
        break;
    case CH32RV_LOG_PIN:            /* setDebugOutput(true) */
        ch32rv_log_out = port;
        ch32rv_log_pinned = true;
        break;
    default:                        /* setDebugOutput(false) */
        if (ch32rv_log_out == port) {
            ch32rv_log_out = nullptr;
            ch32rv_log_pinned = false;
        }
        break;
    }
}

extern "C" const char *pathToFileName(const char *path)
{
    const char *name = path;
    for (; *path; path++) {
        if (*path == '/' || *path == '\\') {
            name = path + 1;
        }
    }
    return name;
}

extern "C" int log_printf(const char *format, ...)
{
    Print *out = ch32rv_log_out;
    if (out == nullptr) {
        return 0;
    }
    va_list ap;
    va_start(ap, format);
    const size_t n = ch32rv_vprintf(*out, format, ap);
    va_end(ap);
    return (int)n;
}
