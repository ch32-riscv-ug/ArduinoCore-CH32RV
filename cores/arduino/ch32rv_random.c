/* ch32rv_random() / ch32rv_fill_random() (Arduino.h): arduino-esp32's
 * esp_random() / esp_fill_random() under this core's names.
 *
 * Where the series has the hardware generator (CH32RV_RNG_BASE: V30x, V4x7,
 * H41x) the words are ch32rv_rng_read()'s. Elsewhere, and if
 * the generator reports an error that does not clear, the words come from a
 * software mix of the chip's unique ID and the SysTick count at each call:
 * different from chip to chip and from run to run when the calls' timing
 * differs, but predictable to anyone who knows them - not for keys, nonces or
 * anything secret. ch32rv_rng_read() is the call that says false instead. */
#include "Arduino.h"
#include "ch32rv_rng.h"
#include "internal/ch32rv_mix.h"
#include "internal/ch32rv_ticks.h"

#include <string.h>

static uint32_t mix_state;

static uint32_t software_word(void)
{
    if (mix_state == 0u) {
#ifdef CH32RV_ESIG_UNIID1_ADDR
        mix_state = ch32rv_fmix32(*(const volatile uint32_t *)CH32RV_ESIG_UNIID1_ADDR) ^
                    *(const volatile uint32_t *)CH32RV_ESIG_UNIID2_ADDR;
#endif
        mix_state |= 1u;
    }
    /* Weyl sequence plus the time of the call, then the finalizer. */
    mix_state += 0x9E3779B9u ^ ch32rv_ticks();
    return ch32rv_fmix32(mix_state);
}

static uint32_t next_word(void)
{
#ifdef CH32RV_RNG_BASE
    uint32_t w;
    if (ch32rv_rng_read(&w, sizeof w)) {
        return w;
    }
#endif
    return software_word();
}

uint32_t ch32rv_random(void)
{
    return next_word();
}

void ch32rv_fill_random(void *buf, size_t len)
{
    unsigned char *p = (unsigned char *)buf;
    while (len) {
        const uint32_t w = next_word();
        const size_t n = len < 4u ? len : 4u;
        memcpy(p, &w, n);
        p += n;
        len -= n;
    }
}
