#include "rankperk.h"

/* T-0145 (TZ_V10 §1 Слой A): таблица перков рангов.
 * 0 Скаут, 1 Опустошитель, 2 Штурмовик, 3 Тактик, 4 Сержант,
 * 5 Терминатор, 6 Сангвинарная гвардия. */
const wah_perk_row wah_rank_perk[WAH_PERK_RANKS] = {
    /* Скаут 1–5: «Учебный прицел» — окно ИДЕАЛА +25%. */
    { WAH_PERK_AIM_WINDOW_PCT, 25, WAH_PERK_NONE, 0 },
    /* Опустошитель 6–10: очередь 2 (как в таблице оружия). */
    { WAH_PERK_BURST, 2, WAH_PERK_NONE, 0 },
    /* Штурмовик 11–15: «Размах» — мили-удар по 2 соседним целям. */
    { WAH_PERK_MELEE_CLEAVE, 2, WAH_PERK_NONE, 0 },
    /* Тактик 16–20: «Точный прицел» — окно ИДЕАЛА +30%. */
    { WAH_PERK_AIM_WINDOW_PCT, 30, WAH_PERK_NONE, 0 },
    /* Сержант 21–25: каждый 3-й идеальный подряд — крит ×2;
     * ответ после парирования +25% урона. */
    { WAH_PERK_IDEAL_STREAK_CRIT, 3, WAH_PERK_PARRY_REPLY_PCT, 25 },
    /* Терминатор 26–30: «Термо-броня» — −20% входящего урона по броне. */
    { WAH_PERK_ARMOR_TAKEN_PCT, -20, WAH_PERK_NONE, 0 },
    /* Сангвинарная гвардия 31–35: «Глефа» — комбо 1.0→…→2.0 за серию
     * парирований без ошибок (шаг 25%). */
    { WAH_PERK_MELEE_COMBO, 25, WAH_PERK_NONE, 0 }
};

int wah_perk_param(int rank, int type)
{
    const wah_perk_row *p;

    if (rank < 0 || rank >= WAH_PERK_RANKS) {
        return 0;
    }
    p = &wah_rank_perk[rank];
    if (p->type == (uint8_t)type) {
        return (int)p->param;
    }
    if (p->type2 == (uint8_t)type) {
        return (int)p->param2;
    }
    return 0;
}

int wah_perk_has(int rank, int type)
{
    const wah_perk_row *p;

    if (rank < 0 || rank >= WAH_PERK_RANKS || type <= 0) {
        return 0;
    }
    p = &wah_rank_perk[rank];
    return (p->type == (uint8_t)type || p->type2 == (uint8_t)type) ? 1 : 0;
}
