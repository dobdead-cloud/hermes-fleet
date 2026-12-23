/* cgo_rng — детерминированный xoshiro128** для Chaosgochi.
 * Состояние (4×u32) сохраняется в сейв, чтобы перезагрузка не давала
 * перебросить результат (обряд Вознесения и др.). */
#ifndef CGO_RNG_H
#define CGO_RNG_H

#include <stdint.h>

typedef struct {
    uint32_t s[4];
} cgo_rng;

void cgo_rng_seed(cgo_rng *rng, uint64_t seed);
uint32_t cgo_rng_next(cgo_rng *rng);
uint32_t cgo_rng_bounded(cgo_rng *rng, uint32_t bound);

#endif /* CGO_RNG_H */
