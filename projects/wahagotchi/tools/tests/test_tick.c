#include <stdio.h>
#include <string.h>

#include "content.h"
#include "curse.h"
#include "game.h"
#include "patrol.h"
#include "progression.h"
#include "tick.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                        \
        }                                                                    \
    } while (0)

int main(void)
{
    wah_game g;
    wah_tick_result res;

    /* Интервал пассивного тика: 30 мин / 30 с при 60x */
    game_init(&g, 1u, 1000u);
    CHECK(wah_tick_interval_sec(&g) == 1800u);
    game_set_time_scale(&g, 60u, 5000u);
    CHECK(g.progress.timeScale == 60u);
    CHECK(g.marine.lastUpdateEpoch == 5000u);
    CHECK(wah_tick_interval_sec(&g) == 30u);
    game_set_time_scale(&g, 30u, 6000u); /* недопустимое значение игнорируется */
    CHECK(g.progress.timeScale == 60u);
    CHECK(g.marine.lastUpdateEpoch == 5000u);

    /* Оффлайн-кап 72 ч: 144 тика по 30 мин, RG не выше 99, TH 100 */
    game_init(&g, 2u, 1000u);
    wah_tick_advance_ex(&g, 1000u + 3u * 86400u, 1u, &res);
    CHECK(res.ticks == 144u);
    CHECK(res.offline == 1u);
    CHECK(g.marine.thirst == 100u);
    CHECK(g.marine.rage == 99u);
    CHECK(g.marine.lastUpdateEpoch == 1000u + 3u * 86400u);
    CHECK(res.patrol_done == 0u && res.art_done == 0u);

    /* Пассивный рост TH +2% / 30 мин (онлайн) */
    game_init(&g, 3u, 0u);
    g.marine.thirst = 15u;
    g.marine.lastUpdateEpoch = 0u;
    wah_tick_advance_ex(&g, 1800u, 0u, &res);
    CHECK(res.ticks == 1u);
    CHECK(g.marine.thirst == 17u);
    CHECK(g.marine.rage == 0u);

    /* 60x: пассивный тик каждые 30 с (300 с = 10 тиков = +20 TH) */
    game_init(&g, 4u, 0u);
    game_set_time_scale(&g, 60u, 0u);
    g.marine.thirst = 15u;
    g.marine.lastUpdateEpoch = 0u;
    wah_tick_advance_ex(&g, 300u, 0u, &res);
    CHECK(res.ticks == 10u);
    CHECK(g.marine.thirst == 35u);

    /* Перелив TH==100 → RG +3% / 30 мин */
    game_init(&g, 5u, 0u);
    g.marine.thirst = 99u;
    g.marine.rage = 0u;
    g.marine.lastUpdateEpoch = 0u;
    wah_tick_advance_ex(&g, 1800u, 0u, &res);
    CHECK(g.marine.thirst == 100u);
    CHECK(g.marine.rage == 3u);

    /* Слеза Сангвиния (#31 index 30): −25% к пассивному TH и RG */
    game_init(&g, 6u, 0u);
    (void)wah_relic_unlock(&g.progress, 30u);
    g.marine.thirst = 99u;
    g.marine.rage = 0u;
    g.marine.lastUpdateEpoch = 0u;
    wah_tick_advance_ex(&g, 1800u, 0u, &res);
    CHECK(g.marine.thirst == 100u);
    CHECK(g.marine.rage == 2u);

    /* Матрица длительностей по рангу */
    game_init(&g, 7u, 0u);
    CHECK(game_active_mask(&g) == 1u); /* 2 мин */
    CHECK(game_patrol_mask(&g) == 1u); /* 1 ч */
    CHECK(wah_patrol_hours_allowed(&g, 1u) == 1);
    CHECK(wah_patrol_hours_allowed(&g, 2u) == 0);
    CHECK(wah_patrol_hours_allowed(&g, 3u) == 0);
    wah_progression_add_xp(&g, 250u); /* Опустошитель */
    CHECK(game_active_mask(&g) == 3u);
    CHECK(game_patrol_mask(&g) == 3u);
    CHECK(wah_patrol_hours_allowed(&g, 2u) == 1);
    CHECK(wah_patrol_hours_allowed(&g, 3u) == 0);
    wah_progression_add_xp(&g, 2350u); /* 2600 → Тактик */
    CHECK(game_patrol_mask(&g) == 7u);
    CHECK(wah_patrol_hours_allowed(&g, 3u) == 1);
    CHECK(game_active_mask(&g) == 3u);
    wah_progression_add_xp(&g, 2200u); /* 4800 → Сержант */
    CHECK(game_active_mask(&g) == 7u);

    /* Патруль 1 ч: старт, отчёт, оффлайн-завершение */
    game_init(&g, 8u, 0u);
    g.marine.lastUpdateEpoch = 0u;
    CHECK(wah_patrol_start(&g, 2u, 0u) == -1);
    CHECK(wah_patrol_start(&g, 1u, 0u) == 0);
    CHECK(g.marine.activeActionType == WAH_ACTION_PATROL);
    CHECK(g.marine.actionParam == 1u);
    CHECK(g.marine.actionEndEpoch == 3600u);
    CHECK(wah_patrol_start(&g, 1u, 0u) == -2);
    wah_tick_advance_ex(&g, 3601u, 1u, &res);
    CHECK(res.patrol_done == 1u);
    CHECK(res.action_done == 1u);
    CHECK(g.report.valid == 1u);
    CHECK(g.report.kind == WAH_REPORT_PATROL);
    CHECK(g.report.duration_h == 1u);
    CHECK(g.report.evac == 0u);
    CHECK(g.marine.activeActionType == WAH_ACTION_RESULT);
    CHECK(g.report.kills >= 1u && g.report.kills <= 2u);
    CHECK(g.report.xp == (uint32_t)g.report.kills * 6u + 20u);
    CHECK(g.report.req == (uint32_t)g.report.kills + 10u);
    CHECK(g.report.ar_dmg >= 7u && g.report.ar_dmg <= 16u);
    CHECK(g.report.hp_dmg == (g.report.ar_dmg * 25u + 50u) / 100u);
    CHECK(g.marine.armor < 40u);
    CHECK(g.progress.requisitionPoints == g.report.req);
    CHECK(g.marine.lastUpdateEpoch == 3601u);

    /* Патруль 1 ч в 60x: 60 с, XP ×5 */
    game_init(&g, 9u, 0u);
    game_set_time_scale(&g, 60u, 0u);
    g.marine.lastUpdateEpoch = 0u;
    CHECK(wah_patrol_start(&g, 1u, 0u) == 0);
    CHECK(g.marine.actionEndEpoch == 60u);
    wah_tick_advance_ex(&g, 61u, 1u, &res);
    CHECK(res.patrol_done == 1u);
    CHECK(g.report.valid == 1u);
    CHECK(g.report.xp == ((uint32_t)g.report.kills * 6u + 20u) * 5u);

    /* Искусство/Молитва: таймер 15–30 мин, чисто снижает TH и RG */
    game_init(&g, 10u, 1000u);
    g.marine.lastUpdateEpoch = 1000u;
    g.marine.thirst = 60u;
    g.marine.rage = 20u;
    CHECK(game_ritual_art_start(&g, 1000u) == 0);
    CHECK(g.marine.activeActionType == WAH_ACTION_RITUAL_ART);
    CHECK(g.marine.actionEndEpoch >= 1000u + 900u);
    CHECK(g.marine.actionEndEpoch <= 1000u + 1800u);
    {
        uint32_t end = g.marine.actionEndEpoch;
        wah_tick_advance_ex(&g, end, 0u, &res);
        CHECK(res.art_done == 1u);
        CHECK(g.marine.activeActionType == WAH_ACTION_NONE);
        CHECK(g.progress.ritualArtCount == 1u);
        /* 1 пассивный тик (+2 TH) + Искусство (−15 TH, −5 RG) */
        CHECK(g.marine.thirst == 47u);
        CHECK(g.marine.rage == 15u);
    }

    /* Искусство 60x: 15–30 с */
    game_init(&g, 11u, 0u);
    game_set_time_scale(&g, 60u, 0u);
    CHECK(game_ritual_art_start(&g, 0u) == 0);
    CHECK(g.marine.activeActionType == WAH_ACTION_RITUAL_ART);
    CHECK(g.marine.actionEndEpoch >= 15u);
    CHECK(g.marine.actionEndEpoch <= 30u);
    {
        uint32_t end = g.marine.actionEndEpoch;
        wah_tick_advance_ex(&g, end, 0u, &res);
        CHECK(res.art_done == 1u);
        CHECK(g.progress.ritualArtCount == 1u);
    }

    /* Патруль 1 ч + оффлайн 2 ч: 4 пассивных тика за 2 ч */
    game_init(&g, 12u, 0u);
    g.marine.lastUpdateEpoch = 0u;
    CHECK(wah_patrol_start(&g, 1u, 0u) == 0);
    wah_tick_advance_ex(&g, 7200u, 1u, &res);
    CHECK(res.patrol_done == 1u);
    CHECK(res.ticks == 4u);

    return 0;
}
