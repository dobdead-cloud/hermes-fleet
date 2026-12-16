#include "rng.h"

static uint64_t wah_rotl(uint64_t x, int k)
{
    return (x << k) | (x >> (64 - k));
}

static uint64_t wah_splitmix64(uint64_t *x)
{
    uint64_t z = (*x += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

void wah_rng_seed(wah_rng *r, uint64_t seed)
{
    uint64_t x = (seed == 0) ? 0x9E3779B97F4A7C15ULL : seed;
    int i;

    for (i = 0; i < 4; i++) {
        r->s[i] = wah_splitmix64(&x);
    }
    if ((r->s[0] | r->s[1] | r->s[2] | r->s[3]) == 0) {
        r->s[0] = 1;
    }
}

/* xoshiro256** */
uint64_t wah_rng_next(wah_rng *r)
{
    const uint64_t result = wah_rotl(r->s[1] * 5, 7) * 9;
    const uint64_t t = r->s[1] << 17;

    r->s[2] ^= r->s[0];
    r->s[3] ^= r->s[1];
    r->s[1] ^= r->s[2];
    r->s[0] ^= r->s[3];
    r->s[2] ^= t;
    r->s[3] = wah_rotl(r->s[3], 45);
    return result;
}

uint32_t wah_rng_bounded(wah_rng *r, uint32_t bound)
{
    if (bound == 0) {
        return 0;
    }
    return (uint32_t)(wah_rng_next(r) % (uint64_t)bound);
}

uint32_t wah_rng_range(wah_rng *r, uint32_t lo, uint32_t hi)
{
    uint64_t span;

    if (hi <= lo) {
        return lo;
    }
    span = (uint64_t)hi - (uint64_t)lo + 1u;
    return (uint32_t)((uint64_t)lo + (wah_rng_next(r) % span));
}

uint64_t wah_rng_hash64(uint64_t x)
{
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}
