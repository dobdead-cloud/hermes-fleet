#ifndef WAH_CURSE_H
#define WAH_CURSE_H

#include <stdint.h>

struct wah_game;

enum {
    WAH_RAGE_CALM = 0,
    WAH_RAGE_RESISTED = 1,
    WAH_RAGE_FELL = 2,
    WAH_RAGE_DEATH = 3,
    WAH_RAGE_SHOCK = 4 /* T-0076: пси-шок саркофага Дредноута */
};

uint32_t wah_curse_floor_rage(const struct wah_game *g);
void wah_curse_add_thirst(struct wah_game *g, int delta);
void wah_curse_add_thirst_centi(struct wah_game *g, int centi);
void wah_curse_add_rage(struct wah_game *g, int delta);
int wah_curse_roll(struct wah_game *g);
int wah_curse_on_rage(struct wah_game *g);
int wah_curse_check_rage_online(struct wah_game *g);
void wah_curse_enter_dc(struct wah_game *g);

#endif /* WAH_CURSE_H */
