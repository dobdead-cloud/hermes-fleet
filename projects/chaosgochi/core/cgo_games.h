/* cgo_games — мини-игры Chaosgochi: автоматы 6 игр + экстренного Подавления.
 * Логика без экрана: время в мс, кнопки 0..2 (A/B/C), награды применяются
 * к cgo_game при завершении сессии. */
#ifndef CGO_GAMES_H
#define CGO_GAMES_H

#include "cgo_core.h"

enum {
    CGO_BTN_A = 0,
    CGO_BTN_B = 1,
    CGO_BTN_C = 2
};

#define CGO_EV_HIT 1u
#define CGO_EV_MISS 2u
#define CGO_EV_RAGE_SAVE 4u

/* Псевдо-id сессии для экстренного Подавления (Хаос 100). */
#define CGO_SESSION_EMERGENCY (-2)

/* Коды старта cgo_session_start. */
enum {
    CGO_START_OK = 0,
    CGO_START_BAD = -1,
    CGO_START_DEAD = -2,
    CGO_START_LOCKED = -3,
    CGO_START_NO_CHAOS = -4,
    CGO_START_FORGE_CLOSED = -5,
    CGO_START_ACTIVE = -6,
    CGO_START_EMERGENCY_PENDING = -7,
    CGO_START_NOT_EMERGENCY = -8
};

static inline int cgo_rule(int game, int key)
{
    return (int)cgi_content_get()->games[game].rules[key];
}

/* Общий «Ярость спасает выпад»: 1 = спасено (списана Ярость, used=1). */
int cgo_rage_save_try(cgo_game *g, uint8_t *used);

/* --- Дуэль --- */
enum {
    CGO_DUEL_MISS_NONE = 0,
    CGO_DUEL_MISS_EARLY = 1,     /* РАНО */
    CGO_DUEL_MISS_WRONG = 2,     /* НЕ ТА КНОПКА */
    CGO_DUEL_MISS_LATE = 3,      /* ПОЗДНО */
    CGO_DUEL_MISS_NEED_B = 4,    /* НУЖЕН РОМБ */
    CGO_DUEL_MISS_NO_ANSWER = 5  /* НЕТ ОТВЕТА */
};

typedef struct {
    uint8_t done, won, perfect, rageUsed;
    uint8_t round;
    uint8_t hits;
    uint8_t attacks, required;
    uint8_t phase;     /* 0 ЖДИ, 1 БЛОК, 2 ОТВЕТ, 3 разрешено (конец раунда) */
    uint8_t dir;       /* 0 = влево (A), 1 = вправо (C) */
    uint8_t lastMiss;
    uint32_t roundMs;
    uint32_t counterDeadline;
} cgo_duel;

void cgo_duel_start(cgo_duel *d, cgo_game *g);
void cgo_duel_step(cgo_duel *d, cgo_game *g, uint32_t dt_ms);
uint32_t cgo_duel_input(cgo_duel *d, cgo_game *g, uint8_t button, uint8_t down);

/* --- Отражение вторжения (V18.1 / V17.1): капсулы в 3 секторах --- */
#define CGO_INV_TARGETS_MAX 32
typedef struct {
    uint8_t done, won, perfect;
    uint8_t targets, required, breachesMax, lanes;
    uint8_t hits, breaches, resolved, turn;
    uint8_t phase;         /* 0 подготовка, 1 окно цели, 2 попадание, 3 промах, 4 окончен */
    uint8_t outcome[CGO_INV_TARGETS_MAX];  /* 0 ждёт, 1 сбита, 2 прорыв */
    uint8_t lane[CGO_INV_TARGETS_MAX];     /* 0 лево, 1 центр, 2 право */
    uint8_t shotLane;                      /* 0..2 или 0xFF — куда был выстрел */
    uint32_t prepMs, periodMs, landMs;
    uint32_t elapsedMs, limitMs, feedbackMs;
} cgo_invasion;

void cgo_invasion_start(cgo_invasion *v, cgo_game *g);
void cgo_invasion_step(cgo_invasion *v, cgo_game *g, uint32_t dt_ms);
uint32_t cgo_invasion_input(cgo_invasion *v, cgo_game *g, uint8_t button, uint8_t down);

/* --- Ритуал Хаоса --- */
typedef struct {
    uint8_t done, won, perfect;
    uint8_t phase;     /* 0 показ знаков, 1 ввод */
    uint8_t chainCount, chain, chainLen;
    uint8_t lens[4];
    uint8_t pos, errors, allowedErrors;
    uint8_t signs[4][8];
    uint32_t elapsedMs, showElapsed, inputElapsed;
    uint32_t showMs, responseMs, limitMs;
} cgo_ritual;

void cgo_ritual_start(cgo_ritual *r, cgo_game *g);
void cgo_ritual_step(cgo_ritual *r, cgo_game *g, uint32_t dt_ms);
uint32_t cgo_ritual_input(cgo_ritual *r, cgo_game *g, uint8_t button, uint8_t down);

/* --- Кузница --- */
typedef struct {
    uint8_t done, won, perfect;
    uint8_t attempts, required, attemptsDone, hits;
    uint8_t running;
    int16_t scaleMax, zoneWidth, zoneStart, speed;
    uint32_t elapsedMs, limitMs, pauseRemaining;
    double pos;
    int8_t dir;
} cgo_forge;

void cgo_forge_start(cgo_forge *f, cgo_game *g);
void cgo_forge_step(cgo_forge *f, cgo_game *g, uint32_t dt_ms);
uint32_t cgo_forge_input(cgo_forge *f, cgo_game *g, uint8_t button, uint8_t down);

/* --- Арена (V18.1): замах / выпад / брешь, связка из трёх ударов --- */
enum {
    CGO_ARENA_SIG_SWING = 0,   /* замах: A — уклон; продолжение Ответ/Добей (C) */
    CGO_ARENA_SIG_THRUST = 1,  /* выпад: B — парирование (первые 75% окна) или A — уклон; Ответ/Добей (C) */
    CGO_ARENA_SIG_BREACH = 2   /* брешь: C — удар; продолжение только Добей (C) */
};

typedef struct {
    uint8_t done, won, perfect, rageUsed;
    uint8_t waves, exchangesPerWave, wave, exchangeInWave;
    uint8_t required[8];
    uint8_t waveSuccess, successTotal;
    uint8_t order[3];          /* порядок сигналов текущей волны */
    uint8_t sig;               /* текущий сигнал CGO_ARENA_SIG_* */
    uint8_t answered;          /* исход первого действия решён */
    uint8_t exchangeSuccess;   /* 1 — первое действие текущего обмена верное */
    uint8_t firstKind;         /* 0 нет, 1 уклон (A), 2 парирование (B), 3 удар (C) */
    uint8_t comboStep;         /* 0 нет, 1 ждёт Ответ, 2 ждёт Добей, 3 полная, 4 оборвана */
    uint8_t combos;            /* число полных связок за бой */
    uint8_t comboShield;       /* накопленный бонус щита (0..shieldMax) */
    uint8_t comboShieldNormal, comboShieldParry, shieldMax;
    uint32_t elapsedMs, exchangeMs, limitMs, exchangeSpanMs;
    uint32_t respFrom, respTo, parryUntil;
    uint32_t inactiveMs, comboMinMs, comboMaxMs;
    uint32_t answerDeadlineMs, finisherDeadlineMs;
    uint32_t prevActionMs;
    uint32_t feedbackMs;
} cgo_arena;

void cgo_arena_start(cgo_arena *a, cgo_game *g);
void cgo_arena_step(cgo_arena *a, cgo_game *g, uint32_t dt_ms);
uint32_t cgo_arena_input(cgo_arena *a, cgo_game *g, uint8_t button, uint8_t down);

/* --- Подавление одержимости (обычное и экстренное) --- */
typedef struct {
    uint8_t done, won, perfect;
    uint8_t heldA, heldB, heldC;
    uint32_t elapsedMs, insideMs, accumMs;
    uint32_t durationMs, insideNeedMs, impulseIntervalMs;
    double x, v;
    double radius, fieldX, impulse, vmax, accel, brake;
} cgo_control;

void cgo_control_start(cgo_control *c, cgo_game *g);
void cgo_control_step(cgo_control *c, cgo_game *g, uint32_t dt_ms);
uint32_t cgo_control_input(cgo_control *c, cgo_game *g, uint8_t button, uint8_t down);

/* --- Сессия: старт, шаг, ввод, отмена и награды --- */
typedef struct {
    int game;              /* CGI_GAME_* или CGO_SESSION_EMERGENCY */
    uint8_t active;
    uint8_t finished;
    uint8_t won;
    uint8_t perfect;
    uint8_t cancelled;
    uint8_t died;
    uint8_t boss_win;
    uint8_t rage_used;
    uint8_t xp_gained;
    int loot_item;         /* -1 нет, 0..5 */
    uint8_t rage_gain;
    uint8_t will_gain;
    uint8_t shield_gain;
    uint8_t damage_taken;  /* номинал loss_damage игры (0 при отмене) */

    cgo_duel duel;
    cgo_invasion invasion;
    cgo_ritual ritual;
    cgo_forge forge;
    cgo_arena arena;
    cgo_control control;
} cgo_session;

/* Возвращает CGO_START_OK (0) или отрицательный код CGO_START_*. */
int cgo_session_start(cgo_session *s, cgo_game *g, int game);
void cgo_session_step(cgo_session *s, cgo_game *g, uint32_t dt_ms);
/* Возвращает биты CGO_EV_* (0, если ввод принят без события/отклонён). */
uint32_t cgo_session_input(cgo_session *s, cgo_game *g, uint8_t button, uint8_t down);
/* Отмена обычной игры (цена не возвращается); экстренное — поражение. */
void cgo_session_cancel(cgo_session *s, cgo_game *g);

#endif /* CGO_GAMES_H */
