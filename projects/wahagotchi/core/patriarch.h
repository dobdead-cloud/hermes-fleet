#ifndef WAH_PATRIARCH_H
#define WAH_PATRIARCH_H

#include <stdint.h>

/* T-0143 (TZ_V9 §5 ред. 28.12 + TZ_V10 §3): финальный бой с Патриархом —
 * ближний бой 1-на-1 в ритме, без невидимости/коконов/пси-крика.
 *
 * Цикл: ритм (пауза) -> ЗАМАХ 0.6 с (телеграф) -> ОКНО ПАРИРОВАНИЯ 0.8 с
 * ([B] в окно = парировано) -> ОКНО УДАРА 1.2 с ([B] = удар 12 × множитель
 * комбо). Промах парирования — 20 урона игроку (HP/AR) и комбо = 0.
 * Пропущенное окно удара — комбо = 0.
 *
 * Комбо: ступень 0..4 = множители 1.0/1.25/1.5/1.75/2.0 (шаг 25%), растёт на 1
 * за серию «парировал + ударил» без ошибок, максимум 5 ступеней (та же
 * механика, что перк Сангвинарной гвардии в T-0145). Урон считается по
 * текущей ступени ДО её роста: 12+15+18+21+24+24+24 = 138 > 120 HP.
 *
 * Фазы по HP Патриарха (максимум 120):
 *   HP > 66% (80..120)  — фаза 1: ритм 2.5 с, одиночный замах;
 *   HP <= 66% (40..79)  — фаза 2: ритм 2.0 с, двойной замах (парировать оба);
 *   HP <= 33% (0..39)   — фаза 3: ритм 1.5 с, двойной замах.
 * Окно парирования — всегда 0.8 с, не сужается. */

#define WAH_PATRIARCH_HP 120
#define WAH_PATRIARCH_HIT_DMG 12
#define WAH_PATRIARCH_MISS_DMG 20

#define WAH_PATRIARCH_WINDUP_MS 600.0
#define WAH_PATRIARCH_PARRY_MS 800.0
#define WAH_PATRIARCH_REPLY_MS 1200.0
#define WAH_PATRIARCH_RHYTHM_P1_MS 2500.0
#define WAH_PATRIARCH_RHYTHM_P2_MS 2000.0
#define WAH_PATRIARCH_RHYTHM_P3_MS 1500.0
#define WAH_PATRIARCH_PHASE2_HP_PCT 66
#define WAH_PATRIARCH_PHASE3_HP_PCT 33
#define WAH_PATRIARCH_COMBO_STEPS 5
#define WAH_PATRIARCH_COMBO_STEP_PCT 25

typedef enum {
    WAH_PAT_WAIT = 0,  /* не в бою (ждёт подхода игрока) */
    WAH_PAT_RHYTHM = 1,/* пауза ритма перед замахом */
    WAH_PAT_WINDUP = 2,/* телеграф 0.6 с */
    WAH_PAT_PARRY = 3, /* окно парирования 0.8 с */
    WAH_PAT_REPLY = 4, /* окно ответного удара 1.2 с */
    WAH_PAT_DEAD = 5,  /* Патриарх побеждён (HP 0) */
    WAH_PAT_FAILED = 6 /* игрок погиб в бою */
} wah_patriarch_state;

typedef struct {
    int hp;
    int hp_max;
    uint8_t phase;        /* 1..3 по HP */
    uint8_t state;        /* wah_patriarch_state */
    double t_ms;          /* время в текущем состоянии, мс */
    uint8_t combo;        /* ступень комбо 0..4 (множитель 1.0..2.0) */
    uint8_t swing_left;   /* замахов осталось в текущей серии (1 или 2) */
    uint8_t seq_ok;       /* 1 — все замахи серии спарированы */
    uint8_t double_swing; /* 1 — серия из двух замахов (фазы 2, 3) */
    int last_hit_dmg;     /* урон последнего удара игрока (12×множитель) */

    /* Счётчики (отчёт/самотест). */
    uint32_t parries;
    uint32_t parry_misses;
    uint32_t hits;
    uint32_t reply_misses;
    uint32_t series_done;
} wah_patriarch;

/* HP по умолчанию (WAH_PATRIARCH_HP), если hp <= 0. Состояние — WAIT. */
void wah_patriarch_init(wah_patriarch *p, int hp);
/* Начать бой (WAIT -> RHYTHM фазы 1). Уже идущий бой не перезапускает. */
void wah_patriarch_start(wah_patriarch *p);
/* Фаза по текущему HP: 1 (>66%), 2 (<=66%), 3 (<=33%). */
int wah_patriarch_phase_for_hp(const wah_patriarch *p);
/* Ритм (пауза между сериями) текущей фазы: 2500/2000/1500 мс. */
double wah_patriarch_rhythm_ms(const wah_patriarch *p);
/* Множитель комбо в % (100..200). */
int wah_patriarch_combo_pct(const wah_patriarch *p);
/* Урон удара игрока при текущей ступени комбо (12 × множитель). */
int wah_patriarch_hit_dmg(const wah_patriarch *p);
/* Тик боя. Возвращает урон, который в этом тике получил игрок (0 или 20 —
 * промах парирования); игрок применяет его в HP/AR. */
int wah_patriarch_update(wah_patriarch *p, double dt_ms);
/* [B]: 1 — удар нанесён (урон в last_hit_dmg), 2 — парировано, 0 — не в окне.
 * В окне парирования — парирование; в окне удара — удар 12×комбо. */
int wah_patriarch_press_b(wah_patriarch *p);
/* 1 — Патриарх побеждён (HP 0). */
int wah_patriarch_victory(const wah_patriarch *p);
/* Игрок погиб в бою (HP <= 0 в бою) — бой проигран, состояние FAILED.
 * Если Патриарх уже побеждён, состояние не меняется. */
void wah_patriarch_player_dead(wah_patriarch *p);
/* 1 — бой проигран (игрок погиб). */
int wah_patriarch_failed(const wah_patriarch *p);
/* Тексты победы/лора (TZ_V9 §5). */
const char *wah_patriarch_victory_text(void);
const char *wah_patriarch_lore_text(void);

#endif /* WAH_PATRIARCH_H */
