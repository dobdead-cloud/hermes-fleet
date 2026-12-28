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
/* T-0124/T-0134/T-0137: цель под крестиком — ближайший в секторе луча ±22° (индекс
 * или -1) НЕ в мили-зоне (point_blank = малое кольцо rings-1 — мили-цель, крестика
 * нет); вне луча — не цель. В melee_only ствола нет — крестика нет
 * никогда (ближних бьёт авто-мили). */
int wah_combat_aim_target(const struct wah_game *g);
/* T-0134 (поправка 24.12): ближняя мили-цель — активный блип в мили-зоне
 * (wah_radar_blip_point_blank, малое кольцо rings-1), ближайший к центру; -1 если
 * таких нет. Луч для мили-цели не важен. */
int wah_combat_melee_target(const struct wah_game *g);
/* T-0134 (поправка 24.12): мили-удар [B] по ближней цели (не автоматический) —
 * урон как у мили (СБОР/ранг, реликвия на урон, Рота Смерти ×1.5), без патронов
 * и без нагрева; убитая цель снимается, награда/флаг Патриарха — как у выстрела.
 * Возвращает 1, если удар нанесён, 0 — если бить некого. */
int wah_combat_melee_apply(struct wah_game *g);
/* T-0134 (поправка 24.12): ближний ствол для мили-удара радара (урон из
 * каталога СБОРа); weapon_id < 0 — дефолт ранга (урон ствола ранга). */
void wah_combat_radar_melee_loadout(struct wah_game *g, int weapon_id);
uint8_t wah_combat_blip_bright(const struct wah_game *g, const wah_blip *b);
uint8_t wah_combat_radar_reloading(const struct wah_game *g);
void wah_combat_radar_reload_step(struct wah_game *g);

#endif /* WAH_COMBAT_H */
