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

    /* Интервал пассивного тика: всегда 60 мин, «УСКОРЕНИЕ ×5» его не трогает (T-0132) */
    game_init(&g, 1u, 1000u);
    CHECK(wah_tick_interval_sec(&g) == 3600u);
    game_set_time_scale(&g, 5u, 5000u);
    CHECK(g.progress.timeScale == 5u);
    CHECK(g.marine.lastUpdateEpoch == 5000u);
    CHECK(wah_tick_interval_sec(&g) == 3600u);
    game_set_time_scale(&g, 30u, 6000u); /* недопустимое значение игнорируется */
    CHECK(g.progress.timeScale == 5u);
    CHECK(g.marine.lastUpdateEpoch == 5000u);

    /* T-0075: оффлайн 72 ч — TH +0.5/60 мин (15→51), перелива нет, кап RG 75 */
    game_init(&g, 2u, 1000u);
    wah_tick_advance_ex(&g, 1000u + 3u * 86400u, 1u, &res);
    CHECK(res.ticks == 72u);
    CHECK(res.offline == 1u);
    CHECK(g.marine.thirst == 51u);
    CHECK(g.marine.rage == 0u);
    CHECK(g.marine.lastUpdateEpoch == 1000u + 3u * 86400u);
    CHECK(res.patrol_done == 0u && res.art_done == 0u);

    /* T-0075: пассивный рост TH +1 / 60 мин (онлайн) */
    game_init(&g, 3u, 0u);
    g.marine.thirst = 15u;
    g.marine.lastUpdateEpoch = 0u;
    wah_tick_advance_ex(&g, 3600u, 0u, &res);
    CHECK(res.ticks == 1u);
    CHECK(g.marine.thirst == 16u);
    CHECK(g.marine.rage == 0u);

    /* T-0132: «УСКОРЕНИЕ ×5» пассивный тик НЕ ускоряет — 300 с = 0 тиков, 3600 с = 1 */
    game_init(&g, 4u, 0u);
    game_set_time_scale(&g, 5u, 0u);
    g.marine.thirst = 15u;
    g.marine.lastUpdateEpoch = 0u;
    wah_tick_advance_ex(&g, 300u, 0u, &res);
    CHECK(res.ticks == 0u);
    CHECK(g.marine.thirst == 15u);
    wah_tick_advance_ex(&g, 3600u, 0u, &res);
    CHECK(res.ticks == 1u);
    CHECK(g.marine.thirst == 16u);

    /* T-0117/T-0120: перелив TH==100 → RG +1 за 4 ч (25 сотых / 60 мин онлайн) */
    game_init(&g, 5u, 0u);
    g.marine.thirst = 99u;
    g.marine.rage = 0u;
    g.marine.rageFrac = 0u;
    g.marine.lastUpdateEpoch = 0u;
    wah_tick_advance_ex(&g, 3600u, 0u, &res);
    CHECK(g.marine.thirst == 100u);
    CHECK(g.marine.rage == 0u && g.marine.rageFrac == 25u); /* T-0120: 25 сотых/ч */

    /* T-0127: Слеза Сангвиния (#31) — −25% к пассивному TH; RG в бою, не пассивный */
    game_init(&g, 6u, 0u);
    (void)wah_relic_unlock(&g.progress, 30u);
    g.marine.thirst = 99u;
    g.marine.thirstFrac = 50u; /* +0.75 TH → перелив */
    g.marine.rage = 0u;
    g.marine.lastUpdateEpoch = 0u;
    wah_tick_advance_ex(&g, 3600u, 0u, &res);
    CHECK(g.marine.thirst == 100u);
    CHECK(g.marine.rage == 0u && g.marine.rageFrac == 25u); /* T-0127: пассивный RG не режется */

    /* Матрица: зачистка одна 2 мин (T-0097), патрули по рангу (6/11/16/21/26/31) */
    game_init(&g, 7u, 0u);
    CHECK(game_active_mask(&g) == 1u); /* 2 мин */
    CHECK(game_patrol_mask(&g) == 1u); /* 1 ч */
    CHECK(wah_patrol_hours_allowed(&g, 1u) == 1);
    CHECK(wah_patrol_hours_allowed(&g, 2u) == 0);
    CHECK(wah_patrol_hours_allowed(&g, 3u) == 0);
    wah_progression_add_xp(&g, 850u); /* ур. 6 → Опустошитель */
    CHECK(g.marine.rank == WAH_RANK_DEVASTATOR);
    CHECK(game_active_mask(&g) == 1u);
    CHECK(game_patrol_mask(&g) == 3u);
    CHECK(wah_patrol_hours_allowed(&g, 2u) == 1);
    CHECK(wah_patrol_hours_allowed(&g, 3u) == 0);
    wah_progression_add_xp(&g, 2950u); /* 3800 → Тактик (ур. 16) */
    CHECK(g.marine.rank == WAH_RANK_TACTICAL);
    CHECK(game_patrol_mask(&g) == 7u);
    CHECK(wah_patrol_hours_allowed(&g, 3u) == 1);
    CHECK(game_active_mask(&g) == 1u);
    wah_progression_add_xp(&g, 2450u); /* 6250 → Сержант (ур. 21) */
    CHECK(g.marine.rank == WAH_RANK_SERGEANT);
    CHECK(game_active_mask(&g) == 1u);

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
    CHECK(g.report.xp == (uint32_t)g.report.kills * 6u + 40u); /* T-0097: 40 XP/ч */
    CHECK(g.report.req == (uint32_t)g.report.kills + 10u);
    /* T-0071: к случайному износу добавлен фикс +12 AR; нагрузка +8 TH / +3 RG */
    CHECK(g.report.ar_dmg >= 19u && g.report.ar_dmg <= 28u);
    CHECK(g.report.hp_dmg >= 2u && g.report.hp_dmg <= 5u); /* T-0078: HP-урон патруля 30% от случайного AR */
    CHECK(g.marine.armor <= 40u);
    CHECK(g.marine.thirst == 19u && g.marine.thirstFrac == 50u); /* T-0117: оффлайн-тик +0.5, патруль +4 */
    CHECK(g.marine.rage == 1u); /* T-0117: патруль 1 ч +1 RG */
    CHECK(g.progress.requisitionPoints == g.report.req);
    CHECK(g.marine.lastUpdateEpoch == 3601u);

    /* Патруль 1 ч в «УСКОРЕНИЕ ×5»: 720 с (3600/5), XP ×5 */
    game_init(&g, 9u, 0u);
    game_set_time_scale(&g, 5u, 0u);
    g.marine.lastUpdateEpoch = 0u;
    CHECK(wah_patrol_start(&g, 1u, 0u) == 0);
    CHECK(g.marine.actionEndEpoch == 720u);
    wah_tick_advance_ex(&g, 721u, 1u, &res);
    CHECK(res.patrol_done == 1u);
    CHECK(g.report.valid == 1u);
    CHECK(g.report.xp == ((uint32_t)g.report.kills * 6u + 40u) * 5u);

    /* Искусство/Молитва (T-0119): таймер 6/12 ч, Жажда в ноль, Ярость −5/−12 */
    game_init(&g, 10u, 0u);
    g.marine.lastUpdateEpoch = 0u;
    g.marine.thirst = 60u;
    g.marine.rage = 20u;
    CHECK(game_ritual_art_start(&g, 0u) == 0);
    CHECK(g.marine.activeActionType == WAH_ACTION_RITUAL_ART);
    CHECK(g.marine.actionEndEpoch == 21600u); /* T-0119: 6 ч */
    {
        uint32_t end = g.marine.actionEndEpoch;
        wah_tick_advance_ex(&g, end, 0u, &res);
        CHECK(res.art_done == 1u);
        CHECK(g.marine.activeActionType == WAH_ACTION_NONE);
        CHECK(g.progress.ritualArtCount == 1u);
        /* T-0119: Искусство — Жажда в ноль, Ярость −5, 0 промахов */
        CHECK(g.marine.thirst == 0u);
        CHECK(g.marine.rage == 15u);
    }

    /* Искусство ×5: 6 ч / 5 = 4320 с */
    game_init(&g, 11u, 0u);
    game_set_time_scale(&g, 5u, 0u);
    CHECK(game_ritual_art_start(&g, 0u) == 0);
    CHECK(g.marine.activeActionType == WAH_ACTION_RITUAL_ART);
    CHECK(g.marine.actionEndEpoch == 4320u);
    {
        uint32_t end = g.marine.actionEndEpoch;
        wah_tick_advance_ex(&g, end, 0u, &res);
        CHECK(res.art_done == 1u);
        CHECK(g.progress.ritualArtCount == 1u);
    }

    /* Патруль 1 ч + оффлайн 2 ч: 2 пассивных тика по 60 мин */
    game_init(&g, 12u, 0u);
    g.marine.lastUpdateEpoch = 0u;
    CHECK(wah_patrol_start(&g, 1u, 0u) == 0);
    wah_tick_advance_ex(&g, 7200u, 1u, &res);
    CHECK(res.patrol_done == 1u);
    CHECK(res.ticks == 2u);


    /* T-0072: Рота Смерти — выгорание −3 HP / 2 ч; оффлайн пол HP=1; дни/выходы */
    game_init(&g, 23u, 0u);
    g.marine.rank = WAH_RANK_DEATH_COMPANY;
    g.marine.level = 5u;
    g.marine.hp = 50u;
    g.marine.rage = 100u;
    g.marine.lastUpdateEpoch = 0u;
    wah_tick_advance_ex(&g, 7200u, 0u, &res);
    CHECK(g.marine.hp == 47u);
    CHECK(g.marine.dcSeconds == 7200u);
    CHECK(g.marine.dcDaysSurvived == 0u);
    CHECK(g.marine.rage == 100u);
    game_init(&g, 24u, 0u);
    g.marine.rank = WAH_RANK_DEATH_COMPANY;
    g.marine.level = 5u;
    g.marine.hp = 2u;
    g.marine.rage = 100u;
    g.marine.lastUpdateEpoch = 0u;
    wah_tick_advance_ex(&g, 7200u, 1u, &res);
    CHECK(g.marine.hp == 1u); /* оффлайн не убивает */
    game_init(&g, 25u, 0u);
    g.marine.rank = WAH_RANK_DEATH_COMPANY;
    g.marine.level = 5u;
    g.marine.hp = 100u;
    g.marine.rage = 100u;
    g.marine.lastUpdateEpoch = 0u;
    wah_tick_advance_ex(&g, 86400u, 0u, &res);
    CHECK(g.marine.dcDaysSurvived == 1u);
    CHECK(g.marine.dcSeconds == 86400u);
    CHECK(g.marine.hp == 64u); /* 12 выгораний ×3 */
    g.marine.hp = 1u;
    g.marine.dcSortiesSurvived = 7u;
    g.marine.hp = 0u;
    CHECK(wah_progression_handle_zero_hp(&g) == 2);
    CHECK(g.memorialCount == 1u && g.memorial[0].dcDaysSurvived == 1u &&
          g.memorial[0].dcSortiesSurvived == 7u);

    return 0;
}
