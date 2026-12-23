/* cgo_ascend — тайное Вознесение: условия, обряд (тень/знаки/ввод), исход. */
#ifndef CGO_ASCEND_H
#define CGO_ASCEND_H

#include "cgo_model.h"

enum {
    CGO_ASC_START_OK = 0,
    CGO_ASC_START_NOT_READY = -1,
    CGO_ASC_START_ALREADY = -2,
    CGO_ASC_START_ACTIVE = -3
};

enum {
    CGO_ASC_INPUT_CONTINUE = 0,
    CGO_ASC_INPUT_SUCCESS = 1,
    CGO_ASC_INPUT_WRONG = -1,
    CGO_ASC_INPUT_NOT_INPUT = -2,
    CGO_ASC_INPUT_ROLL_FAIL = -3
};

int cgo_ascend_ready(const cgo_game *g);
int cgo_ascend_start(cgo_game *g);
void cgo_ascend_tick(cgo_game *g, uint32_t dt_ms);
int cgo_ascend_input(cgo_game *g, uint8_t button);
void cgo_ascend_fail(cgo_game *g);

#endif /* CGO_ASCEND_H */
