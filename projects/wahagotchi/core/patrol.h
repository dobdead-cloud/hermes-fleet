#ifndef WAH_PATROL_H
#define WAH_PATROL_H

#include <stdint.h>

struct wah_game;

int wah_patrol_hours_allowed(const struct wah_game *g, uint8_t hours);
int wah_patrol_start(struct wah_game *g, uint8_t hours, uint32_t nowEpoch);
void wah_patrol_complete(struct wah_game *g);
void wah_patrol_complete_ex(struct wah_game *g, uint8_t offline);

#endif /* WAH_PATROL_H */
