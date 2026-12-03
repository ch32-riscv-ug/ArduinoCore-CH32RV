// Print::printNumber (cores/arduino/api/Print.cpp, the ch32rv patch: a 12-byte buffer for base 8 and up, bases 2-7
// in a function of their own) against upstream ArduinoCore-API's algorithm, every base from 1 to 36 and the edges of
// an unsigned long. Built with the host's C++ compiler by test_print_number.py; prints "failures N".
#include <climits>
#include <cstdio>
#include <string>

#include "api/Print.h"

using namespace arduino;

namespace arduino {
size_t ch32rv_print_float(Print &, double, int) { return 0; }   // the patched printFloat's target, not used here
}
extern "C" {   // String.cpp's, not used here
char *dtostrf(double, signed char, unsigned char, char *s) { return s; }
char *itoa(int, char *s, int) { return s; }
char *ltoa(long, char *s, int) { return s; }
char *ultoa(unsigned long, char *s, int) { return s; }
char *utoa(unsigned, char *s, int) { return s; }
}

struct Text : Print {
    std::string s;
    size_t write(uint8_t c) override { s += (char)c; return 1; }
};

static std::string upstream(unsigned long n, int base)   // ArduinoCore-API 1.5.2's printNumber
{
    char buf[8 * sizeof(long) + 1];
    char *str = &buf[sizeof(buf) - 1];
    *str = '\0';
    if (base < 2) base = 10;
    do {
        char c = n % base;
        n /= base;
        *--str = c < 10 ? c + '0' : c + 'A' - 10;
    } while (n);
    return str;
}

int main()
{
    const unsigned long values[] = {0, 1, 7, 8, 9, 10, 15, 16, 35, 36, 255, 1000, 65535, 123456789,
                                    0x7fffffffUL, 0x80000000UL, 0xffffffffUL, ULONG_MAX, ULONG_MAX - 1};
    int failures = 0, cases = 0;
    for (unsigned long v : values) {
        for (int base = 1; base <= 36; base++) {
            Text out;
            const size_t n = out.print(v, base);
            const std::string want = upstream(v, base);
            cases++;
            if (out.s != want || n != want.size()) {
                failures++;
                printf("%lu base %d: '%s' (%zu), want '%s'\n", v, base, out.s.c_str(), n, want.c_str());
            }
        }
    }
    printf("cases %d failures %d\n", cases, failures);
    return failures != 0;
}
