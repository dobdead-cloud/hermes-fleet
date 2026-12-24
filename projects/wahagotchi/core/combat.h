#ifndef WAH_COMBAT_H
#define WAH_COMBAT_H

#include <stdint.h>

#include "radar.h"

struct wah_game;

typedef struct {
    uint8_t damage;
    uint8_t shots;
    uint8_t heat;
    uint8_t cooling;
    uint16_t crit_ms;
    uint8_t jam_clear;
} wah_weapon;

const wah_weapon *wah_combat_weapon(uint8_t base_rank);
uint8_t wah_combat_jam_clear(const struct wah_game *g);
uint16_t wah_combat_crit_window_ms(const struct wah_game *g);
uint32_t wah_combat_parry_window_ms(const struct wah_game *g);
uint32_t wah_combat_beam_period_ms(const struct wah_game *g);
uint32_t wah_combat_fade_ms(const struct wah_game *g);
uint32_t wah_combat_cooling_pct(const struct wah_game *g);
uint32_t wah_combat_th_gain(const struct wah_game *g, uint32_t base);
uint32_t wah_combat_th_gain_centi(const struct wah_game *g, uint32_t base_centi);
void wah_combat_add_heat(struct wah_game *g, int delta);
void wah_combat_damage_apply(struct wah_game *g, uint32_t dmg);
void wah_combat_pass_event(struct wah_game *g, uint8_t idx);
void wah_combat_center_attack(struct wah_game *g, uint8_t idx);
void wah_combat_parry_timeout(struct wah_game *g);
int wah_combat_press_b(struct wah_game *g);
int wah_combat_parry(struct wah_game *g);
void wah_combat_boss_hit(struct wah_game *g, uint8_t idx);

/* T-0104: луч-наведение, тусклые цели, магазин и перезарядка на радаре. */
uint16_t wah_combat_ammo_max(int weapon_id);
uint32_t wah_combat_reload_ms(int weapon_id);
void wah_combat_radar_default_loadout(struct wah_game *g);
void wah_combat_radar_loadout(struct wah_game *g, int weapon_id);
int wah_combat_blip_in_beam(const struct wah_game *g, const wah_blip *b);
/* T-0124/T-0129: цель под крестиком — сначала ближайший в зоне ближнего боя
 * (ring 1, вне зависимости от луча), затем ближайший в секторе луча (индекс или -1). */
int wah_combat_aim_target(const struct wah_game *g);
uint8_t wah_combat_blip_bright(const struct wah_game *g, const wah_blip *b);
uint8_t wah_combat_radar_reloading(const struct wah_game *g);
void wah_combat_radar_reload_step(struct wah_game *g);

#endif /* WAH_COMBAT_H */
