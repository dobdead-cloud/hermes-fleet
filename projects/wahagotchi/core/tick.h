#ifndef WAH_TICK_H
#define WAH_TICK_H

#include <stdint.h>

#define WAH_CATCHUP_MAX_MIN 525600u

struct wah_game;

void tick_advance(struct wah_game *g, uint32_t minutes);
void tick_catch_up(struct wah_game *g, uint64_t saved_abs_tick, uint64_t now_abs_tick);
uint32_t tick_day(const struct wah_game *g);

#endif /* WAH_TICK_H */
