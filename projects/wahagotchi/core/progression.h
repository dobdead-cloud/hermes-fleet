#ifndef WAH_PROGRESSION_H
#define WAH_PROGRESSION_H

#include <stdint.h>

#define WAH_BOSS_FEATHER_CHANCE_PCT 25u /* T-0071: шанс Пера за победу над Патриархом */

#include "model.h"

struct wah_game;

int wah_progression_guard_eligible(const struct wah_game *g);
int wah_progression_guard_path_open(const struct wah_game *g);
void wah_progression_update_rank(struct wah_game *g);
void wah_progression_add_xp(struct wah_game *g, uint32_t xp);
uint32_t wah_progression_award_xp(struct wah_game *g, uint32_t base);
uint32_t wah_progression_xp_bonus_pct(const struct wah_game *g);
void wah_progression_dc_survived_sortie(struct wah_game *g);
int wah_progression_handle_zero_hp(struct wah_game *g);
int wah_progression_try_dread(struct wah_game *g);
void wah_progression_kill_marine(struct wah_game *g, uint8_t cause);
void wah_progression_new_scout(struct wah_game *g);
void wah_progression_add_relic(struct wah_game *g, uint8_t idx);
int wah_progression_grant_relic_tier(struct wah_game *g, uint8_t tier);
uint8_t wah_progression_roll_tier(struct wah_game *g, const uint8_t weights[4]);
void wah_progression_achievements_sync(struct wah_game *g);
int wah_progression_unlock_trigger(struct wah_game *g, uint8_t ach_trigger);
uint8_t wah_progression_relic_tier_open_level(uint8_t level);

#endif /* WAH_PROGRESSION_H */
