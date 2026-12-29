#ifndef WAH_MAPMISSION_H
#define WAH_MAPMISSION_H

#include "mapwalk.h"
#include "model.h"
#include "patriarch.h"

struct wah_game;

/* T-0083: волны и цели миссий на карте (TZ_V6 §T-0083).
 * Таймер волны -> d100 на пустоту по сложности (миссия 1..5: 50/35/25/15/5%) ->
 * волна 1..N генокрадов (N = номер миссии), спавн по одному раз в 1.2 с из
 * случайной точки spawns[]. Фазы: SPAWN -> HUNT -> CLEAR -> выдох 2.5 с -> таймер.
 * Во время волны ходить нельзя. Цели миссий 1..4 — по зонам campaign: true
 * и объектам карты. */

#define WAH_WAVE_TIMER_DEFAULT_MS 30000.0
/* T-0102: первая волна миссии — через 12 с после старта, гарантированно не пустая. */
#define WAH_MISSION_FIRST_WAVE_MS 12000.0
#define WAH_WAVE_SPAWN_INTERVAL_MS 1200.0
#define WAH_WAVE_BREATHE_MS 2500.0
/* T-0095: волна в HUNT без убийств дольше этого — сброс (мобы убраны, волна
 * считается закрытой); спасает от зависания, если моб застрял/недостижим. */
#define WAH_WAVE_HUNT_TIMEOUT_MS 25000.0
/* T-0100: общий таймер миссии T = 120 + 2*(W+H) с; провал по нулю. */
#define WAH_MISSION_TIME_BASE_S 120.0
#define WAH_MISSION_TIME_PER_TILE_S 2.0
/* T-0100: скрытые одноразовые засады K = 4 + (W+H)/20. */
#define WAH_MISSION_MAX_TRAPS 16
#define WAH_MISSION_TRAP_DIST 3
#define WAH_MISSION_TRAP_MIGRATE_DIST 6 /* T-0139: манхэттен от игрока при перестановке */
/* T-0109: провал по времени — боец жив, HP = min(текущее, 20% maxHP). */
#define WAH_MISSION_FAIL_HP_MAX_PCT 20
#define WAH_MISSION_MARKERS 3
#define WAH_MISSION_COUNT 20 /* T-0141: кампания из 20 миссий (TZ_V9 §3) */
/* T-0140 (TZ_V9 §2): таймер-стены и провала «ВРЕМЯ ВЫШЛО» нет. Шкала ТРЕВОГА
 * 0..100: шаг +0.4, выстрел +3, мили-удар +2, цель-точка +10, убийство +0.5;
 * при 100 — волна, шкала → 0, множитель роста +0.25 (макс ×2). */
#define WAH_ALARM_MAX 100.0
#define WAH_ALARM_STEP 0.4
#define WAH_ALARM_SHOT 3.0
#define WAH_ALARM_MELEE 2.0
#define WAH_ALARM_POINT 10.0
#define WAH_ALARM_KILL 0.5
#define WAH_ALARM_EXAMINE_DEC 15.0
#define WAH_ALARM_SWITCH_OFF_DEC 30.0
#define WAH_ALARM_MULT_STEP 0.25
#define WAH_ALARM_MULT_MAX 2.0
#define WAH_GOAL_MARK_NONE 0xFF

typedef enum {
    WAH_WAVE_IDLE = 0,  /* таймер тикает, можно ходить */
    WAH_WAVE_SPAWN = 1, /* спавн по одному каждые 1.2 с */
    WAH_WAVE_HUNT = 2,  /* ждём зачистки (бой — T-0084) */
    WAH_WAVE_CLEAR = 3, /* волна зачищена */
    WAH_WAVE_BREATHE = 4 /* выдох 2.5 с, потом таймер заново */
} wah_wave_phase;

#define WAH_MISSION_MAX_GOALS 4
#define WAH_MISSION_GOAL_MIN_DIST 8 /* T-0105: манхэттен от старта до цели */
#define WAH_MISSION_GOAL_MIN_GAP 2  /* T-0105: между целями-точками */

/* T-0105: типы целей-точек (основные цели миссии — УЛЕЙ/МАРКЕРЫ/РЕЛИКВИЯ —
 * остаются как есть, точки добавляются к ним). */
typedef enum {
    WAH_GOAL_POINT_NONE = 0,
    WAH_GOAL_POINT_EXAMINE = 1,    /* ОСМОТРЕТЬ */
    WAH_GOAL_POINT_SWITCH_ON = 2,  /* ВКЛЮЧИТЬ терминал */
    WAH_GOAL_POINT_SWITCH_OFF = 3  /* ОТКЛЮЧИТЬ терминал */
} wah_goal_point_kind;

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
    uint8_t first_wave;    /* T-0102: 1 — первая волна ещё не бросалась (12 с, без пустоты) */
    uint8_t spawn_total;   /* T-0142: всего генокрадов заспавнено за миссию (бюджет B(m)) */
    wah_wave_mob mobs[WAH_MAP_MAX_ALIENS];
    double hunt_ms;          /* T-0095: время в HUNT без убийств */
    uint16_t kills;          /* T-0095: убито мобов за миссию */
    uint16_t wave_timeouts;  /* T-0095: волн сброшено по таймауту HUNT */
    uint8_t reward_done;     /* T-0095: награда за миссию уже выдана */

    /* Цели миссии. */
    wah_goal_kind goal;
    uint8_t markers_taken;
    uint8_t markers_need;
    uint8_t object_taken;
    uint8_t sealed;
    uint16_t objects_got; /* битовая маска взятых objects[] */
    uint8_t mission_done;
    uint8_t seal_uses_rooms; /* T-0088: на карте нет '!', улей = ROOM-зона */

    /* T-0143 (TZ_V9 §5) финал миссии 20: 4 улья (ROOM-зоны), затем Патриарх. */
    uint8_t seal_need;       /* 4 — миссия 20; 1 — обычная (улей/'!'/комната) */
    uint8_t seal_count;      /* сколько ульев уже зачищено */
    uint16_t seal_mask;      /* битовая маска зачищенных ROOM-зон карты */
    uint8_t patriarch_spawned; /* 1 — все улья зачищены, Патриарх в зале */
    uint8_t pat_x;           /* тайл Патриарха (зал, проходимый пол) */
    uint8_t pat_y;
    wah_patriarch patriarch; /* автомат дуэли T-0143 (core/patriarch.h) */

    /* T-0105: цели-точки (ОСМОТРЕТЬ/ВКЛЮЧИТЬ/ОТКЛЮЧИТЬ) на карте. */
    uint8_t goal_point_count;
    uint8_t goal_point_done_count;
    uint8_t goal_point_x[WAH_MISSION_MAX_GOALS];
    uint8_t goal_point_y[WAH_MISSION_MAX_GOALS];
    uint8_t goal_point_type[WAH_MISSION_MAX_GOALS];
    uint8_t goal_point_done[WAH_MISSION_MAX_GOALS];

    /* T-0100: общий таймер миссии (тикает всегда; на плашке-паузе эмулятор
     * не зовёт update — таймер стоит). failed — провал «ВРЕМЯ ВЫШЛО». */
    double time_total_ms;
    double time_left_ms; /* T-0140: только статистика для экрана итогов, не провал */
    uint8_t failed;      /* T-0140: больше не ставится (совместимость полей) */

    /* T-0140: шкала ТРЕВОГА. */
    double alarm;            /* 0..100 */
    double alarm_mult;       /* множитель роста 1.0 .. 2.0 */
    uint8_t alarm_skip_wave; /* 1 — следующая волна не придёт (ОТКЛЮЧИТЬ терминал) */
    uint8_t exit_forced;     /* 1 — ВКЛЮЧИТЬ терминал открыл выход */
    uint8_t goal_mark;       /* индекс подсвеченной цели-точки или WAH_GOAL_MARK_NONE */

    /* T-0100: скрытые одноразовые ловушки-засады и их спавн. */
    uint8_t trap_count;
    uint8_t trap_x[WAH_MISSION_MAX_TRAPS];
    uint8_t trap_y[WAH_MISSION_MAX_TRAPS];
    uint8_t trap_armed[WAH_MISSION_MAX_TRAPS];
    uint16_t traps_triggered;
    uint16_t ambushes_sprung;
    uint8_t ambush_active; /* 1 — засадники живы, ходьба заблокирована */
    uint8_t ambush_left;
    /* T-0139: точка старта миссии (для перестановки ловушек). */
    uint8_t trap_start_x;
    uint8_t trap_start_y;
    uint8_t ambush_migrate_pending; /* T-0139: засада отбита — переставить ловушки */
    /* T-0113: итог броска на реликвию (d100 1..100) и гарантия (relic-цель). */
    uint8_t reward_relic_guaranteed;
    uint8_t reward_relic_roll;
} wah_mission;

int wah_mission_default_no(const char *map_id); /* T-0088: tut3→1, cm1→2, orig4→3, cmp01→4, cmp03→5, cm5→6 */
int wah_mission_empty_pct(int mission_no);      /* 50/35/25/15/5/0 */
int wah_mission_unlocked(uint32_t missions_done, uint8_t level, int mission_no);
/* T-0141: то же, но с обходом обоих условий (unlock_all != 0 — режим «УСКОРЕНИЕ ×5»). */
int wah_mission_unlocked_ex(uint32_t missions_done, uint8_t level, int mission_no,
                            int unlock_all); /* T-0097: N открыта после N-1 и по уровню */
/* T-0141 (TZ_V10 §1E): то же по состоянию игры: при progress.timeScale == 5 (УСКОРЕНИЕ ×5)
 * все 20 миссий открыты, в ×1 — гейт по уровню + цепочке. */
int wah_mission_unlocked_game(const struct wah_game *g, int mission_no);
uint8_t wah_mission_level_gate(int mission_no); /* T-0097: 1/6/11/16/21/26 */
/* T-0140: шкала ТРЕВОГА. alarm_add возвращает новое значение 0..100;
 * положительный прирост умножается на alarm_mult, снижение — нет. */
double wah_mission_alarm_add(wah_mission *m, double amount);
void wah_mission_alarm_step(wah_mission *m);  /* шаг по тайлу: +0.4 */
void wah_mission_alarm_shot(wah_mission *m);  /* выстрел: +3 */
void wah_mission_alarm_melee(wah_mission *m); /* мили-удар: +2 */
/* T-0140 (TZ_V10 §1C): размер волны 4 + m/4 (4 → 9); T-0142 — из core/balance.h. */
int wah_mission_wave_size(int mission_no);
/* T-0142 (TZ_V10 §1C): стартовая плотность — по генокраду на спавн-точку карты
 * плюс m/3 из случайных тайлов; в пределах бюджета B(m). Возвращает число
 * заспавненных; spawn_total растёт, wave_* не трогаются (идёт WAVE_IDLE). */
int wah_mission_start_density(wah_mission *m, int px, int py);
int wah_mission_init(wah_mission *m, const wah_map_def *def, int mission_no,
                     uint32_t seed);
void wah_mission_update(wah_mission *m, double dt_ms, int px, int py);
int wah_mission_walk_allowed(const wah_mission *m);
int wah_mission_exit_open(const wah_mission *m);
int wah_mission_interact(wah_mission *m, int x, int y);
int wah_mission_kill_mob_at(wah_mission *m, int x, int y);
int wah_mission_exit_zone_hit(const wah_map_def *def, int x, int y);
int wah_mission_object_taken(const wah_mission *m, int idx);

/* T-0113: лорное имя/результат цели-точки (вместо «ОСМОТРЕТЬ/ОСМОТРЕНО»). */
typedef struct {
    const char *name;       /* «КОГИТАТОРНАЯ КЕЛЬЯ» — заголовок плашки/брифа */
    const char *result;     /* «КЕЛЬЯ ПУСТА — СЛЕДОВ СКВЕРНЫ НЕТ» */
    const char *hud;        /* «КЕЛЬЯ» — кратко в HUD */
} wah_goal_lore;

/* T-0113: лорная запись по номеру миссии (1..6) и типу точки
 * (WAH_GOAL_POINT_EXAMINE/SWITCH_ON/SWITCH_OFF). NULL — нет такой. */
const wah_goal_lore *wah_mission_goal_lore(int mission_no, int kind);

/* T-0105: план целей-точек по номеру миссии (1-2: 1-2 точки; 3-6: 2-3):
 * 1 — ОСМОТРЕТЬ; 2 — ОСМОТРЕТЬ+ВКЛЮЧИТЬ; 3 — ОСМОТРЕТЬ+ОТКЛЮЧИТЬ;
 * 4, 5, 6 — ОСМОТРЕТЬ+ВКЛЮЧИТЬ+ОТКЛЮЧИТЬ. */
void wah_mission_goal_plan(int mission_no, int *examine, int *sw_on, int *sw_off);
/* Основная цель миссии (УЛЕЙ/МАРКЕРЫ/РЕЛИКВИЯ/ВЫХОД) по номеру. */
int wah_mission_goal_kind(int mission_no);
/* Расставить цели-точки: objects[] карты — основа, добирать с проходимых
 * тайлов; не старт, не exit-зона, не цель-объект, не засада; манхэттен от
 * старта >= 8, между точками >= 2. Нет места — точек меньше/ноль. */
void wah_mission_setup_goals(wah_mission *m, int sx, int sy);
/* T-0105: для самотеста старых блоков — убрать цели-точки. */
void wah_mission_clear_goals(wah_mission *m);
int wah_mission_goal_points_total(const wah_mission *m);
int wah_mission_goal_points_done(const wah_mission *m);
int wah_mission_goal_examine_total(const wah_mission *m);
int wah_mission_goal_examine_done(const wah_mission *m);
/* Индекс цели-точки в тайле (x,y) или -1. */
int wah_mission_goal_point_at(const wah_mission *m, int x, int y);
/* T-0105: все цели миссии (точки + основная): макеры считаются поштучно. */
int wah_mission_objectives_total(const wah_mission *m);
int wah_mission_objectives_done(const wah_mission *m);

/* T-0100: засады. K = 4 + (W+H)/20 (не больше WAH_MISSION_MAX_TRAPS). */
int wah_mission_trap_count_calc(int w, int h);
/* Расставить скрытые ловушки: не старт, не выход/объекты/'!'/'^', >=3 тайлов
 * от старта (sx,sy). Одноразовые. */
void wah_mission_setup_traps(wah_mission *m, int sx, int sy);
/* Игрок встал на тайл (x,y): 1 — сработала ловушка (снята, одноразово). */
int wah_mission_trap_check(wah_mission *m, int x, int y);
/* После [B]: 1 генокрад (2 при mission_no >= 4) на ближайших свободных
 * соседних тайлах; ambush_active=1 — ходьба заблокирована, пока живы. */
int wah_mission_ambush_spawn(wah_mission *m, int px, int py);
/* T-0139: миграция ловушек. k2 = 1 + mission_no/6 несработавших ловушек
 * снимаются и переставляются в случайные допустимые тайлы на манхэттене
 * >= WAH_MISSION_TRAP_MIGRATE_DIST от игрока (px,py); не цель-точка, не
 * объект/выход/старт, не '!'. Возвращает число переставленных ловушек. */
int wah_mission_migrate_traps(wah_mission *m, int px, int py);
/* T-0139: seed миссии от часов — mix32(clock_ms ^ mission_no ^ level ^
 * missions_done ^ prev_seed). Порт: плата берёт clock_ms из esp_timer, эмулятор
 * из SDL_GetTicks64(), --selftest задаёт seed явно (детерминизм). */
uint32_t wah_mission_seed_mix(uint64_t clock_ms, uint32_t mission_no,
                              uint32_t level, uint32_t missions_done,
                              uint32_t prev_seed);
/* Бой на карте идёт: волна HUNT или засада (автоогонь/ближний бой). */
int wah_mission_combat_active(const wah_mission *m);

/* T-0143 (TZ_V9 §5): финал миссии 20 — 4 улья (ROOM-зоны cleanse), после них
 * в зале Патриарх, бой 1-на-1 в ритме (core/patriarch.h). */
#define WAH_MISSION_FINAL_ULERS 4
#define WAH_MISSION_PATRIARCH_DIST 2 /* манхэттен от тайла Патриарха — старт боя */
uint8_t wah_mission_seal_need(const wah_mission *m);   /* 4 (миссия 20) / 1 */
int wah_mission_seals_done(const wah_mission *m);      /* зачищено ульев */
int wah_mission_patriarch_spawned(const wah_mission *m); /* 1 — Патриарх в зале */
int wah_mission_patriarch_active(const wah_mission *m);  /* 1 — дуэль идёт */
/* Тик дуэли: подход к тайлу Патриарха — старт, урон игроку применяется к g
 * (wah_combat_damage_apply; g == NULL — без применения). Возвращает урон
 * игроку в этом тике (0 или WAH_PATRIARCH_MISS_DMG). */
int wah_mission_patriarch_update(wah_mission *m, double dt_ms, int px, int py,
                                 struct wah_game *g);
/* [B] в дуэли: 1 — удар игрока (урон в patriarch.last_hit_dmg), 2 — парировано,
 * 0 — не в окне / дуэль не идёт. */
int wah_mission_patriarch_press_b(wah_mission *m);

/* T-0095/T-0146: награда за выполненную миссию (один раз, после mission_done).
 * Реквизиция 20 + 12*(N-1) = 20..80 за миссию; XP по таблице T-0113/T-0141
 * (25..2140, через wah_progression_award_xp — с множителями/бонусом реликвии);
 * реликвия (TZ_V10 §1D): только миссии 11..20 — своя реликвия тира 4 по
 * таблице TZ, шанс 25/50/75/100 % (pity, missionRelicTries), уже есть — не
 * падает; миссии 1..10 — без реликвии (-1). TH: +0.05 за фраг (T-0112);
 * RG за победу не сбрасывается (T-0117).
 * Возвращает 1 — награда выдана сейчас; 0 — не выполнена/уже выдана. */
typedef struct {
    int req;
    int xp;
    int relic; /* индекс выданной реликвии или -1 */
} wah_mission_reward;
/* T-0146 (TZ_V10 §1D): реликвия тира 4 по номеру миссии (11..20 → индекс
 * реликвии, 1..10 → -1); шанс 25/50/75/100 % с pity + бонусы реликвий, ≤ 100. */
int wah_mission_relic_index(uint8_t mission_no);
int wah_mission_relic_chance(const wah_progress *p, uint8_t mission_no);
int wah_mission_grant_reward(wah_mission *m, struct wah_game *g,
                             wah_mission_reward *out);

#endif /* WAH_MAPMISSION_H */
