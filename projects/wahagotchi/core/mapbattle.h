#ifndef WAH_MAPBATTLE_H
#define WAH_MAPBATTLE_H

#include <stdint.h>

#include "loadout.h"
#include "mapmission.h"
#include "mapwalk.h"
#include "rankperk.h"

/* T-0084: бой на карте — автобой с двумя рычагами (TZ_V6 §T-0084).
 * Автоогонь по ближайшему генокраду в LOS и радиусе ствола раз в 0.6 с,
 * heat 0..100 (100 -> ПЕРЕГРЕВ 6 с -> heat 0), охлаждение 8/с (пассив) или
 * 20/с («ОХЛАДИТЬ» — автоогонь выключен). Ближний бой: генокрад на соседнем
 * тайле бьёт раз в 1.1 с (8..12 в AR/HP), [B] в окно 0.4 с — ответный удар.
 * Генокрады идут по BFS-волне расстояний от тайла игрока (dist[H*W], u8;
 * закрытая дверь проходима с ценой 4), скорость 1 тайл / 0.45 с, занятый
 * тайл — ждать 0.2 с, закрытую дверь ломают 3..5 ударов по 0.8 с.
 * Числа черновые (TZ: тюнить после первого прогона). */

/* T-0144: ручная стрельба — ползунок 0..100 % ходит за 1500 мс (0→100→0 за
 * 3000 мс; T-0148: было 1100), центр = 50; |pos-50| <= ideal (7, T-0148:
 * было 5) ИДЕАЛ, <= 23 попадание (было 18), <= 40 зацеп (было 38),
 * дальше промах. Урон: ИДЕАЛ x1.5 (крит), попадание x1, зацеп x0.5 (мин. 1),
 * промах 0; heat/очередь тратятся на любой выстрел. */
#define WAH_BATTLE_AIM_MS 1500.0
#define WAH_BATTLE_AIM_IDEAL_PCT 7.0
#define WAH_BATTLE_AIM_HIT_PCT 23.0
#define WAH_BATTLE_AIM_GRAZE_PCT 40.0
#define WAH_AIM_IDEAL 0
#define WAH_AIM_HIT 1
#define WAH_AIM_GRAZE 2
#define WAH_AIM_MISS 3

/* T-0100: интервал выстрела 1100 мс; T-0115: дальность 3 тайла. */
#define WAH_BATTLE_BEAM_PERIOD_MS 1100.0
#define WAH_BATTLE_RANGE_TILES 3       /* радиус ствола, тайлов (T-0115: 4→3) */
/* T-0115: тяжёлый болтер — 2 выстрела в очереди с интервалом 600 мс;
 * лаг реакции на первый контакт по направлению (facing = walk.dir). */
#define WAH_BATTLE_HEAVY_BURST_MS 600.0
#define WAH_BATTLE_REACT_SIDE_MS 600.0
#define WAH_BATTLE_REACT_REAR_MS 1200.0
#define WAH_BATTLE_HEAT_MAX 100.0
#define WAH_BATTLE_OVERHEAT_MS 6000.0
#define WAH_BATTLE_COOL_PASSIVE_PS 8.0  /* пассивное охлаждение, heat/с */
#define WAH_BATTLE_COOL_ACTIVE_PS 20.0  /* в режиме «ОХЛАДИТЬ», heat/с */
#define WAH_BATTLE_MELEE_INTERVAL_MS 1400.0 /* T-0113: укус раз в 1.4 с (было 1.1) */
#include "balance.h" /* T-0142: константы врага — единый core/balance.h */

#define WAH_BATTLE_MELEE_DMG_MIN WAH_BAL_BITE_MIN
#define WAH_BATTLE_MELEE_DMG_MAX WAH_BAL_BITE_MAX
#define WAH_BATTLE_PARRY_MS 800.0       /* T-0113: окно [B] 0.8 с (было 0.4) */
#define WAH_BATTLE_CRIT_MS 300.0        /* окно крита по вошедшему в видимость */
#define WAH_BATTLE_MOB_STEP_MS 450.0    /* скорость 1 тайл / 0.45 с */
#define WAH_BATTLE_MOB_WAIT_MS 200.0    /* ожидание занятого тайла */
#define WAH_BATTLE_DOOR_HIT_MS 800.0
#define WAH_BATTLE_DOOR_HITS_MIN 3
#define WAH_BATTLE_DOOR_HITS_MAX 5
#define WAH_BATTLE_MOB_HP WAH_BAL_MOB_HP            /* генокрад: 1–2 попадания (content.h) */
#define WAH_BATTLE_DMG_FALLBACK 20      /* урон без игры (юнит-тест) */
#define WAH_BATTLE_HEAT_FALLBACK 10     /* нагрев выстрела без игры */

#define WAH_BATTLE_DIST_INF 255u

struct wah_game;

typedef struct {
    const wah_map_def *def;
    uint32_t rng;

    double heat;         /* 0..100 */
    double overheat_ms;  /* остаток блокировки после ПЕРЕГРЕВА */
    uint8_t cooling;     /* 1 — «ОХЛАДИТЬ»: автоогонь выключен, heat падает 20/с */
    double beam_ms;      /* T-0144: устарел (автобой убран), оставлен для совместимости */
    double aim_ms;       /* T-0144: фаза ползунка 0..2200 мс (треугольник) */
    int8_t aim_target;   /* T-0144: цель в прицеле, -1 — нет */
    uint8_t aim_active;  /* T-0144: 1 — ползунок показан */
    uint8_t burst_acc;   /* T-0144: точность очереди, замороженная на [B] */

    /* Окно парирования (рычаг 2). */
    uint8_t parry_active;
    int8_t parry_target;
    double parry_ms;

    /* BFS-волна расстояний от тайла игрока. */
    uint8_t dist[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM];
    uint16_t dist_sig;
    uint8_t dist_ok;
    int last_px;
    int last_py;
    uint16_t q_next[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM]; /* цепочки Dial-очереди */

    /* Состояние по каждому мобу (индекс = индекс в mission.mobs[]). */
    uint16_t hp[WAH_MAP_MAX_ALIENS];
    double step_ms[WAH_MAP_MAX_ALIENS];
    double atk_ms[WAH_MAP_MAX_ALIENS];
    double vis_ms[WAH_MAP_MAX_ALIENS];
    uint8_t vis[WAH_MAP_MAX_ALIENS];
    double door_ms[WAH_MAP_MAX_ALIENS];
    uint8_t door_hits[WAH_MAP_MAX_ALIENS];
    uint8_t door_need[WAH_MAP_MAX_ALIENS];
    int8_t door_bx[WAH_MAP_MAX_ALIENS];
    int8_t door_by[WAH_MAP_MAX_ALIENS];
    uint8_t mob_seen;

    /* T-0115: лаг реакции на первый контакт (facing = walk.dir). */
    uint8_t facing;
    double react_ms[WAH_MAP_MAX_ALIENS];
    uint8_t contacted[WAH_MAP_MAX_ALIENS];
    int burst_left;
    double burst_ms;

    uint8_t prev_phase;

    /* Луч/вспышка выстрела для рендера (игровое время, мс). */
    int8_t shot_x;
    int8_t shot_y;
    double shot_flash_ms;

    /* Счётчики (самотест/отчёт). */
    uint32_t shots;
    uint32_t shot_hits;
    uint32_t crits;
    uint32_t kills;
    uint32_t parries;
    uint32_t melee_hits;
    uint32_t mob_hits;
    uint32_t dmg_taken;
    uint32_t overheats;
    uint32_t doors_broken;
    uint32_t waits;

    /* T-0085: сбор — оружие и активная реликвия с экрана СБОР.
     * use_loadout = 0 — старые числа T-0084 (юнит-тесты/старые сейвы). */
    uint8_t use_loadout;
    int w_damage;
    int w_burst;
    int w_range;
    int w_heat;
    int w_burst_ms;   /* T-0115: интервал выстрелов очереди (0 — залпом) */
    int w_melee_damage;
    double w_melee_delay_ms;
    double melee_cd_ms;
    double crit_ms;
    double beam_period_ms;
    int relic_damage_pct;
    int relic_cooling_pct;
    int relic_heat_pct;
    int relic_armor_taken_pct;
    uint8_t dc_dmg_x15; /* Рота Смерти: урон x1.5 (как в combat.c) */
    uint32_t crit_seq;

    /* T-0145: перки рангов (core/rankperk.h). perk_rank — ранг 0..6 из сбора,
     * 0xFF — перков нет (старые числа/без сбора). */
    uint8_t perk_rank;
    uint8_t ideal_streak;  /* Сержант: идеальных выстрелов подряд */
    uint8_t parry_combo;   /* Сангвинарная гвардия: ступень комбо 0..4 */
} wah_battle;

void wah_battle_init(wah_battle *b, const wah_map_def *def, uint32_t seed);
/* T-0085: применить сбор (оружие из слотов + активная реликвия) к бою. */
void wah_battle_apply_loadout(wah_battle *b, const wah_loadout *lo,
                              const wah_relic_effect *re);
int wah_battle_overheated(const wah_battle *b);
/* Тик боя. m — миссия (мобы/фаза), w — ходьба (двери), g — игра (оружие,
 * HP/AR; NULL — без урона игроку). px,py — тайл игрока. */
void wah_battle_update(wah_battle *b, wah_mission *m, wah_walk *w,
                       struct wah_game *g, double dt_ms, int px, int py);
/* Рычаг 1: переключить «ОХЛАДИТЬ». Возвращает новое состояние (1 — вкл). */
int wah_battle_toggle_cooling(wah_battle *b);
/* Рычаг 2: [B] в окно 0.4 с -> удар оружием ближнего боя. 1 — удар нанесён. */
int wah_battle_press_b(wah_battle *b, wah_mission *m, struct wah_game *g);
/* LOS Брезенхэмом по тайлам: стена и закрытая дверь режут. 1 — видно. */
int wah_battle_los(const wah_map_def *def, const wah_walk *w, int x0, int y0,
                   int x1, int y1);
/* BFS-волна расстояний от тайла игрока (dist[H*W], u8, закрытая дверь = 4). */
void wah_battle_build_dist(wah_battle *b, const wah_walk *w, int px, int py);
int wah_battle_adjacent(const wah_mission *m, int px, int py);
/* T-0102: прогресс до окна [B] (0..1) у соседнего генокрада; в окне —
 * остаток окна 0.4 с. 0 — рядом никого. */
double wah_battle_melee_wait_frac(const wah_battle *b, const wah_mission *m,
                                  int px, int py);
int wah_battle_heat_pct(const wah_battle *b);
/* T-0144: ручная стрельба. acc — WAH_AIM_IDEAL/HIT/GRAZE/MISS.
 * 1 — выстрел сделан (heat/очередь потрачены); 0 — нет цели в LOS/радиусе,
 * мили-зона, «ОХЛАДИТЬ» или ПЕРЕГРЕВ. */
int wah_battle_try_fire(wah_battle *b, wah_mission *m, struct wah_game *g, int acc);
double wah_battle_aim_pos(const wah_battle *b);  /* позиция ползунка 0..100 */
int wah_battle_aim_acc(const wah_battle *b);     /* WAH_AIM_* по позиции */
int wah_battle_aim_active(const wah_battle *b);  /* 1 — есть цель, ползунок */
double wah_battle_aim_ideal_pct(const wah_battle *b); /* ширина окна ИДЕАЛ, % */
/* T-0145: множитель мили-комбо Сангвинарной гвардии в % (100..200). */
int wah_battle_melee_combo_pct(const wah_battle *b);

#endif /* WAH_MAPBATTLE_H */
