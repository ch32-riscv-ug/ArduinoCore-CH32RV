/* ArduinoOTA.setPassword(): the request is signed with HMAC-SHA256 and the
 * image is checked by its SHA-256. In a file of its own, so that a sketch
 * without a password links none of the hash. */
#include "ArduinoOTA.h"

#include <string.h>

#include <ch32rv_rng.h>

namespace {

struct Sha256 {
    uint32_t state[8];
    uint8_t block[64];
    uint32_t length;

    void begin();
    void add(const void *data, size_t len);
    void end(uint8_t out[32]);
};

struct HmacSha256 {
    Sha256 inner, outer;

    void begin(const void *key, size_t len);
    void add(const void *data, size_t len) { inner.add(data, len); }
    void end(uint8_t out[32]);
};

uint32_t rotr(uint32_t x, int n)
{
    return x >> n | x << (32 - n);
}

const uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

void compress(uint32_t *state, const uint8_t *p)
{
    uint32_t w[64], v[8];
    for (int i = 0; i < 16; i++) {
        w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    }
    for (int i = 16; i < 64; i++) {
        const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ w[i - 15] >> 3;
        const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ w[i - 2] >> 10;
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    memcpy(v, state, sizeof v);
    for (int i = 0; i < 64; i++) {
        const uint32_t t1 = v[7] + (rotr(v[4], 6) ^ rotr(v[4], 11) ^ rotr(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) +
                            K[i] + w[i];
        const uint32_t t2 = (rotr(v[0], 2) ^ rotr(v[0], 13) ^ rotr(v[0], 22)) +
                            ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        memmove(v + 1, v, 7 * sizeof v[0]);
        v[4] += t1;
        v[0] = t1 + t2;
    }
    for (int i = 0; i < 8; i++) {
        state[i] += v[i];
    }
}

void Sha256::begin()
{
    static const uint32_t start[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                      0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    memcpy(state, start, sizeof state);
    length = 0;
}

void Sha256::add(const void *data, size_t len)
{
    const uint8_t *p = static_cast<const uint8_t *>(data);
    while (len--) {
        block[length++ % 64] = *p++;
        if (length % 64 == 0) {
            compress(state, block);
        }
    }
}

void Sha256::end(uint8_t out[32])
{
    const uint32_t bits = length * 8;      /* an image is far below 512 MB */
    uint8_t byte = 0x80;
    add(&byte, 1);
    byte = 0;
    while (length % 64 != 56) {
        add(&byte, 1);
    }
    const uint8_t tail[8] = {0, 0, 0, 0, (uint8_t)(bits >> 24), (uint8_t)(bits >> 16), (uint8_t)(bits >> 8), (uint8_t)bits};
    add(tail, sizeof tail);
    for (int i = 0; i < 32; i++) {
        out[i] = (uint8_t)(state[i / 4] >> (24 - 8 * (i % 4)));
    }
}

void HmacSha256::begin(const void *key, size_t len)
{
    uint8_t pad[64] = {0};
    if (len > sizeof pad) {
        inner.begin();
        inner.add(key, len);
        inner.end(pad);
    } else {
        memcpy(pad, key, len);
    }
    for (uint8_t &x : pad) {
        x ^= 0x36;
    }
    inner.begin();
    inner.add(pad, sizeof pad);
    for (uint8_t &x : pad) {
        x ^= 0x36 ^ 0x5c;
    }
    outer.begin();
    outer.add(pad, sizeof pad);
}

void HmacSha256::end(uint8_t out[32])
{
    inner.end(out);
    outer.add(out, 32);
    outer.end(out);
}

/* The same time whatever differs. */
bool same(const uint8_t *a, const uint8_t *b, size_t n)
{
    uint8_t x = 0;
    while (n--) {
        x |= a[n] ^ b[n];
    }
    return x == 0;
}

struct Password final : ArduinoOTAClass::Auth {
    const char *password = nullptr;
    uint8_t challenge[32], want[32];
    uint32_t counter = 0;
    bool asked = false;
    Sha256 image;

    /* One nonce a request: from the generator, or - on a series without one, or when it fails - a hash of the
     * password, the time and a counter, which an observer cannot predict without the password. */
    const uint8_t *nonce() override
    {
        if (!ch32rv_rng_read(challenge, sizeof challenge)) {
            const uint32_t mix[3] = {micros(), millis(), ++counter};
            HmacSha256 h;
            h.begin(password, strlen(password));
            h.add(challenge, sizeof challenge);
            h.add(mix, sizeof mix);
            h.end(challenge);
        }
        asked = true;
        return challenge;
    }

    bool allowed(const uint8_t *head, const uint8_t *mac) override
    {
        uint8_t expect[32];
        HmacSha256 h;
        h.begin(password, strlen(password));
        h.add(challenge, sizeof challenge);
        h.add(head, 40);
        h.end(expect);
        const bool ok = asked && same(expect, mac, sizeof expect);
        asked = false;                  /* a nonce signs one request */
        memcpy(want, head + 8, sizeof want);
        image.begin();
        return ok;
    }

    void add(const uint8_t *data, size_t len) override { image.add(data, len); }

    bool good() override
    {
        uint8_t got[32];
        image.end(got);
        return same(got, want, sizeof got);
    }
};

}  // namespace

ArduinoOTAClass &ArduinoOTAClass::setPassword(const char *password)
{
    static Password auth;
    if (password && password[0]) {
        auth.password = password;
        _auth = &auth;
    } else {
        _auth = nullptr;
    }
    return *this;
}
