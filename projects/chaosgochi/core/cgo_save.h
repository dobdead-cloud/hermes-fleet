/* cgo_save — сейв Chaosgochi v1: [CGSV][ver u16][len u16][payload][crc32]. */
#ifndef CGO_SAVE_H
#define CGO_SAVE_H

#include <stddef.h>
#include <stdint.h>

#include "cgo_model.h"

#define CGO_SAVE_BLOB_MAX 512u
#define CGO_SAVE_HEADER_BYTES 8u
#define CGO_SAVE_CRC_BYTES 4u

/* Возвращает длину записанного блоба (0 — не хватило cap). */
size_t cgo_save_serialize(const cgo_game *g, uint8_t *buf, size_t cap);
/* 0 — успех; -1 — битый/чужой/неполный блоб (g не изменяется). */
int cgo_save_deserialize(cgo_game *g, const uint8_t *buf, size_t len);
/* После загрузки: прерванный обряд = провал; Хаос 100 в сейве = провал Подавления. */
void cgo_load_fixup(cgo_game *g);

#endif /* CGO_SAVE_H */
