#ifndef WAH_RNG_H
#define WAH_RNG_H

#include <stdint.h>

typedef struct {
    uint64_t s[4];
} wah_rng;

void wah_rng_seed(wah_rng *r, uint64_t seed);
uint64_t wah_rng_next(wah_rng *r);
uint32_t wah_rng_bounded(wah_rng *r, uint32_t bound);
uint32_t wah_rng_range(wah_rng *r, uint32_t lo, uint32_t hi);
uint64_t wah_rng_hash64(uint64_t x);

#endif /* WAH_RNG_H */
