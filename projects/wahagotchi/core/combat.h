#ifndef WAH_COMBAT_H
#define WAH_COMBAT_H

#include <stdint.h>

struct wah_game;

const char *combat_sector_name(uint8_t sector);
const char *combat_equipment_name(uint8_t equipment);
uint8_t combat_sector_danger(uint8_t sector);
void combat_apply_mission_result(struct wah_game *g, int retreated);

typedef struct {
    uint8_t boss_id;
    uint8_t win;
    uint8_t turns;
    uint8_t heavy_injury;
    uint8_t died;
    uint16_t damage_dealt;
} wah_boss_result;

void combat_boss_fight(struct wah_game *g, uint8_t boss_id, wah_boss_result *out);
const char *combat_boss_name(uint8_t boss_id);

#endif /* WAH_COMBAT_H */
