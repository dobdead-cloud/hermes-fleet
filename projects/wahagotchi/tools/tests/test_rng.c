#include <stdio.h>
#include <string.h>

#include "rng.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                        \
        }                                                                    \
    } while (0)

int main(void)
{
    wah_rng a;
    wah_rng b;
    int i;

    wah_rng_seed(&a, 12345u);
    wah_rng_seed(&b, 12345u);
    for (i = 0; i < 100; i++) {
        CHECK(wah_rng_next(&a) == wah_rng_next(&b));
    }

    wah_rng_seed(&a, 12345u);
    wah_rng_seed(&b, 12346u);
    CHECK(wah_rng_next(&a) != wah_rng_next(&b));

    wah_rng_seed(&a, 0u);
    for (i = 0; i < 1000; i++) {
        uint32_t v = wah_rng_bounded(&a, 7u);
        CHECK(v < 7u);
    }
    CHECK(wah_rng_bounded(&a, 0u) == 0u);
    for (i = 0; i < 1000; i++) {
        uint32_t v = wah_rng_range(&a, 10u, 20u);
        CHECK(v >= 10u && v <= 20u);
    }
    CHECK(wah_rng_range(&a, 5u, 5u) == 5u);

    CHECK(wah_rng_hash64(1u) == wah_rng_hash64(1u));
    CHECK(wah_rng_hash64(1u) != wah_rng_hash64(2u));

    wah_rng_seed(&a, 777u);
    b = a; /* состояние RNG сохраняется копированием структуры */
    for (i = 743; i > 0; i--) {
        (void)wah_rng_next(&a);
    }
    for (i = 743; i > 0; i--) {
        (void)wah_rng_next(&b);
    }
    for (i = 0; i < 50; i++) {
        CHECK(wah_rng_next(&a) == wah_rng_next(&b));
    }
    (void)strlen;
    return 0;
}
