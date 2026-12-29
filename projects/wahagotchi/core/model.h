#ifndef WAH_MODEL_H
#define WAH_MODEL_H

#include <stddef.h>
#include <stdint.h>

#include "rng.h"

#define WAH_SCALE_MAX 100
#define WAH_NAME_MAX 32
#define WAH_RELICS_MAX 40
#define WAH_RELIC_BYTES 5
#define WAH_ACHIEVEMENTS_MAX 12
#define WAH_LEVEL_MAX 35
#define WAH_LEVEL_XP_CAP 21000u
#define WAH_DREAD_FUR_HP 220u
#define WAH_DREAD_FUR_AR 140u
#define WAH_DREAD_LIB_HP 280u
#define WAH_DREAD_LIB_AR 180u
#define WAH_DREAD_LIB_XP 1500u
#define WAH_RANKS_COUNT 7
#define WAH_NAME_COUNT 24
#define WAH_MEMORIAL_MAX 12
#define WAH_CHRONICLE_MAX 24
#define WAH_SAVE_VERSION 9u /* T-0141: missionsDone uint32 (20 миссий) + missionTestUnlock */

typedef enum {
    WAH_RANK_SCOUT = 0,
    WAH_RANK_DEVASTATOR = 1,
    WAH_RANK_STORMTROOPER = 2,
    WAH_RANK_TACTICAL = 3,
    WAH_RANK_SERGEANT = 4,
    WAH_RANK_TERMINATOR = 5,
    WAH_RANK_SANGUINARY_GUARD = 6,
    WAH_RANK_DEATH_COMPANY = 7,
    WAH_RANK_DREADNOUGHT_FURIOSO = 8,
    WAH_RANK_DREADNOUGHT_LIB = 9,
    WAH_RANK_COUNT = 10
} wah_rank;

typedef enum {
    WAH_ACTION_NONE = 0,
    WAH_ACTION_SORTIE = 1,
    WAH_ACTION_PATROL = 2,
    WAH_ACTION_RITUAL_ART = 3,
    WAH_ACTION_RESULT = 4
} wah_action_type;

typedef enum {
    WAH_DEATH_NONE = 0,
    WAH_DEATH_BLACK_RAGE = 1,
    WAH_DEATH_DEATH_COMPANY = 2,
    WAH_DEATH_SORTIE = 3,
    WAH_DEATH_PATROL = 4,
    WAH_DEATH_DREAD = 5
} wah_death_cause;

typedef struct {
    char name[WAH_NAME_MAX];
    uint8_t rank;              /* 0..6 ступени, 7 Рота Смерти, 8/9 Дредноут */
    uint8_t level;             /* 1..35 */
    uint32_t xp;               /* 0..21000 */
    uint16_t hp;
    uint16_t armor;
    uint8_t thirst;            /* TH 0..100 */
    uint8_t rage;              /* RG 0..100 */
    uint8_t hadBlackRage;      /* успешный бросок срыва (RG>=100) */
    uint32_t killsTotal;
    uint32_t sortiesDone;
    uint16_t dcDaysSurvived;   /* T-0072: полных суток, пережитых в Роте Смерти */
    uint16_t dcSortiesSurvived;/* T-0072: вылазок, пережитых в Роте Смерти */
    uint32_t dcSeconds;        /* T-0072: игровых секунд в Роте Смерти (выгорание) */
    uint8_t dcXpRemainder;     /* T-0072: 0..9 XP на конвертацию 10 XP = 1 рекв. */
    uint32_t lastUpdateEpoch;
    uint32_t actionEndEpoch;
    uint8_t activeActionType;  /* 0/1/2/3/4 */
    uint8_t actionParam;       /* часы патруля (1..3); T-0079d: hits испытания Молитвы + 1 (0 — без испытания) */
    uint8_t prayerHours;       /* T-0119: выбранная длительность Молитвы — 6 или 12 ч */
    uint8_t thirstFrac;        /* дробная часть TH, сотые */
    uint8_t rageFrac;          /* дробная часть RG, сотые */
    uint32_t ritualReadyEpoch[4]; /* T-0097: откат ритуалов 0 ремонт/1 апотек./2 чаша/3 молитва (epoch, 0 — готов) */
    uint32_t rageCheckEpoch;   /* T-0117: epoch последней проверки воли при RG=100 (повтор через 24 ч) */
} wah_marine;

typedef struct {
    uint8_t saveVersion;
    uint8_t lastNameIndex;
    uint8_t timeScale;         /* 1 или WAH_TIME_SCALE_ACCEL (5); T-0132: было 1/60 */
    uint8_t relicsUnlocked[WAH_RELIC_BYTES];
    uint16_t achievementsUnlocked; /* 12 бит */
    uint32_t requisitionPoints;
    uint8_t dailyQuestType;
    uint16_t dailyQuestProgress;
    uint8_t dailyQuestClaimed;
    uint32_t deadMarinesCount;
    uint16_t ritualArtCount;
    uint16_t dayOrdersDone;
    uint32_t missionsDone;     /* T-0141: битовая маска пройденных миссий 1..20 */
    uint8_t missionTestUnlock; /* T-0141: тумблер «ТЕСТ: ВСЕ МИССИИ ОТКРЫТЫ» (обход обоих гейтов) */
} wah_progress;

extern const uint32_t wah_level_xp[WAH_LEVEL_MAX];

void wah_progress_init(wah_progress *p);
const char *wah_rank_name(uint8_t rank);
uint32_t wah_level_xp_for(uint8_t level);
uint8_t wah_level_for_xp(uint32_t xp);
uint8_t wah_rank_for_level(uint8_t level);
uint8_t wah_marine_base_rank(const wah_marine *m);
uint32_t wah_min_rage(uint8_t level);

uint16_t wah_max_hp(const wah_progress *p, const wah_marine *m);
uint16_t wah_max_armor(const wah_progress *p, const wah_marine *m);

int wah_relic_has(const wah_progress *p, uint8_t idx);
int wah_relic_unlock(wah_progress *p, uint8_t idx);
uint8_t wah_relic_count(const wah_progress *p);
uint8_t wah_relic_count_tier(const wah_progress *p, uint8_t tier);
int16_t wah_relic_param_sum(const wah_progress *p, uint8_t key);
int wah_relic_param_has(const wah_progress *p, uint8_t key);
/* T-0121: суммарный шанс от реликвий в % — сумма, обрезанная 0..75. */
#define WAH_RELIC_CHANCE_CAP 75
int wah_relic_chance_cap(int sum);
int wah_relic_chance_sum(const wah_progress *p, uint8_t key);

/* T-0118: сводка баффов от носимых (открытых) реликвий для экрана Досье. */
#define WAH_RELIC_SUMMARY_MAX 40
#define WAH_RELIC_SUMMARY_LINE 80
typedef struct {
    uint8_t relic_count;
    uint8_t line_count;
    char lines[WAH_RELIC_SUMMARY_MAX][WAH_RELIC_SUMMARY_LINE];
} wah_relic_summary;
void wah_relic_summary_build(const wah_progress *p, wah_relic_summary *out);

int wah_achievement_has(const wah_progress *p, uint8_t idx);
int wah_achievement_unlock(wah_progress *p, uint8_t idx);

void wah_marine_new_name(char out[WAH_NAME_MAX], wah_progress *p, wah_rng *rng);
void wah_marine_init_scout(wah_marine *m, wah_progress *p, wah_rng *rng);
void wah_marine_clamp(wah_marine *m, const wah_progress *p);

#endif /* WAH_MODEL_H */
