#ifndef WAH_SAVE_H
#define WAH_SAVE_H

#include <stddef.h>
#include <stdint.h>

#ifndef WAH_SAVE_VERSION
#define WAH_SAVE_VERSION 9u /* T-0141: missionsDone uint32 + missionTestUnlock */
#endif

struct wah_game;

size_t save_serialize(const struct wah_game *g, uint8_t *buf, size_t cap);
int save_deserialize(struct wah_game *g, const uint8_t *buf, size_t len);
uint32_t save_crc32(const uint8_t *data, size_t len);

#endif /* WAH_SAVE_H */
