/* cgo_model — модель героя и хода времени Chaosgochi (C99, без ESP-IDF). */
#ifndef CGO_MODEL_H
#define CGO_MODEL_H

#include <stdint.h>

#include "content.h"
#include "cgo_rng.h"

#define CGO_START_TIME_SEC (8u * 3600u)   /* День 1, 08:00 */
#define CGO_DAY_SEC 86400u
#define CGO_FALLEN_MAX 8u
#define CGO_SAVE_VERSION 1u

/* Причины гибели (журнал Зал славы). */
enum {
    CGO_CAUSE_NONE = 0,
    CGO_CAUSE_STARVATION = 1,   /* часовой тик при Хаосе < 15 */
    CGO_CAUSE_DAMAGE = 2,       /* урон проигрыша мини-игры */
    CGO_CAUSE_POSSESSION = 3    /* урон экстренного Подавления */
};

typedef struct {
    uint8_t rank;
    uint16_t days;
    uint8_t cause;
} cgo_fallen;

typedef struct {
    uint8_t hp;
    uint8_t shield;
    uint8_t chaos;
    uint8_t rage;
    uint8_t will;
    uint32_t xp;

    uint16_t stock[CGI_ITEM_COUNT];

    uint8_t favor;
    uint8_t corruption;
    uint8_t glory;
    uint8_t essence;

    uint8_t vision;       /* 0..vision_mod-1 */
    uint8_t fateRoll;     /* 0..99, бросок при рождении */

    uint8_t path;         /* CGI_PATH_NONE или CGI_PATH_* (1..5) */
    uint32_t pathAt;      /* игровые сек: до какого момента смена пути закрыта */

    uint16_t wins;
    uint16_t losses;
    uint16_t perfect;
    uint16_t winsByGame[CGI_GAME_COUNT];
    uint16_t perfectByGame[CGI_GAME_COUNT];
    uint8_t winsToday[CGI_GAME_COUNT];

    uint16_t bosses;
    uint32_t healed;      /* фактически восстановлено HP сердцами */
    uint16_t todayXp;
    uint32_t xpDay;

    uint32_t time;        /* игровые секунды с начала партии (День 1 08:00 = 28800) */
    uint16_t partialMs;   /* резерв под дробную секунду (пока 0) */
    uint32_t restAt;      /* таймеры помощи «Отдохнуть» / «Подношение», игровые сек */
    uint32_t foodAt;

    uint32_t ascendAt;    /* старт последней попытки обряда, игровые сек */
    int8_t ascendRoll;    /* результат броска 0..99; -1 = нет активной попытки */
    uint8_t ascended;
    uint8_t dead;
    uint8_t deadCause;
    uint8_t lastResult;
} cgo_hero;

typedef struct {
    uint8_t timeScale;    /* 1 или 60 (тест-режим) */
    uint8_t soundOn;
    uint8_t brightness;   /* 0..255 */
    uint16_t deadCount;
    cgo_fallen fallen[CGO_FALLEN_MAX];
    uint32_t lastUpdateEpoch;
} cgo_progress;

typedef struct {
    uint8_t active;       /* 1 = обряд идёт */
    uint8_t stage;        /* 1 = показ знаков, 2 = ввод */
    uint8_t signs[16];
    uint8_t signCount;
    uint8_t inputPos;
    uint32_t stageMs;
} cgo_asc_ritual;

typedef struct {
    cgo_hero hero;
    cgo_progress prog;
    cgo_rng rng;
    cgo_asc_ritual ritual;
    uint8_t emergency;    /* Хаос == 100: ждёт экстренного Подавления */
} cgo_game;

typedef struct {
    uint32_t hours;       /* применено часовых тиков */
    uint8_t died;
} cgo_tick_result;

const cgi_tuning *cgo_tuning(void);

void cgo_init(cgo_game *g, uint64_t seed);
void cgo_new_hero(cgo_game *g);

int cgo_alive(const cgo_game *g);
int cgo_rank_for_xp(uint32_t xp);
int cgo_hero_rank(const cgo_game *g);
uint32_t cgo_rank_next_xp(int rank);
const char *cgo_rank_name(int rank);

uint32_t cgo_active_sec(uint32_t t);
uint32_t cgo_age_days(const cgo_game *g);
void cgo_day_check(cgo_game *g);
void cgo_advance(cgo_game *g, uint32_t nowEpoch, uint8_t offline, cgo_tick_result *res);
uint32_t cgo_add_xp(cgo_game *g, uint32_t base);

int cgo_damage(cgo_game *g, uint32_t amount, uint8_t cause);

/* Бесплатная помощь (§5): kind 0 — подношение до 20 Хаоса, 1 — отдых до 25 HP. */
int cgo_help_ready(const cgo_game *g, int kind);
int cgo_help_apply(cgo_game *g, int kind);
void cgo_death(cgo_game *g, uint8_t cause);

#endif /* CGO_MODEL_H */
