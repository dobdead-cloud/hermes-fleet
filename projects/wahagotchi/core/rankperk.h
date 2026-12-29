#ifndef WAH_RANKPERK_H
#define WAH_RANKPERK_H

#include <stdint.h>

/* T-0145 (TZ_V10 §1 Слой A): перки рангов — данные, без разбросанных if по
 * рангу в бою. Один ряд таблицы на ранг (0..6); у Сержанта два перка в ряду.
 * Параметры — целые числа:
 *   AIM_WINDOW_PCT    — +% к окну ИДЕАЛА (Скаут 25, Тактик 30);
 *   BURST             — выстрелов в очереди (Опустошитель 2);
 *   MELEE_CLEAVE      — целей в мили-ударе, включая основную (Штурмовик 2);
 *   IDEAL_STREAK_CRIT — каждый N-й идеальный выстрел подряд даёт крит ×2
 *                       (Сержант 3);
 *   PARRY_REPLY_PCT   — +% урона ответа после парирования (Сержант 25);
 *   ARMOR_TAKEN_PCT   — −% входящего урона по броне (Терминатор −20);
 *   MELEE_COMBO       — шаг мили-комбо за серию парирований без ошибок, %
 *                       (Сангвинарная гвардия 25 → 1.0/1.25/1.5/1.75/2.0). */

typedef enum {
    WAH_PERK_NONE = 0,
    WAH_PERK_AIM_WINDOW_PCT = 1,
    WAH_PERK_BURST = 2,
    WAH_PERK_MELEE_CLEAVE = 3,
    WAH_PERK_IDEAL_STREAK_CRIT = 4,
    WAH_PERK_PARRY_REPLY_PCT = 5,
    WAH_PERK_ARMOR_TAKEN_PCT = 6,
    WAH_PERK_MELEE_COMBO = 7
} wah_perk_type;

#define WAH_PERK_RANK_NONE 0xFFu
#define WAH_PERK_COMBO_STEPS 5 /* 1.0 → 1.25 → 1.5 → 1.75 → 2.0 */
#define WAH_PERK_RANKS 7

typedef struct {
    uint8_t type;
    int16_t param;
    uint8_t type2;
    int16_t param2;
} wah_perk_row;

extern const wah_perk_row wah_rank_perk[WAH_PERK_RANKS];

/* 1, если у ранга (0..6) есть перк данного типа. */
int wah_perk_has(int rank, int type);
/* Параметр перка у ранга; 0 — перка нет или ранг вне 0..6 (0xFF и т.п.). */
int wah_perk_param(int rank, int type);

#endif /* WAH_RANKPERK_H */
