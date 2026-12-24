#ifndef WAH_GAME_H
#define WAH_GAME_H

#include <stddef.h>
#include <stdint.h>

#include "curse.h"
#include "fsm.h"
#include "model.h"
#include "radar.h"
#include "rng.h"

typedef struct {
    uint32_t epoch;
    uint8_t kind;
    int16_t a;
    int16_t b;
} wah_chronicle_entry;

typedef struct {
    char name[WAH_NAME_MAX];
    uint32_t kills;
    uint8_t rank;
    uint8_t cause;
    uint16_t dcDaysSurvived;    /* T-0072: дней в Роте Смерти до гибели */
    uint16_t dcSortiesSurvived; /* T-0072: вылазок, пережитых в Роте Смерти */
} wah_memorial_entry;

typedef struct {
    uint8_t valid;
    uint8_t kind;
    uint8_t sector;
    uint8_t evac;
    uint8_t died;
    uint8_t duration_h;
    uint16_t kills;
    uint16_t missed;
    uint16_t ar_dmg;
    uint16_t hp_dmg;
    uint32_t xp;
    uint32_t req;
    int16_t relic;
} wah_report;

enum {
    WAH_REPORT_NONE = 0,
    WAH_REPORT_PATROL = 1,
    WAH_REPORT_SORTIE = 2,
    WAH_REPORT_EVAC = 3,
    WAH_REPORT_DEATH = 4,
    WAH_REPORT_PATROL_CANCEL = 5 /* T-0131: отзыв патруля (0 наград, штрафы эвакуации) */
};

enum {
    WAH_CHRON_MISSION = 1,
    WAH_CHRON_PATROL = 2,
    WAH_CHRON_PROMOTION = 3,
    WAH_CHRON_DEATH_COMPANY = 4,
    WAH_CHRON_DEATH = 5,
    WAH_CHRON_DREAD = 6,
    WAH_CHRON_RELIC = 7,
    WAH_CHRON_RITUAL = 8,
    WAH_CHRON_EVAC = 9,
    WAH_CHRON_ORDER = 10,
    WAH_CHRON_NEW_RECRUIT = 11
};

typedef struct wah_game {
    wah_marine marine;
    wah_progress progress;
    wah_rng rng;
    uint8_t state;
    uint8_t newRecruit;
    uint8_t pendingDeath;
    uint8_t deathCause;
    uint8_t pendingBurial;     /* T-0071: успешное погребение (экран до сводки) */
    uint8_t mapMission;        /* T-0107: идёт миссия на карте (смерть = гибель, без Дредноута) */
    uint8_t pendingDcScreen;   /* T-0072: экран перехода в Роту Смерти */
    uint8_t deathScreenRank;   /* T-0071: ранг на момент гибели для экрана/фразы */
    uint8_t deathScreenBand;   /* T-0071: 0 ясный / 1 на грани / 2 чёрная ярость */
    uint8_t selectedSector;
    uint8_t selectedDurationIdx;
    uint8_t listCursor;
    uint32_t sleepStartEpoch;
    wah_report report;
    wah_radar radar;
    int16_t thSrcCenti[WAH_CURSE_SRC_COUNT]; /* T-0080: вклад источников в TH (сотые) */
    int16_t rgSrc[WAH_CURSE_SRC_COUNT];      /* T-0080: вклад источников в RG */
    uint16_t chronicleHead;
    uint16_t chronicleCount;
    wah_chronicle_entry chronicle[WAH_CHRONICLE_MAX];
    uint8_t memorialCount;
    wah_memorial_entry memorial[WAH_MEMORIAL_MAX];
} wah_game;

void game_init(wah_game *g, uint64_t seed, uint32_t nowEpoch);
void game_chronicle_add(wah_game *g, uint8_t kind, int16_t a, int16_t b);
void game_tick(wah_game *g, uint32_t nowEpoch);
void game_tick_ex(wah_game *g, uint32_t nowEpoch, uint8_t offline);

/* T-0132: «УСКОРЕНИЕ ×5» (timeScale 1 ↔ 5). Масштаб ускоряет ТОЛЬКО XP, таймеры
 * Логова и длительность патрулей; тики TH/RG, радар, миссии, сон, оффлайн и Рота
 * Смерти идут по обычному времени (×1). */
uint8_t game_time_scale(const wah_game *g);
void game_set_time_scale(wah_game *g, uint8_t ts, uint32_t nowEpoch);
uint32_t game_scaled_seconds(const wah_game *g, uint32_t baseSec);
uint32_t game_xp_mult(const wah_game *g);
int game_is_death_company(const wah_game *g);
uint8_t game_active_mask(const wah_game *g);
uint8_t game_patrol_mask(const wah_game *g);
uint32_t game_sortie_duration_ms(const wah_game *g, uint8_t duration_min);
uint32_t game_patrol_duration_sec(const wah_game *g, uint8_t hours);
uint8_t game_pick_sector(wah_game *g);

/* T-0097: кулдауны лечения (сек): ремонт 5 мин, апотекарион 5 мин,
 * красная чаша 10 мин, молитва 15 мин. kind: 0..3. Возврат -6 — откат.
 * T-0103: у Ремонта и Апотекариона кулдаун ОТМЕНЁН — вместо него время
 * самой процедуры: 60 с за 10 HP/AR, жёсткий потолок 3600 с (1 час). */
#define WAH_RITUAL_COOLDOWN_REPAIR_SEC 0u
#define WAH_RITUAL_COOLDOWN_APOTHECARY_SEC 0u
#define WAH_RITUAL_COOLDOWN_CHALICE_SEC 600u
#define WAH_RITUAL_COOLDOWN_PRAYER_SEC 900u
#define WAH_RITUAL_MAX_SEC 3600u
uint32_t game_ritual_cooldown_sec(int kind);
uint32_t game_ritual_cooldown_left(const wah_game *g, int kind, uint32_t nowEpoch);
int game_ritual_repair(wah_game *g, uint32_t nowEpoch);
int game_ritual_apothecary(wah_game *g, uint32_t nowEpoch);
/* T-0103: Ремонт — выбор объёма AR (шаг 10, до недостающего).
 * Время = 60 с × (AR/10), потолок 3600 с; цена — как была (рекв за броню,
 * Инфопланшет техножреца −5%); кулдауна после нет. */
int game_ritual_repair_heal(const wah_game *g, int choice);
int game_ritual_repair_cost(const wah_game *g, int choice);
int game_ritual_repair_max_choice(const wah_game *g);
int game_ritual_repair_choice(wah_game *g, uint32_t nowEpoch, int choice);
uint32_t game_ritual_repair_sec(const wah_game *g, int choice);
/* T-0102/T-0103: Апотекарион — выбор объёма HP (шаг 10, до недостающего).
 * Время = 60 с × (HP/10), потолок 3600 с; цена 2 рекв/HP (Рота ×1.5);
 * бонусы реликвий к восстановлению сохраняются; кулдауна после нет. */
int game_ritual_apothecary_heal(const wah_game *g, int choice);
int game_ritual_apothecary_cost(const wah_game *g, int choice);
int game_ritual_apothecary_max_choice(const wah_game *g);
int game_ritual_apothecary_choice(wah_game *g, uint32_t nowEpoch, int choice);
uint32_t game_ritual_apothecary_sec(const wah_game *g, int choice);
int game_ritual_chalice(wah_game *g, uint32_t nowEpoch);
/* T-0079d: ритуал-испытание — hits из 3 импульсов (3/3 = полный эффект). */
int game_ritual_chalice_trial(wah_game *g, uint32_t nowEpoch, int hits);
int game_ritual_art_start(wah_game *g, uint32_t nowEpoch);
int game_ritual_art_start_trial(wah_game *g, uint32_t nowEpoch, int hits);
/* T-0119: Молитва — выбор длительности 6 ч (RG −5) / 12 ч (RG −12), TH → 0.
 * hours — 6 или 12, иначе -7; hits 0..3 — результат испытания T-0079d. */
#define WAH_PRAYER_HOURS_6 6u
#define WAH_PRAYER_HOURS_12 12u
#define WAH_PRAYER_RG_RELIEF_6 5
#define WAH_PRAYER_RG_RELIEF_12 12
uint32_t game_ritual_art_duration_sec(const wah_game *g, uint8_t hours);
/* T-0121: шанс мгновенного завершения лечения/ремонта/Молитвы (15%).
 * 1 — процедура завершается сразу; ролл только при наличии реликвии. */
int game_ritual_instant_roll(wah_game *g);
int game_prayer_rg_relief(const wah_game *g, uint8_t hours);
int game_ritual_art_start_choice(wah_game *g, uint32_t nowEpoch, uint8_t hours, int hits);
void game_art_complete(wah_game *g);

int game_daily_assign(wah_game *g, uint8_t type);
void game_daily_progress(wah_game *g, uint16_t delta);
int game_daily_claim(wah_game *g);

#endif /* WAH_GAME_H */
