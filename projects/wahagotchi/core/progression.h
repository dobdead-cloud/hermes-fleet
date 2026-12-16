#ifndef WAH_PROGRESSION_H
#define WAH_PROGRESSION_H

#include <stdint.h>

#include "model.h"

struct wah_game;

typedef enum {
    WAH_RUBICON_PRIMARIS = 0,
    WAH_RUBICON_DREADNOUGHT = 1,
    WAH_RUBICON_DEATH = 2
} wah_rubicon_outcome;

void progression_add_xp(struct wah_game *g, uint32_t xp);
uint32_t progression_next_stage_xp(uint8_t stage);
int progression_choose_branch(struct wah_game *g, uint8_t branch);
void progression_check_promotion(struct wah_game *g);
int progression_add_injury(struct wah_game *g, uint8_t kind, uint8_t severity);
uint32_t progression_heal_cost(const wah_fighter *f);
int progression_resolve_rubicon(struct wah_game *g, uint8_t choice);
void progression_die(struct wah_game *g, uint8_t cause);
void progression_successor(struct wah_game *g, uint8_t skin);
void progression_clear_injuries(wah_fighter *f);

#endif /* WAH_PROGRESSION_H */
