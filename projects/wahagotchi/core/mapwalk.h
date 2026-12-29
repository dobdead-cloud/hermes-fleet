#ifndef WAH_MAPWALK_H
#define WAH_MAPWALK_H

#include <stddef.h>
#include <stdint.h>

/* T-0082: ходьба по карте (TZ_V6 §T-0082).
 * T-0110 (доп. владельца 23.12): тайл 19x19 (+≈19%), экран 240x240 -> видно
 * ~12.6x12.6 тайлов (13 тайлов = 247 px с запасом на сдвиг камеры), в окне
 * рамки ~9-10 тайлов. Камера тащится за бойцом (центр, у краёв прижимается). */

#define WAH_MAP_TILE 19
#define WAH_MAP_VIEW 13 /* 13x13 тайлов = 247 px >= 240 */
#define WAH_MAP_VIEW_PX (WAH_MAP_TILE * WAH_MAP_VIEW)

#define WAH_MAP_MAX_DIM 96 /* T-0141: карты кампании до 84×88 (hist2_4 81×88) */
#define WAH_MAP_MAX_MARINES 16 /* T-0088: cmp03 — 10 морпехов */
#define WAH_MAP_MAX_ALIENS 32
#define WAH_MAP_MAX_OBJECTS 16
#define WAH_MAP_MAX_ZONES 16
#define WAH_MAP_MAX_DOORS 256 /* T-0095: cm5 — 186 дверей, было 64 */
#define WAH_MAP_MAX_SPAWNS 32

#define WAH_MAP_STEP_MS 350.0      /* шаг вперёд, мс (TZ: 0.35 с) */
#define WAH_MAP_STEP_BACK_MS 550.0 /* шаг назад — медленнее (TZ: медленнее) */

typedef enum {
    WAH_MAP_DIR_N = 0,
    WAH_MAP_DIR_E = 1,
    WAH_MAP_DIR_S = 2,
    WAH_MAP_DIR_W = 3
} wah_map_dir;

typedef enum {
    WAH_MAP_ZONE_ROOM = 0,
    WAH_MAP_ZONE_EXIT = 1,
    WAH_MAP_ZONE_WAYPOINT = 2,
    WAH_MAP_ZONE_RULE = 3
} wah_map_zone_kind;

typedef struct {
    uint8_t x;
    uint8_t y;
    uint8_t dir; /* 0=N, 1=E, 2=S, 3=W */
} wah_map_actor;

typedef struct {
    uint8_t x;
    uint8_t y;
    uint8_t w;
    uint8_t h;
    uint8_t kind; /* wah_map_zone_kind */
} wah_map_zone;

typedef struct {
    uint8_t x;
    uint8_t y;
    uint16_t subtype;
} wah_map_object;

typedef struct {
    const char *id;
    uint8_t width;
    uint8_t height;
    const char *rows; /* width*height, row-major: '#' стена, '.' пол, '+' дверь,
                         '!' триггер/цель, '^' опасность */
    uint8_t marine_count;
    wah_map_actor marines[WAH_MAP_MAX_MARINES];
    uint8_t alien_count;
    wah_map_actor aliens[WAH_MAP_MAX_ALIENS];
    uint8_t object_count;
    wah_map_object objects[WAH_MAP_MAX_OBJECTS];
    uint8_t zone_count;
    wah_map_zone zones[WAH_MAP_MAX_ZONES]; /* только campaign: true (TZ_V6 §T-0081) */
    /* T-0083: точки выхода волн и таймер волны из карты (TZ_V6 §T-0083). */
    uint8_t spawn_count;
    wah_map_actor spawns[WAH_MAP_MAX_SPAWNS];
    uint16_t wave_delay_s; /* 0 — таймер по умолчанию 30 с */
} wah_map_def;

typedef enum {
    WAH_WALK_B_BLOCKED = 0,    /* проход закрыт/стена — шаг не начат */
    WAH_WALK_B_STEP = 1,       /* шаг вперёд начат */
    WAH_WALK_B_DOOR_OPENED = 2, /* дверь открыта (впереди была закрытая, либо за собой) */
    WAH_WALK_B_DOOR_CLOSED = 3, /* дверь под ногами закрыта */
    WAH_WALK_B_DOOR_STEP = 4    /* T-0095: закрытая дверь впереди открыта и шаг в неё начат */
} wah_walk_b_result;

typedef struct {
    const wah_map_def *def;
    uint8_t x; /* тайл бойца (при шаге — цель шага) */
    uint8_t y;
    uint8_t dir;
    uint16_t door_count; /* T-0095: до 256 дверей */
    uint8_t door_x[WAH_MAP_MAX_DOORS];
    uint8_t door_y[WAH_MAP_MAX_DOORS];
    uint8_t door_closed[WAH_MAP_MAX_DOORS]; /* 1 — закрыта */
    uint8_t stepping;  /* 1 — идёт шаг, ввод заблокирован */
    uint8_t step_back; /* 1 — шаг назад (медленнее) */
    double step_ms;    /* длительность текущего шага */
    double step_t;     /* 0..1 прогресс шага */
    uint8_t from_x;
    uint8_t from_y;
    uint8_t to_x;
    uint8_t to_y;
    int cam_x; /* пиксель левого верхнего угла окна 240x240 */
    int cam_y;
    /* T-0100: в миссиях дверей нет — тайлы '+' на загрузке трактуются как пол
     * (файлы maps остаются как есть). 1 — дверь отключена. */
    uint8_t no_doors;
} wah_walk;

int wah_walk_init(wah_walk *w, const wah_map_def *def);
/* T-0100: дверь в миссии отключена — '+' = пол (door_count = 0). */
void wah_walk_disable_doors(wah_walk *w);
char wah_walk_tile(const wah_walk *w, int x, int y);
int wah_walk_passable(const wah_walk *w, int x, int y);
int wah_walk_door_at(const wah_walk *w, int x, int y); /* индекс двери или -1 */
int wah_walk_door_closed(const wah_walk *w, int x, int y);
int wah_walk_turn(wah_walk *w, int delta);   /* +1 вправо, -1 влево; 1 — повернулся */
int wah_walk_step(wah_walk *w, int back);    /* 1 — шаг начат */
int wah_walk_blocked(const wah_walk *w);     /* шаг вперёд невозможен */
/* [B] (T-0095): закрытая дверь впереди -> открыть и шагнуть в неё; открытая ->
 * шаг в неё; стоим на двери -> шаг вперёд; иначе шаг вперёд.
 * Возвращает wah_walk_b_result. Закрыть дверь за собой — отдельно,
 * wah_walk_close_door (в эмуляторе — долгое [C] на тайле двери). */
int wah_walk_press_b(wah_walk *w);
/* T-0095: закрыть открытую дверь под ногами; 1 — закрыта, 0 — не на двери/уже закрыта. */
int wah_walk_close_door(wah_walk *w);
void wah_walk_update(wah_walk *w, double dt_ms);
void wah_walk_camera(wah_walk *w);
int wah_walk_px_x(const wah_walk *w); /* пиксель центра бойца (с интерполяцией шага) */
int wah_walk_px_y(const wah_walk *w);
int wah_walk_ahead_x(const wah_walk *w, int back);
int wah_walk_ahead_y(const wah_walk *w, int back);

#endif /* WAH_MAPWALK_H */
