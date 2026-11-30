/* Log output for the core and libraries, the way arduino-esp32 spells it:
 * log_e() / log_w() / log_i() / log_d() / log_v() with a printf format, kept
 * or compiled away by Tools > Core Debug Level (CORE_DEBUG_LEVEL, 0 = None,
 * the default: no code, no data, nothing linked).
 *
 *   [  1234][E][Wire.cpp:120] begin(): SDA PC18 is a locked debug pad
 *
 * The line goes to the Serial-family port begun last (Serial, Serial1..,
 * SerialUSB, SerialDMSeq, SerialRTT, SerialSDI, SerialDMDATA), or to the one
 * a sketch pinned with setDebugOutput(true). Before any port is begun, or
 * after the chosen one ended, a log line goes nowhere.
 *
 * Meant for finding out why something did not work, not for normal output:
 * the first log in a build links the printf formatting (about 2.6-2.8 KB on
 * V003 / V203, nothing more when the sketch already uses printf), and each
 * log call costs about 50 bytes. A log line is written with the port's
 * ordinary write(), so it waits as that port's write waits; do not log from
 * an interrupt handler. */
#pragma once

#ifndef CORE_DEBUG_LEVEL
#define CORE_DEBUG_LEVEL 0
#endif

/* arduino-esp32's level names and values. */
#define ARDUHAL_LOG_LEVEL_NONE    (0)
#define ARDUHAL_LOG_LEVEL_ERROR   (1)
#define ARDUHAL_LOG_LEVEL_WARN    (2)
#define ARDUHAL_LOG_LEVEL_INFO    (3)
#define ARDUHAL_LOG_LEVEL_DEBUG   (4)
#define ARDUHAL_LOG_LEVEL_VERBOSE (5)
#define ARDUHAL_LOG_LEVEL CORE_DEBUG_LEVEL

#ifdef __cplusplus
extern "C" {
#endif

/* The line as given, to the log port; nothing when there is none. */
int log_printf(const char *format, ...) __attribute__((format(printf, 1, 2)));
/* The part of a path after its last '/' or '\'. */
const char *pathToFileName(const char *path);
unsigned long millis(void);

#ifdef __cplusplus
}
#endif

#define ARDUHAL_LOG_FORMAT(letter, format) \
    "[%6lu][" #letter "][%s:%u] %s(): " format "\r\n", millis(), pathToFileName(__FILE__), (unsigned)__LINE__, __func__

#if ARDUHAL_LOG_LEVEL >= ARDUHAL_LOG_LEVEL_VERBOSE
#define log_v(format, ...) log_printf(ARDUHAL_LOG_FORMAT(V, format), ##__VA_ARGS__)
#else
#define log_v(format, ...) do { } while (0)
#endif
#if ARDUHAL_LOG_LEVEL >= ARDUHAL_LOG_LEVEL_DEBUG
#define log_d(format, ...) log_printf(ARDUHAL_LOG_FORMAT(D, format), ##__VA_ARGS__)
#else
#define log_d(format, ...) do { } while (0)
#endif
#if ARDUHAL_LOG_LEVEL >= ARDUHAL_LOG_LEVEL_INFO
#define log_i(format, ...) log_printf(ARDUHAL_LOG_FORMAT(I, format), ##__VA_ARGS__)
#else
#define log_i(format, ...) do { } while (0)
#endif
#if ARDUHAL_LOG_LEVEL >= ARDUHAL_LOG_LEVEL_WARN
#define log_w(format, ...) log_printf(ARDUHAL_LOG_FORMAT(W, format), ##__VA_ARGS__)
#else
#define log_w(format, ...) do { } while (0)
#endif
#if ARDUHAL_LOG_LEVEL >= ARDUHAL_LOG_LEVEL_ERROR
#define log_e(format, ...) log_printf(ARDUHAL_LOG_FORMAT(E, format), ##__VA_ARGS__)
#else
#define log_e(format, ...) do { } while (0)
#endif

/* "" for instance 0 and "1".."9" after it, so a log names Serial / Serial1,
 * Wire / Wire1 the way a sketch spells them. */
static inline __attribute__((unused)) const char *ch32rv_log_suffix(unsigned n)
{
    static const char digits[] = "\0" "1\0" "2\0" "3\0" "4\0" "5\0" "6\0" "7\0" "8\0" "9";
    return n == 0 ? "" : n < 10 ? digits + 2u * n - 1u : "?";
}

#ifdef __cplusplus
namespace arduino {
class Print;
}
/* For the Serial-family classes. begin() offers the port: the last one begun
 * becomes the log port, unless a sketch pinned one with setDebugOutput(true).
 * end() withdraws it. setDebugOutput(true) pins this port, false lets go of it
 * (and stops logging there). With CORE_DEBUG_LEVEL 0 these are empty. */
void ch32rv_log_port(arduino::Print *port, int how);
#define CH32RV_LOG_OFFER    0
#define CH32RV_LOG_WITHDRAW 1
#define CH32RV_LOG_PIN      2
#define CH32RV_LOG_UNPIN    3
static inline void ch32rv_log_offer(arduino::Print *port)
{
#if CORE_DEBUG_LEVEL > 0
    ch32rv_log_port(port, CH32RV_LOG_OFFER);
#else
    (void)port;
#endif
}
static inline void ch32rv_log_withdraw(arduino::Print *port)
{
#if CORE_DEBUG_LEVEL > 0
    ch32rv_log_port(port, CH32RV_LOG_WITHDRAW);
#else
    (void)port;
#endif
}
static inline void ch32rv_log_set_debug_output(arduino::Print *port, bool on)
{
#if CORE_DEBUG_LEVEL > 0
    ch32rv_log_port(port, on ? CH32RV_LOG_PIN : CH32RV_LOG_UNPIN);
#else
    (void)port;
    (void)on;
#endif
}
#endif
