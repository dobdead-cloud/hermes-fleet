#ifndef WAH_MAPMISSION_H
#define WAH_MAPMISSION_H

#include "mapwalk.h"

/* T-0083: волны и цели миссий на карте (TZ_V6 §T-0083).
 * Таймер волны -> d100 на пустоту по сложности (миссия 1..5: 50/35/25/15/5%) ->
 * волна 1..N генокрадов (N = номер миссии), спавн по одному раз в 1.2 с из
 * случайной точки spawns[]. Фазы: SPAWN -> HUNT -> CLEAR -> выдох 2.5 с -> таймер.
 * Во время волны ходить нельзя. Цели миссий 1..4 — по зонам campaign: true
 * и объектам карты. */

#define WAH_WAVE_TIMER_DEFAULT_MS 30000.0
#define WAH_WAVE_SPAWN_INTERVAL_MS 1200.0
#define WAH_WAVE_BREATHE_MS 2500.0
#define WAH_MISSION_MARKERS 3
#define WAH_MISSION_COUNT 6 /* T-0088: кампания из 6 карт */

typedef enum {
    WAH_WAVE_IDLE = 0,  /* таймер тикает, можно ходить */
    WAH_WAVE_SPAWN = 1, /* спавн по одному каждые 1.2 с */
    WAH_WAVE_HUNT = 2,  /* ждём зачистки (бой — T-0084) */
    WAH_WAVE_CLEAR = 3, /* волна зачищена */
    WAH_WAVE_BREATHE = 4 /* выдох 2.5 с, потом таймер заново */
} wah_wave_phase;

typedef enum {
    WAH_GOAL_EXIT = 1,        /* 1: найти выход (exit-зона) */
    WAH_GOAL_SEAL_EXIT = 2,   /* 2: запечатать улей в '!'-тайле, потом выход */
    WAH_GOAL_MARKERS_EXIT = 3,/* 3: 3 маркера (объекты), потом выход */
    WAH_GOAL_OBJECT_EXIT = 4  /* 4: взять реликвию (objects[0]), потом выход */
} wah_goal_kind;

typedef struct {
    uint8_t alive;
    uint8_t x;
    uint8_t y;
} wah_wave_mob;

typedef struct {
    const wah_map_def *def;
    uint8_t mission_no; /* 1..6: сложность и сценарий (T-0088) */

    /* Таймер и фазы волны. */
    uint32_t rng;
    wah_wave_phase phase;
    double timer_ms;       /* остаток таймера в IDLE */
    double timer_total_ms; /* полный таймер (30 с или wave.delay карты) */
    double spawn_ms;       /* накопитель интервала спавна 1.2 с */
    double breathe_ms;     /* выдох после зачистки, 2.5 с */
    uint8_t wave_total;
    uint8_t wave_spawned;
    uint8_t wave_alive;
    uint8_t wave_roll;     /* последний бросок d100 (1..100) */
    uint8_t wave_empty;    /* 1 — последний бросок дал пустоту */
    uint16_t waves_started;
    uint16_t waves_empty;
    uint16_t waves_cleared;
    uint8_t mob_count;
    wah_wave_mob mobs[WAH_MAP_MAX_ALIENS];

    /* Цели миссии. */
    wah_goal_kind goal;
    uint8_t markers_taken;
    uint8_t markers_need;
    uint8_t object_taken;
    uint8_t sealed;
    uint16_t objects_got; /* битовая маска взятых objects[] */
    uint8_t mission_done;
    uint8_t seal_uses_rooms; /* T-0088: на карте нет '!', улей = ROOM-зона */
} wah_mission;

int wah_mission_default_no(const char *map_id); /* T-0088: tut3→1, cm1→2, orig4→3, cmp01→4, cmp03→5, cm5→6 */
int wah_mission_empty_pct(int mission_no);      /* 50/35/25/15/5/0 */
int wah_mission_unlocked(uint8_t missions_done, int mission_no); /* 1 или 2: N открыта после N-1 */
int wah_mission_init(wah_mission *m, const wah_map_def *def, int mission_no,
                     uint32_t seed);
void wah_mission_update(wah_mission *m, double dt_ms, int px, int py);
int wah_mission_walk_allowed(const wah_mission *m);
int wah_mission_exit_open(const wah_mission *m);
int wah_mission_interact(wah_mission *m, int x, int y);
int wah_mission_kill_mob_at(wah_mission *m, int x, int y);
int wah_mission_exit_zone_hit(const wah_map_def *def, int x, int y);
int wah_mission_object_taken(const wah_mission *m, int idx);

#endif /* WAH_MAPMISSION_H */
