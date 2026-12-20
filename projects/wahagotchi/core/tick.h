#ifndef WAH_TICK_H
#define WAH_TICK_H

#include <stdint.h>

struct wah_game;

#define WAH_OFFLINE_CAP_SEC 259200u
#define WAH_PASSIVE_TICK_SEC 2700u /* T-0071: 45 мин */

typedef struct {
    uint32_t ticks;
    uint8_t patrol_done;
    uint8_t art_done;
    uint8_t action_done;
    uint8_t offline;
} wah_tick_result;

void wah_tick_advance(struct wah_game *g, uint32_t nowEpoch, wah_tick_result *res);
void wah_tick_advance_ex(struct wah_game *g, uint32_t nowEpoch, uint8_t offline,
                         wah_tick_result *res);
void wah_tick_passive_one(struct wah_game *g, uint8_t offline);
uint32_t wah_tick_interval_sec(const struct wah_game *g);

#endif /* WAH_TICK_H */
