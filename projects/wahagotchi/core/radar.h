#ifndef WAH_RADAR_H
#define WAH_RADAR_H

#include <stdint.h>

#define WAH_MAX_BLIPS 8
/* v3.3: луч в 2 раза медленнее (было 2500 мс -> 5000 мс). */
#define WAH_RADAR_BEAM_MS 5000u
/* v3.3: базовое затухание блипа (градиент #9B30FF -> #1A052E -> #000000).
 * T-0133: 1800 -> 1300 мс (−28%): цели гаснут быстрее. */
#define WAH_RADAR_FADE_MS 1300u
/* T-0133: опорная длительность затухания T-0079c (было 1.8 с) — от неё считается
 * привязка затухания к движению (lit_ms * fade_ms / REF); сама база теперь 1300. */
#define WAH_RADAR_FADE_REF_MS 1800u
/* T-0133: время жизни трассера выстрела на радаре (линия от центра к цели), мс. */
#define WAH_RADAR_TRACER_MS 200u
/* T-0134 (доп. владельца 24.12): мили-зона радара — цели вплотную (ring 1,
 * wah_radar_blip_point_blank) это цели ближнего боя: урон им наносится
 * мили-атакой автоматически, без патронов и без нагрева. Задержка между
 * ударами берётся у ближнего ствола (СБОР: нож 300, цепной меч 350, силовой
 * меч 400, гром. молот 500, кулак 450, chainfist 500, глефа 420 мс); если
 * ближнего ствола нет — эта задержка по умолчанию. */
#define WAH_RADAR_MELEE_MS 400u
#define WAH_RADAR_BREATH_MS 2500u /* T-0079c: выдох после зачистки 2.5 с */
#define WAH_RADAR_MICRO_STEPS 4u
/* T-0111: генокрады медленнее — интервал шага +18% к базе
 * (T-0098 +18% скорости отменён: было ×100/118, стало ×118/100). */
#define WAH_RADAR_STEP_SLOW_PCT 118u
/* T-0104: сектор луча для наведения — половина ширины сектора, градусы.
 * T-0111: ±15° → ±22° (окно 44° при обороте 5 с держит цель ~0,61 с). */
#define WAH_BEAM_SECTOR_HALF_DEG 22u
/* T-0111: доля затухания, пока цель яркая (100% попадание); вторая половина —
 * тусклая (50%), после затухания — «еле видно» (попасть нельзя, патрон не тратится). */
#define WAH_RADAR_BRIGHT_PCT 50u
/* T-0104: перезарядка магазина, мс; T-0111: +300 мс (2.0 → 2.3 с, тяжёлый 3.0 → 3.4 с). */
#define WAH_RADAR_RELOAD_MS 2300u
#define WAH_RADAR_RELOAD_HEAVY_MS 3400u
/* T-0098: вспышка урона по игроку (красный/белый), мс. */
#define WAH_HIT_FLASH_MS 200u
#define WAH_CRIT_BASE_MS 300u
#define WAH_PARRY_WINDOW_MS 400u
#define WAH_EVAC_HOLD_MS 3000u
#define WAH_AUSPEX_MS 3000u
#define WAH_AUSPEX_CD_MS 45000u
#define WAH_BLOCK_MS 1000u
#define WAH_SPAWN_FIRST_MS 1000u
#define WAH_SPAWN_INTERVAL_MS 4000u
/* T-0097 (доработка): XP зачистки плоский, НЕ растёт с рангом.
 * T-0126: фраг 1 XP + бонус завершения 25 XP (было 2 + 40); 50 киллов = 75 XP
 * (половина 2 ур. при пороге 150), 2-мин заход (~30 блипов) ≈ 55 XP. */
#define WAH_SORTIE_XP_FRAG 1u
#define WAH_SORTIE_XP_BONUS 25u
#define WAH_BOSS_SPAWN_BASE_MS 270000u

typedef enum {
    WAH_RADAR_IDLE = 0,
    WAH_RADAR_ACTIVE = 1,
    WAH_RADAR_DONE = 2,
    WAH_RADAR_EVAC = 3,
    WAH_RADAR_DEAD = 4
} wah_radar_status;

typedef enum {
    WAH_BLIP_SINGLE = 0,
    WAH_BLIP_SWARM = 1,
    WAH_BLIP_JUMPER = 2,
    WAH_BLIP_SHOOTER = 3,
    WAH_BLIP_PATRIARCH = 4,
    WAH_BLIP_KIND_COUNT = 5
} wah_blip_kind;

typedef struct {
    uint8_t active;
    uint8_t kind;
    uint8_t ring;         /* 0 = внешнее кольцо */
    uint8_t substep;      /* 0..3 — микро-шаг внутри кольца (1/4 кольца) */
    uint8_t micro;        /* v3.3: микро-шаги 1/4 кольца с прошлой границы кольца */
    uint8_t phase;        /* у Патриарха: 1 или 2 */
    uint8_t vent_used;
    uint8_t venting;
    uint8_t turns;        /* оборотов луча с момента появления */
    uint16_t angle;       /* 0..359 градусов (для отрисовки) */
    uint16_t hp;
    uint16_t max_hp;
    uint32_t next_move_ms;
    uint32_t lit_age_ms;
    uint8_t lit;
    uint8_t speed_pct; /* T-0079c: темп блипа по сценарию волны, % (0 -> 100) */
} wah_blip;

typedef struct {
    uint8_t status;
    uint8_t duration_min;
    uint8_t rings;
    uint8_t sector;
    uint8_t scale;
    uint8_t blip_count;
    uint8_t boss_spawned;
    uint8_t patriarch_killed;
    uint8_t jammed;
    uint8_t jam_clicks;
    uint8_t jammed_any;
    uint8_t breath_done;
    uint8_t scenario; /* T-0079c: 0 одиночка, 1 рой, 2 смешанный */
    uint8_t parry_active;
    int8_t parry_target;
    uint8_t c_down;
    uint8_t crit_streak;
    uint16_t beam_angle;
    uint16_t heat;
    uint16_t kills;
    uint16_t missed;
    uint16_t ar_dmg;
    uint16_t hp_dmg;
    uint16_t hit_flash_ms; /* T-0098: остаток вспышки урона (красный/белый), мс */
    /* T-0133: трассер выстрела — остаток мс, угол и позиция цели (в кольцах ×1000). */
    uint16_t shot_flash_ms;
    uint16_t shot_angle;
    uint16_t shot_pos_milli;
    uint32_t elapsed_ms;
    uint32_t duration_ms;
    uint32_t beam_period_ms;
    uint32_t fade_ms;
    uint32_t next_spawn_ms;
    uint32_t next_cool_ms;
    uint32_t shoot_block_until_ms;
    uint32_t auspex_ms;
    uint32_t auspex_ready_ms;
    uint32_t c_hold_ms;
    uint32_t parry_deadline_ms;
    uint32_t no_damage_ms;
    uint32_t boss_at_ms;
    uint32_t xp_frag;
    uint32_t req_frag;
    uint32_t crit_hits;
    /* T-0104: магазин ствола и перезарядка (в сейв не входят — вылазка
     * стартует с полным магазином, см. save.c read_radar). */
    uint16_t ammo;
    uint16_t ammo_max;
    uint16_t reload_ms;
    uint32_t reload_until_ms; /* 0 — не перезаряжаемся; иначе момент готовности */
    int8_t weapon_id;         /* wah_weapon_id основного ствола; -1/-2 — только ближний бой */
    uint8_t melee_only;       /* 1 — стрельбы нет, бой только вплотную */
    /* T-0134 (доп. 24.12): авто-мили по ближним целям (point_blank). Урон и
     * задержка — как у ближнего боя (wah_combat_radar_melee_loadout); в сейв
     * не входят (как магазин), вылазка стартует заново с дефолта ранга. */
    uint16_t melee_damage;
    uint16_t melee_delay_ms;
    uint32_t melee_next_ms;   /* момент следующего удара мили, мс */
    wah_blip blips[WAH_MAX_BLIPS];
} wah_radar;

struct wah_game;

void wah_radar_reset_state(wah_radar *r);
void wah_radar_start(struct wah_game *g, uint8_t duration_min, uint32_t nowEpoch);
void wah_radar_advance(struct wah_game *g, uint32_t ms);
int wah_radar_press_a(struct wah_game *g);
int wah_radar_press_b(struct wah_game *g);
int wah_radar_press_c_short(struct wah_game *g);
void wah_radar_press_c_hold_begin(struct wah_game *g);
void wah_radar_press_c_hold_end(struct wah_game *g);
void wah_radar_evacuate(struct wah_game *g);
void wah_radar_finish(struct wah_game *g, uint8_t evac, uint8_t died);
uint32_t wah_radar_blip_lit_ms(const wah_radar *r, const wah_blip *b);
/* T-0133: плавная позиция блипа (кольцо + микро-шаги с интерполяцией) — одна
 * формула для ядра (точка трассера) и рендера. */
double wah_radar_blip_pos(const struct wah_game *g, const wah_blip *b);
uint8_t wah_radar_visible_count(const struct wah_game *g);
const wah_blip *wah_radar_first_visible(const struct wah_game *g);
/* T-0098: шаг блипа (мс) с учётом скорости волны и Роты Смерти; блип
 * на ближнем кольце/вплотную виден всегда (не гаснет и не скрывается). */
uint32_t wah_radar_blip_step_ms(const struct wah_game *g, const wah_blip *b);
uint8_t wah_radar_blip_point_blank(const wah_radar *r, const wah_blip *b);
/* T-0111: состояние цели (кольцо-индикатор): 2 — яркое (100% попадание),
 * 1 — тусклое (50%), 0 — «еле видно» (попасть нельзя). */
uint8_t wah_radar_blip_state(const wah_radar *r, const wah_blip *b);

#endif /* WAH_RADAR_H */
