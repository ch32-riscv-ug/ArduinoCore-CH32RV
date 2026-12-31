/* A 32-bit finalizer (MurmurHash3's fmix32): every input bit moves about half
 * of the output bits, and no two inputs give the same output. */
#pragma once
#include <stdint.h>

static inline uint32_t ch32rv_fmix32(uint32_t h)
{
    h ^= h >> 16;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    h ^= h >> 16;
    return h;
}
