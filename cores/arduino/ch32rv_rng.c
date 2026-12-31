#include "ch32rv_rng.h"

#include <string.h>

#include "Arduino.h"
#include "internal/ch32rv_mix.h"
#include "internal/ch32rv_registers.h"

#ifdef CH32RV_RNG_BASE

#define RNG_CR (*(volatile uint32_t *)(CH32RV_RNG_BASE + 0x0u))
#define RNG_SR (*(volatile uint32_t *)(CH32RV_RNG_BASE + 0x4u))
#define RNG_DR (*(volatile uint32_t *)(CH32RV_RNG_BASE + 0x8u))
/* Bits 2:1, both. The V30x and V4x7 manuals still name bit 2 alone; H417's (V1.9) and the EVT headers of H417 and
 * V407 were corrected, and V307 takes both as well (read back, and measured below). */
#define RNG_CR_RNGEN 0x6u
#define RNG_SR_DRDY 0x1u
#define RNG_SR_CECS 0x2u   /* clock error, current */
#define RNG_SR_SECS 0x4u   /* seed error, current */
#define RNG_SR_CEIS 0x20u  /* clock error, latched */
#define RNG_SR_SEIS 0x40u  /* seed error, latched */

/* What a raw word is worth (V307, V407, H417, a word being 32 bits):
 * - RNGEN has two bits, a noise source each. With one of them the generator gave some 2,000 different words in all;
 *   with both a word carries about 17 bits (chance of two alike), and that does not grow with the time between reads.
 * - Right after it is turned on the words are the same every time: the first two on V407. From 100 us on they are not.
 * - A word read right behind another one adds only 3 to 4 bits; from 20 us apart no relation is left to see.
 * So: both bits, WARM_US after turning on, GAP_US between words, and FOLD raw words in each word given out. */
#define WARM_US 1000u
#define GAP_US 20u
#define FOLD 4

static bool started;
/* The word read last. A word equal to it is dropped, as the continuous test
 * of FIPS 140-2 drops it: a stuck generator then answers false (no new word
 * in 2 ms) instead of the same word again. */
static uint32_t last_word;
static uint32_t last_us;

static void turn_on(void)
{
    RNG_CR &= ~RNG_CR_RNGEN;
    RNG_CR |= RNG_CR_RNGEN;
    delayMicroseconds(WARM_US);
    last_word = RNG_DR;
    last_us = micros();
}

/* One fresh raw word, or false. A seed error is cleared by restarting the
 * generator and discarding what it had (as the reference manual describes);
 * a clock error that persists, or no new word within 2 ms, means no usable
 * output. */
static bool raw_word(uint32_t *word)
{
    int restarts = 0;
    while ((uint32_t)(micros() - last_us) < GAP_US) {
    }
    uint32_t t0 = micros();
    while ((uint32_t)(micros() - t0) <= 2000u) {
        const uint32_t sr = RNG_SR;
        if (sr & (RNG_SR_SECS | RNG_SR_SEIS)) {
            if (++restarts > 4) {
                return false;
            }
            RNG_SR = ~RNG_SR_SEIS;
            turn_on();
            t0 = micros();
            continue;
        }
        if (sr & (RNG_SR_CECS | RNG_SR_CEIS)) {
            RNG_SR = ~RNG_SR_CEIS;
            continue;
        }
        if (!(sr & RNG_SR_DRDY)) {
            continue;
        }
        const uint32_t w = RNG_DR;
        if (w == last_word) {
            continue;              /* the last word again: wait for a new one */
        }
        last_word = w;
        last_us = micros();
        *word = w;
        return true;
    }
    return false;
}

bool ch32rv_rng_read(void *out, size_t len)
{
    if (!started) {
        ch32rv_clock_enable(RNG);
        turn_on();
        started = true;
    }
    unsigned char *p = (unsigned char *)out;
    while (len) {
        uint32_t w = 0;
        for (int i = 0; i < FOLD; i++) {
            uint32_t raw;
            if (!raw_word(&raw)) {
                return false;
            }
            w = ch32rv_fmix32(w ^ raw) + 0x9E3779B9u;
        }
        const size_t n = len < 4 ? len : 4;
        memcpy(p, &w, n);
        p += n;
        len -= n;
    }
    return true;
}

#else

bool ch32rv_rng_read(void *out, size_t len)
{
    (void)out;
    (void)len;
    return false;
}

#endif
