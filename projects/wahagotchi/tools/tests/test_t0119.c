/* T-0119: Чаша — только Жажда (−40 TH, RG не трогает); Молитва — выбор
 * длительности 6 ч (TH → 0, RG −5) / 12 ч (TH → 0, RG −12), активности
 * заблокированы, сон/оффлайн не ускоряет, RG не ниже 0, проверка на 100
 * на барже — как в T-0117. */
#include <stdio.h>
#include <string.h>

#include "content.h"
#include "curse.h"
#include "game.h"
#include "model.h"
#include "patrol.h"
#include "tick.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            return 1;                                                        \
        }                                                                    \
    } while (0)

int main(void)
{
    wah_game g;
    wah_tick_result res;

    /* --- 1. Чаша: −40 TH за 20 рекв., RG не трогает (3/3) --- */
    game_init(&g, 1u, 1000u);
    g.progress.requisitionPoints = 50u;
    g.marine.thirst = 70u;
    g.marine.rage = 33u;
    CHECK(game_ritual_chalice_trial(&g, 1000u, 3) == 0);
    CHECK(g.marine.thirst == 30u);
    CHECK(g.marine.rage == 33u);
    CHECK(g.progress.requisitionPoints == 30u);

    /* --- 2. Молитва 6 ч: TH → 0, RG −5 --- */
    game_init(&g, 2u, 1000u);
    g.marine.thirst = 100u;
    g.marine.thirstFrac = 0u;
    g.marine.rage = 40u;
    CHECK(game_ritual_art_start_choice(&g, 1000u, 6u, 3) == 0);
    CHECK(g.marine.activeActionType == WAH_ACTION_RITUAL_ART);
    CHECK(g.marine.prayerHours == 6u);
    CHECK(g.marine.actionEndEpoch - 1000u == 21600u); /* 6 ч */
    game_art_complete(&g);
    CHECK(g.marine.thirst == 0u && g.marine.thirstFrac == 0u);
    CHECK(g.marine.rage == 35u); /* −5, 0 промахов */

    /* --- 3. Молитва 12 ч: TH → 0, RG −12 --- */
    game_init(&g, 3u, 1000u);
    g.marine.thirst = 88u;
    g.marine.thirstFrac = 45u;
    g.marine.rage = 30u;
    CHECK(game_ritual_art_start_choice(&g, 1000u, 12u, 3) == 0);
    CHECK(g.marine.prayerHours == 12u);
    CHECK(g.marine.actionEndEpoch - 1000u == 43200u); /* 12 ч */
    game_art_complete(&g);
    CHECK(g.marine.thirst == 0u && g.marine.thirstFrac == 0u); /* в ноль точно */
    CHECK(g.marine.rage == 18u); /* −12 */

    /* --- 4. RG не ниже 0 (и не выше 100) --- */
    game_init(&g, 4u, 1000u);
    g.marine.thirst = 50u;
    g.marine.rage = 3u;
    CHECK(game_ritual_art_start_choice(&g, 1000u, 12u, 3) == 0);
    game_art_complete(&g);
    CHECK(g.marine.rage == 0u);
    CHECK(g.marine.rage <= 100u);
    /* RG 0 + промахи: не уходит в минус, растёт как раньше */
    game_init(&g, 5u, 1000u);
    g.marine.rage = 1u;
    CHECK(game_ritual_art_start_choice(&g, 1000u, 6u, 0) == 0);
    game_art_complete(&g);
    CHECK(g.marine.rage == 3u); /* 1 − 5 → 0, 3 промаха → +3 */

    /* --- 5. Длительность только 6 или 12 ч --- */
    game_init(&g, 6u, 1000u);
    CHECK(game_ritual_art_start_choice(&g, 1000u, 5u, 3) == -7);
    CHECK(game_ritual_art_start_choice(&g, 1000u, 0u, 3) == -7);
    CHECK(game_ritual_art_start_choice(&g, 1000u, 6u, 3) == 0);
    CHECK(game_ritual_art_start_trial(&g, 2000u, 3) == -4); /* уже идёт */

    /* --- 6. Активности заблокированы на время Молитвы --- */
    game_init(&g, 7u, 1000u);
    g.progress.requisitionPoints = 100u;
    g.marine.thirst = 80u;
    CHECK(game_ritual_art_start_choice(&g, 1000u, 6u, 3) == 0);
    CHECK(game_ritual_chalice(&g, 1000u) == -4);          /* Чаша закрыта */
    CHECK(game_ritual_art_start_choice(&g, 1000u, 12u, 3) == -4);
    CHECK(game_ritual_repair_choice(&g, 1000u, 10) == -4);
    CHECK(game_ritual_apothecary_choice(&g, 1000u, 10) == -4);
    CHECK(g.marine.activeActionType == WAH_ACTION_RITUAL_ART);
    CHECK(g.marine.thirst == 80u); /* ничего не применилось */

    /* --- 7. Сон/оффлайн не ускоряет: 3 ч прошло — Молитва ещё идёт --- */
    game_init(&g, 8u, 0u);
    g.marine.lastUpdateEpoch = 0u;
    g.marine.thirst = 60u;
    g.marine.rage = 25u;
    CHECK(game_ritual_art_start_choice(&g, 0u, 6u, 3) == 0);
    CHECK(g.marine.actionEndEpoch == 21600u);
    wah_tick_advance_ex(&g, 10800u, 1u, &res); /* 3 ч оффлайн (сон) */
    CHECK(res.art_done == 0u);
    CHECK(g.marine.activeActionType == WAH_ACTION_RITUAL_ART);
    CHECK(g.marine.rage == 25u); /* эффекта ещё нет */
    wah_tick_advance_ex(&g, 21600u, 1u, &res); /* ровно 6 ч */
    CHECK(res.art_done == 1u);
    CHECK(g.marine.activeActionType == WAH_ACTION_NONE);
    CHECK(g.marine.thirst == 0u);
    CHECK(g.marine.rage == 20u); /* −5 */

    /* 12 ч оффлайн: на 6 ч ещё идёт, на 12 ч — завершена с −12 */
    game_init(&g, 9u, 0u);
    g.marine.lastUpdateEpoch = 0u;
    g.marine.thirst = 50u;
    g.marine.rage = 40u;
    CHECK(game_ritual_art_start_choice(&g, 0u, 12u, 3) == 0);
    CHECK(g.marine.actionEndEpoch == 43200u);
    wah_tick_advance_ex(&g, 21600u, 1u, &res);
    CHECK(res.art_done == 0u);
    CHECK(g.marine.activeActionType == WAH_ACTION_RITUAL_ART);
    wah_tick_advance_ex(&g, 43200u, 1u, &res);
    CHECK(res.art_done == 1u);
    CHECK(g.marine.thirst == 0u);
    CHECK(g.marine.rage == 28u); /* −12 */

    /* 60x: 6 ч / 60 = 360 с, 12 ч / 60 = 720 с */
    game_init(&g, 10u, 0u);
    game_set_time_scale(&g, 60u, 0u);
    CHECK(game_ritual_art_start_choice(&g, 0u, 6u, 3) == 0);
    CHECK(g.marine.actionEndEpoch == 360u);
    CHECK(game_ritual_art_duration_sec(NULL, 12u) == 43200u);

    /* --- 8. Дредноут: Жажда всё равно в ноль (без ×0.5 сброса) --- */
    game_init(&g, 11u, 1000u);
    g.marine.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
    g.marine.thirst = 70u;
    g.marine.rage = 30u;
    CHECK(game_ritual_art_start_choice(&g, 1000u, 6u, 3) == 0);
    game_art_complete(&g);
    CHECK(g.marine.thirst == 0u);
    CHECK(g.marine.rage == 25u);

    /* --- 9. T-0121: «эффективность ритуала» снята; Чаша Сангвинарного жреца
     * (#24 index 23) даёт Молитве доп. −2 (6 ч) / −5 (12 ч) Ярости --- */
    game_init(&g, 12u, 1000u);
    (void)wah_relic_unlock(&g.progress, 23u); /* Чаша Сангвинарного жреца */
    CHECK(game_prayer_rg_relief(&g, 6u) == 7);  /* 5 + 2 */
    CHECK(game_prayer_rg_relief(&g, 12u) == 17); /* 12 + 5 */
    g.marine.thirst = 80u;
    g.marine.rage = 40u;
    CHECK(game_ritual_art_start_choice(&g, 1000u, 12u, 3) == 0);
    game_art_complete(&g);
    CHECK(g.marine.thirst == 0u);
    CHECK(g.marine.rage == 23u); /* 40 − 17 */
    /* Хроника Девятого легиона (#39 index 38) — теперь 15% мгновенного
     * завершения, а не бонус к Ярости: длительность 12 ч не меняет. */
    game_init(&g, 12u, 1000u);
    (void)wah_relic_unlock(&g.progress, 38u);
    CHECK(game_prayer_rg_relief(&g, 6u) == 5);
    CHECK(game_prayer_rg_relief(&g, 12u) == 12);

    /* --- 10. Рота Смерти: Молитва запрещена, RG не снимается --- */
    game_init(&g, 13u, 1000u);
    g.marine.rank = WAH_RANK_DEATH_COMPANY;
    g.marine.rage = 100u;
    CHECK(game_ritual_art_start_choice(&g, 1000u, 6u, 3) == -1);
    CHECK(wah_curse_prayer_rage_relief(&g, 12) == 0);
    CHECK(g.marine.rage == 100u);

    /* --- 11. Проверка Ярости 100 на барже после Молитвы (T-0112/T-0117) --- */
    game_init(&g, 14u, 1000u);
    g.marine.thirst = 90u;
    g.marine.rage = 100u;
    CHECK(game_ritual_art_start_choice(&g, 1000u, 6u, 3) == 0);
    game_art_complete(&g);
    CHECK(g.marine.rage == 95u); /* 100 − 5, срыв не должен сработать */
    CHECK(g.marine.rank <= WAH_RANK_SANGUINARY_GUARD);

    printf("ok, T-0119 chalice-thirst-only, prayer 6h/12h, clamp, sleep-no-accel\n");
    return 0;
}
