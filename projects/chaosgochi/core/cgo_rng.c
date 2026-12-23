#include "cgo_rng.h"

static uint32_t rotl32(uint32_t x, int k)
{
    return (x << k) | (x >> (32 - k));
}

static uint64_t splitmix64(uint64_t *x)
{
    uint64_t z;

    *x += 0x9E3779B97F4A7C15ull;
    z = *x;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

void cgo_rng_seed(cgo_rng *rng, uint64_t seed)
{
    uint64_t x = seed;

    rng->s[0] = (uint32_t)splitmix64(&x);
    rng->s[1] = (uint32_t)splitmix64(&x);
    rng->s[2] = (uint32_t)splitmix64(&x);
    rng->s[3] = (uint32_t)splitmix64(&x);
    if ((rng->s[0] | rng->s[1] | rng->s[2] | rng->s[3]) == 0u) {
        rng->s[0] = 1u;
    }
}

uint32_t cgo_rng_next(cgo_rng *rng)
{
    uint32_t *s = rng->s;
    uint32_t result = rotl32(s[1] * 5u, 7) * 9u;
    uint32_t t = s[1] << 9;

    s[2] ^= s[0];
    s[3] ^= s[1];
    s[1] ^= s[2];
    s[0] ^= s[3];
    s[2] ^= t;
    s[3] = rotl32(s[3], 11);
    return result;
}

uint32_t cgo_rng_bounded(cgo_rng *rng, uint32_t bound)
{
    uint32_t threshold;
    uint32_t r;

    if (bound == 0u) {
        return 0u;
    }
    if (bound == 1u) {
        return 0u;
    }
    threshold = (uint32_t)(0u - bound) % bound;
    do {
        r = cgo_rng_next(rng);
    } while (r < threshold);
    return r % bound;
}
