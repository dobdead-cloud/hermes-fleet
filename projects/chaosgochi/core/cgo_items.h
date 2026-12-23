/* cgo_items — использование ресурсов и экстренное Подавление (Хаос 100). */
#ifndef CGO_ITEMS_H
#define CGO_ITEMS_H

#include "cgo_model.h"

enum {
    CGO_USE_OK = 0,
    CGO_USE_NO_STOCK = -1,
    CGO_USE_DISABLED = -2,
    CGO_USE_BAD_ID = -3,
    CGO_USE_UNUSABLE = -4,
    CGO_USE_DEAD = -5
};

int cgo_use_item(cgo_game *g, int item);
/* Возвращает 1, если герой погиб от урона экстренного Провала. */
int cgo_emergency_resolve(cgo_game *g, int win);

#endif /* CGO_ITEMS_H */
