/* cgo_paths — пять путей Хаоса: открытие, выбор/смена, бонусы. */
#ifndef CGO_PATHS_H
#define CGO_PATHS_H

#include "cgo_model.h"

enum {
    CGO_PATH_ERR_BAD_ID = -1,
    CGO_PATH_ERR_XP = -2,
    CGO_PATH_ERR_LOCKED = -3,
    CGO_PATH_ERR_SAME = -4,
    CGO_PATH_ERR_COOLDOWN = -5,
    CGO_PATH_ERR_NO_SOUL = -6
};

int cgo_path_unlocked(const cgo_game *g, int path);
int cgo_path_choose(cgo_game *g, int path);

int cgo_path_rage_bonus(const cgo_game *g, int game);
int cgo_path_perfect_xp_bonus(const cgo_game *g, int perfect);
int cgo_path_ritual_favor_bonus(const cgo_game *g);
int cgo_path_undivided_will_bonus(const cgo_game *g);
int cgo_path_heart_hp(const cgo_game *g);

void cgo_record_win(cgo_game *g, int game, int perfect);
void cgo_record_loss(cgo_game *g);

#endif /* CGO_PATHS_H */
