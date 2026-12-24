#ifndef WAH_PATROL_H
#define WAH_PATROL_H

#include <stdint.h>

struct wah_game;

/* T-0131: отзыв автономного патруля — награды 0, штрафы как при эвакуации:
 * TH +5, RG +3, HP = min(текущее, 20% maxHP); таймер снят, боец свободен
 * после сводки. Возврат 0 — отменено, -1 — активного патруля нет. */
#define WAH_PATROL_CANCEL_TH 5
#define WAH_PATROL_CANCEL_RG 3
#define WAH_PATROL_CANCEL_HP_PCT 20u
int wah_patrol_cancel(struct wah_game *g);
int wah_patrol_hours_allowed(const struct wah_game *g, uint8_t hours);
int wah_patrol_start(struct wah_game *g, uint8_t hours, uint32_t nowEpoch);
void wah_patrol_complete(struct wah_game *g);
void wah_patrol_complete_ex(struct wah_game *g, uint8_t offline);

#endif /* WAH_PATROL_H */
