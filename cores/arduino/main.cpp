/* Entry point. crt0_ch32.S sets the stack, copies .data, zeroes .bss, runs
 * .init_array and jumps here through mret.
 *
 * The three hooks below are Arduino's, not ours, and they exist because
 * sketches and libraries in the wild use them:
 *
 *   initVariant()   a variant or a library may define it, and some do. Called
 *                   once before setup().
 *
 * init() is deliberately not among them. On AVR that is the *core's* own
 * hardware setup - it configures the timers and the ADC - not a user hook, and
 * ours is already done by SystemInit and crt0 before main runs. Calling an
 * empty one would be ceremony that every sketch pays for.
 *   serialEventRun() dispatches serialEvent() after every loop().
 *                   api/HardwareSerial.h declares it weak; the definition sits
 *                   in HardwareSerial.cpp, so it only gets linked into sketches
 *                   that use Serial. Everywhere else the pointer is null and
 *                   the call is skipped.
 *
 * ch32rv_services_run() is ours, the same weak-pointer shape: the round over
 * the system services the libraries attached in their begin() (USB device and
 * host, the IP stack, USB PD - ch32rv_service.h). It runs after every loop()
 * and inside delay(). It is not hung on yield(), because a sketch may define
 * its own yield().
 *
 * deliverEvents() (ch32rv_deliver.h) runs after every loop() too, so the
 * libraries' notification callbacks arrive without the sketch calling it; a
 * sketch may still call it where it wants them sooner. A weak reference:
 * ch32rv_deliver.o is linked only when a driver attaches a delivery.
 */
#include "Arduino.h"
#include "internal/ch32rv_serial_write.h"
#include "internal/ch32rv_service.h"
#include "internal/ch32rv_stack.h"

#include <string.h>

extern "C" size_t deliverEvents(void) __attribute__((weak));

#if defined(CH32RV_RUN_V5F)
/* The sketch's setup1() / loop1(), when it has them, on the V3F
 * (ch32rv_v3f_sketch.cpp). Weak definitions aliased to empty functions here,
 * not weak declarations: with LTO the test below then folds - a sketch
 * without them links none of the V3F's start, and the cores' lock
 * (internal/ch32rv_cores.h) folds away with it. A test of a weak undefined
 * symbol stayed in every V5F build. */
extern "C" void ch32rv_no_setup1(void) {}
extern "C" void ch32rv_no_loop1(void) {}
void setup1(void) __attribute__((weak, alias("ch32rv_no_setup1")));
void loop1(void) __attribute__((weak, alias("ch32rv_no_loop1")));
void ch32rv_v3f_sketch_start(void);
#endif

/* assert()'s end, here because this object is always linked: defined before
 * libc is searched, the C library's - which prints through fprintf to
 * stderr - is never pulled in. Under newlib it was, by String alone: String's
 * toDouble() names atof, whose strtod reaches an assert, and fiprintf brought
 * stdio's three FILEs (__sf), 312 B of RAM on V003 that no code used after
 * LTO had dropped toDouble(). The same words as newlib's, to the monitor
 * port, then a stop. Linked only where an assert can fire. */
static void ch32rv_assert_out(const char *text)
{
    if (text) {
        ch32rv_serial_write_bytes((const uint8_t *)text, strlen(text));
    }
}

extern "C" __attribute__((noreturn)) void __assert_func(const char *file, int line,
                                                        const char *func, const char *expr)
{
    char digits[12];
    char *d = digits + sizeof digits;
    unsigned n = line < 0 ? 0u : (unsigned)line;
    *--d = 0;
    do {
        *--d = (char)('0' + n % 10u);
        n /= 10u;
    } while (n);
    ch32rv_assert_out("assertion \"");
    ch32rv_assert_out(expr);
    ch32rv_assert_out("\" failed: file \"");
    ch32rv_assert_out(file);
    ch32rv_assert_out("\", line ");
    ch32rv_assert_out(d);
    if (func) {
        ch32rv_assert_out(", function: ");
        ch32rv_assert_out(func);
    }
    ch32rv_assert_out("\n");
    for (;;) {
    }
}

/* Empty by default; a variant or a library that needs something to happen
 * before setup() overrides it. */
extern "C" __attribute__((weak)) void initVariant(void)
{
}

#ifdef CH32RV_UPDATE_LOADER
extern "C" void ch32rv_update_confirm(void);
extern "C" void ch32rv_update_reached(void);
__attribute__((weak)) bool updateConfirmLater() { return false; }
#endif

int main(void)
{
#if CH32RV_STACK_CHECK
    ch32rv_stack_fill();             /* the Stack Check menu */
#endif
    initVariant();
#ifdef CH32RV_UPDATE_LOADER
    if (!updateConfirmLater()) {     /* an update is kept once it starts, unless the sketch confirms it itself */
        ch32rv_update_confirm();
    } else {
        ch32rv_update_reached();
    }
#endif
#if defined(CH32RV_RUN_V5F)
    if (setup1 != ch32rv_no_setup1 || loop1 != ch32rv_no_loop1) {
        ch32rv_v3f_sketch_start();
    }
#endif

    setup();
    for (;;) {
        loop();
        if (ch32rv_services_run) {
            ch32rv_services_run();
        }
        if (deliverEvents) {
            deliverEvents();
        }
        if (serialEventRun) {
            serialEventRun();
        }
    }
}
