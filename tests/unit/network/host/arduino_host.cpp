/* millis() and friends on the host, and a main() shaped like the core's. */
#include "lwip/tcp.h"
#include "Arduino.h"
#include "link.h"
#include "internal/NetworkTcp.h"
#include <execinfo.h>
#include <signal.h>
#include <stdio.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include "api/itoa.h"

static uint64_t now_us()
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
}
static const uint64_t start_us = now_us();

extern "C" unsigned long millis(void) { return (unsigned long)((now_us() - start_us) / 1000u); }
extern "C" unsigned long micros(void) { return (unsigned long)(now_us() - start_us); }
extern "C" void yield(void) {}
extern "C" void delay(unsigned long ms)
{
    const unsigned long t = millis();
    while (millis() - t < ms) {
        if (ch32rv_usb_task) {
            ch32rv_usb_task();
        }
        if (ch32rv_net_task) {
            ch32rv_net_task();
        }
        yield();
    }
}

/* newlib has these and glibc does not; the core's itoa.c adds only the long forms. */
/* The heap margin NetworkClientSecure raises (internal/ch32rv_heap.h); the host's malloc ignores it. */
extern "C" { size_t ch32rv_heap_stack_margin; }
extern "C" char *itoa(int value, char *buf, int radix) { return ltoa(value, buf, radix); }
extern "C" char *utoa(unsigned value, char *buf, int radix) { return ultoa(value, buf, radix); }

/* The host build links with --wrap=settimeofday: the SNTP client's setting is
 * reported, not applied to the machine's clock. */
extern "C" int __wrap_settimeofday(const struct timeval *tv, const void *tz)
{
    (void)tz;
    printf("SETTIME %ld\n", (long)tv->tv_sec);
    fflush(stdout);
    return 0;
}

void setup();
void loop();

/* A watchdog for the tests: when one loop() has run for more than five seconds
 * and the stack has not run in that time either (no link_poll()), where it is
 * goes to stdout (once) - a hang shows up as a stack, not just a timeout. A
 * blocking call that keeps the stack running (a TLS handshake over a lossy
 * link, a long write) is not a hang. */
static volatile unsigned long loop_started;
static volatile bool stack_shown;

static void watchdog(int)
{
    const unsigned long since_poll = (unsigned long)((link_us() - link_last_poll_us) / 1000u);
    if (!stack_shown && loop_started && millis() - loop_started > 5000 && since_poll > 5000) {
        stack_shown = true;
        static const char head[] = "WATCHDOG loop() stuck:\n";
        if (write(1, head, sizeof head - 1) < 0) {
            return;
        }
        void *frames[64];
        backtrace_symbols_fd(frames, backtrace(frames, 64), 1);
    }
}

/* The app sets it: what a NetworkClient receives finds no heap (the smallest chunk, for the test's few bytes). */
bool host_no_rx_memory;
extern "C" void *__real_malloc(size_t);
extern "C" void *__wrap_malloc(size_t n)
{
    return host_no_rx_memory && n == sizeof(NetworkRxChunk) + NETWORK_RX_CHUNK_MIN ? nullptr : __real_malloc(n);
}

int main()
{
    signal(SIGALRM, watchdog);
    const struct itimerval every_second = {{1, 0}, {1, 0}};
    setitimer(ITIMER_REAL, &every_second, nullptr);
    setup();
    for (;;) {
        loop_started = millis();
        loop();
        if (ch32rv_usb_task) {
            ch32rv_usb_task();
        }
        if (ch32rv_net_task) {
            ch32rv_net_task();
        }
    }
}
